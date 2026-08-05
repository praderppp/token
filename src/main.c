#include <stdint.h>

#include "board.h"
#include "module/adc.h"
#include "module/gpio.h"
#include "module/link.h"
#include "module/syscfg.h"
#include "module/systick.h"
#include "module/uart.h"

/* Reset-default HSISYS = HSI48 / 4 (HSIDIV default); no clock-tree
 * configuration exists in this project yet. */
#define CORE_CLOCK_HZ 12000000u

/*
 * SysTick runs at 1 ms and everything else counts ticks, so the loop never
 * blocks. Blocking would stall RX polling, and at 38400 baud a byte arrives
 * every ~260 us -- far shorter than any wait worth taking.
 */
#define TICK_HZ          1000u
#define TICK_RELOAD      (CORE_CLOCK_HZ / TICK_HZ)
/* Arms alternate, so a round fires every 25 ms and each arm is rediscovered
 * every 50 ms -- the target rate, with a full 25 ms of uninterrupted polling
 * after each transmission. */
#define DISCOVER_TICKS   25u
#define ADC_TICKS        1000u /* VSYS refresh every 1 s */
#define HEARTBEAT_TICKS  500u

/* Longest chain reported per arm. */
#define CHAIN_MAX 8u

/*
 * A slot must go unheard for this many consecutive rounds before the master
 * drops it. Rounds are 50 ms, so a single lost frame would otherwise make a
 * tile blink out and back; additions apply immediately, removals must persist.
 */
#define MISS_LIMIT 3u

/* Inspect these over SWD, e.g. with tools/monitor_boards.py. */
static volatile uint32_t vdda_mv;   /* this board's own VSYS, mV */
static volatile uint32_t rx_errors; /* receive errors, e.g. overruns */

/*
 * Raw counters, below the framing layer. These separate "nothing is arriving
 * on the wire" from "bytes arrive but never form a valid frame", which the
 * frame-level counters alone cannot distinguish.
 */
static volatile uint32_t rx_bytes_up;   /* bytes read from USART1 */
static volatile uint32_t rx_bytes_down; /* bytes read from USART2 */
static volatile uint32_t tx_frames;     /* frames fully written out */
static volatile uint32_t tx_fails;      /* frames abandoned mid-write */
static volatile uint32_t bad_crc;       /* complete frames failing CRC */

static link_rx_t rx_up;   /* USART1: upstream on a tile, left arm on a master */
static link_rx_t rx_down; /* USART2: downstream on a tile, right arm on a master */

/*
 * The tile's identity, in its own flash section at a fixed address (see
 * linker/STM32C0_FLASH.ld.in). Every tile shares one build; tools/flash_tile.py
 * patches this byte in a copy of the image at flash time, so the ID cannot
 * drift from the binary that was tested. `used` keeps it through
 * garbage collection, since nothing references it on a master build.
 */
volatile const char tile_id __attribute__((section(".tile_id"), used)) = '?';

static void trap_error(void)
{
    while (1) {
        /* halt: peripheral init failed */
    }
}

/*
 * Boards with no LED fitted simply leave LED_PORT undefined, and the
 * heartbeat compiles away to nothing. LED_ACTIVE_LOW selects polarity, since
 * that differs between boards.
 */
#if defined(LED_PORT)
static int led_init(void)
{
    int err = gpio_clock_enable(LED_PORT);
    if (err != GPIO_OK) {
        return err;
    }
    return gpio_set_mode(LED_PORT, LED_PIN, GPIO_MODE_OUTPUT);
}

static void led_write(int on)
{
#if defined(LED_ACTIVE_LOW)
    on = !on;
#endif
    if (on) {
        gpio_set(LED_PORT, LED_PIN);
    } else {
        gpio_clear(LED_PORT, LED_PIN);
    }
}
#else
static int led_init(void)
{
    return GPIO_OK;
}

static void led_write(int on)
{
    (void)on;
}
#endif

/*
 * Only needed on packages that do not bond out PA9/PA10, and then only
 * because the UART is placed there. Boards that put their USARTs on directly
 * bonded pins leave BOARD_NEEDS_PA11_PA12_REMAP undefined and skip this.
 */
static void uart_remap_init(void)
{
#if defined(BOARD_NEEDS_PA11_PA12_REMAP)
    /* Without this the UART pins reach no package pad and the link is
     * silently dead, so treat a failure here as fatal like any other init. */
    if (syscfg_clock_enable() != SYSCFG_OK ||
        syscfg_remap_pa11_pa12() != SYSCFG_OK) {
        trap_error();
    }
#endif
}

/*
 * Putting a pin on a USART takes both calls: the alternate function number
 * selects which peripheral, and the mode switch actually routes the pin to
 * it. The two USARTs can sit on different alternate functions, so `af` is
 * per-bus rather than a single board-wide constant.
 */
static void uart_pins_init(gpio_port_t port, uint32_t tx_pin, uint32_t rx_pin,
                           uint32_t af)
{
    if (gpio_clock_enable(port) != GPIO_OK ||
        gpio_set_alternate_function(port, tx_pin, af) != GPIO_OK ||
        gpio_set_alternate_function(port, rx_pin, af) != GPIO_OK ||
        gpio_set_mode(port, tx_pin, GPIO_MODE_ALTERNATE) != GPIO_OK ||
        gpio_set_mode(port, rx_pin, GPIO_MODE_ALTERNATE) != GPIO_OK) {
        trap_error();
    }
}

static void send_frame(uart_id_t uart, const link_frame_t *frame)
{
    uint8_t buf[LINK_FRAME_LEN];

    if (link_frame_encode(frame, buf) != LINK_OK) {
        return;
    }

    for (uint8_t i = 0u; i < LINK_FRAME_LEN; i++) {
        if (uart_write_byte(uart, buf[i]) != UART_OK) {
            tx_fails++; /* peer gone or not clocked; the next round retries */
            return;
        }
    }

    tx_frames++;
}

/*
 * Bound on bytes consumed in one call. A frame is LINK_FRAME_LEN bytes and the
 * sender is far slower than this loop, so this is only a backstop against a
 * jabbering peer monopolising the superloop -- never reached in normal traffic.
 */
#define POLL_BYTE_LIMIT (LINK_FRAME_LEN * 4u)

/*
 * Consumes bytes from `uart` until one complete frame is decoded, and returns
 * as soon as that happens. Returning per frame rather than per drain matters:
 * several ANNOUNCE frames arrive back-to-back on the master's innermost link,
 * and collapsing a burst to its last frame would silently lose the rest.
 *
 * Returns 1 with *frame populated, or 0 when the port has no more data.
 */
static int poll_port(uart_id_t uart, link_rx_t *rx, link_frame_t *frame)
{
    uint8_t byte;

    for (uint32_t i = 0u; i < POLL_BYTE_LIMIT; i++) {
        int err = uart_read_byte(uart, &byte);
        if (err == UART_ERR_NO_DATA) {
            return 0;
        }
        if (err != UART_OK) {
            rx_errors++;
            return 0;
        }

        if (uart == UART_ID_1) {
            rx_bytes_up++;
        } else {
            rx_bytes_down++;
        }

        int decoded = link_rx_push(rx, byte, frame);
        if (decoded == LINK_OK) {
            return 1;
        }
        if (decoded == LINK_ERR_BAD_CRC) {
            bad_crc++;
        }
    }

    return 0;
}

#if defined(ROLE_MASTER)

/*
 * Master. Each arm is enumerated independently: DISCOVER goes out, ANNOUNCE
 * frames come back tagged with the hop they originated at, and the arm's
 * contents are simply whatever announced this round.
 */

static volatile char     left_chain[CHAIN_MAX];
static volatile uint32_t left_count;
static volatile uint32_t left_mv[CHAIN_MAX];

static volatile char     right_chain[CHAIN_MAX];
static volatile uint32_t right_count;
static volatile uint32_t right_mv[CHAIN_MAX];

/* Bumped whenever either reported sequence changes, so an attach/detach is
 * visible as an event rather than only as a new steady state. */
static volatile uint32_t generation;

typedef struct {
    char     id[CHAIN_MAX];
    uint32_t mv[CHAIN_MAX];
    uint8_t  seen[CHAIN_MAX];   /* announced during the round in progress */
    uint8_t  misses[CHAIN_MAX]; /* consecutive rounds without an announcement */
} arm_t;

static arm_t left_arm;
static arm_t right_arm;

static void arm_record(arm_t *arm, const link_frame_t *frame)
{
    if (frame->type != LINK_TYPE_ANNOUNCE || frame->hop >= CHAIN_MAX) {
        return;
    }

    arm->id[frame->hop] = (char)frame->id;
    arm->mv[frame->hop] = frame->mv;
    arm->seen[frame->hop] = 1u;
}

/*
 * Collapses a round's results into the reported sequence. `reverse` mirrors
 * the arm: walking outward from the master along the left arm runs
 * right-to-left, so that arm has to be flipped to read left-to-right. The
 * right arm already reads outward in the correct direction.
 */
static uint32_t arm_publish(arm_t *arm, volatile char *out_id,
                            volatile uint32_t *out_mv, int reverse)
{
    char     id[CHAIN_MAX];
    uint32_t mv[CHAIN_MAX];
    uint32_t n = 0u;

    for (uint8_t hop = 0u; hop < CHAIN_MAX; hop++) {
        if (arm->seen[hop]) {
            arm->misses[hop] = 0u;
        } else if (arm->misses[hop] < MISS_LIMIT) {
            arm->misses[hop]++;
        }
        arm->seen[hop] = 0u;

        if (arm->misses[hop] >= MISS_LIMIT) {
            /* The chain is contiguous: past the first gap there is nothing. */
            break;
        }

        id[n] = arm->id[hop];
        mv[n] = arm->mv[hop];
        n++;
    }

    for (uint32_t i = 0u; i < n; i++) {
        uint32_t src = reverse ? (n - 1u - i) : i;
        out_id[i] = id[src];
        out_mv[i] = mv[src];
    }
    for (uint32_t i = n; i < CHAIN_MAX; i++) {
        out_id[i] = 0;
        out_mv[i] = 0u;
    }

    return n;
}

static int chain_changed(const volatile char *a, uint32_t a_len,
                         const char *b, uint32_t b_len)
{
    if (a_len != b_len) {
        return 1;
    }
    for (uint32_t i = 0u; i < a_len; i++) {
        if (a[i] != b[i]) {
            return 1;
        }
    }
    return 0;
}

/*
 * One arm per round, alternating.
 *
 * Sending both arms back-to-back does not work: each send_frame blocks for a
 * whole frame time (~1.8 ms at 38400) with nothing polling the receivers, and
 * a tile answers the instant its DISCOVER lands. Transmitting to the second
 * arm therefore opens a blind window exactly when the first arm's reply is
 * arriving, and with a one-byte RDR and no FIFO that reply is lost. Alternating
 * leaves a full round of polling after every transmission.
 */
static void run_arm(arm_t *arm, volatile char *chain, volatile uint32_t *count,
                    volatile uint32_t *mv, int reverse, uart_id_t uart)
{
    char prev[CHAIN_MAX];
    uint32_t prev_count = *count;

    for (uint32_t i = 0u; i < CHAIN_MAX; i++) {
        prev[i] = chain[i];
    }

    *count = arm_publish(arm, chain, mv, reverse);

    if (chain_changed(chain, *count, prev, prev_count)) {
        generation++;
    }

    link_frame_t discover;
    discover.type = LINK_TYPE_DISCOVER;
    discover.hop = 0u;
    discover.id = 0u;
    discover.mv = 0u;

    send_frame(uart, &discover);
}

static void handle_frames(void)
{
    link_frame_t frame;

    while (poll_port(UART_ID_1, &rx_up, &frame)) {
        arm_record(&left_arm, &frame);
    }
    while (poll_port(UART_ID_2, &rx_down, &frame)) {
        arm_record(&right_arm, &frame);
    }
}

#else /* tile */

/*
 * Tile. Two rules, applied to whichever port a frame arrives on:
 *   - a DISCOVER is answered with our own ANNOUNCE back out the same port,
 *     and forwarded out the other port with the hop count incremented
 *   - anything else is relayed out the other port verbatim
 * The second rule is what carries far tiles' announcements back to the master.
 *
 * Note both rules are symmetric in the ports, which they have to be. Tiles are
 * joined by position, not by role: at every junction the left tile uses its
 * USART2 pins and the right tile uses its USART1 pins. So a tile in the left
 * arm faces the master with USART2 while one in the right arm faces it with
 * USART1, and since every tile runs this same image, neither port can be
 * hardwired as "upstream". Answering back the way a frame came, and forwarding
 * the other way, is correct in both arms without any port-role state.
 */

static volatile uint32_t my_hop;      /* position learned from the last DISCOVER */
static volatile uint32_t discovers;   /* DISCOVER frames seen */
static volatile uint32_t relayed;     /* frames passed upstream */

static void tile_handle_port(uart_id_t port, uart_id_t other, link_rx_t *rx)
{
    link_frame_t frame;

    while (poll_port(port, rx, &frame)) {
        if (frame.type == LINK_TYPE_DISCOVER) {
            discovers++;
            my_hop = frame.hop;

            /* Back the way it came: that is where the master is, whichever
             * arm this tile happens to be sitting in. */
            link_frame_t announce;
            announce.type = LINK_TYPE_ANNOUNCE;
            announce.hop = frame.hop;
            announce.id = (uint8_t)tile_id;
            announce.mv = vdda_mv;
            send_frame(port, &announce);

            if (frame.hop < LINK_HOP_MAX) {
                link_frame_t onward = frame;
                onward.hop = (uint8_t)(frame.hop + 1u);
                send_frame(other, &onward);
            }
        } else {
            relayed++;
            send_frame(other, &frame);
        }
    }
}

static void handle_frames(void)
{
    tile_handle_port(UART_ID_1, UART_ID_2, &rx_up);
    tile_handle_port(UART_ID_2, UART_ID_1, &rx_down);
}

#endif

int main(void)
{
    if (led_init() != GPIO_OK ||
        adc_init() != ADC_OK) {
        trap_error();
    }

    uart_remap_init();

    uart_pins_init(UART1_PORT, UART1_TX_PIN, UART1_RX_PIN, UART1_AF);

    /*
     * USART1 is on APB2 and USART2 on APB1, but neither prescaler is
     * configured away from its reset default, so both are fed at the core
     * clock.
     */
    if (uart_init(UART_ID_1, CORE_CLOCK_HZ, UART1_BAUD) != UART_OK) {
        trap_error();
    }

#if defined(UART2_PORT)
    uart_pins_init(UART2_PORT, UART2_TX_PIN, UART2_RX_PIN, UART2_AF);

    if (uart_init(UART_ID_2, CORE_CLOCK_HZ, UART2_BAUD) != UART_OK) {
        trap_error();
    }
#endif

    /*
     * Bringing the pins into alternate function mode while the receivers are
     * live clocks in a burst of garbage -- a few thousand bytes of it. Drain
     * and zero the counters here so what they hold afterwards is real traffic
     * rather than startup noise.
     */
    {
        link_frame_t discard;
        link_rx_reset(&rx_up);
        link_rx_reset(&rx_down);
        while (poll_port(UART_ID_1, &rx_up, &discard)) {
        }
        while (poll_port(UART_ID_2, &rx_down, &discard)) {
        }
        link_rx_reset(&rx_up);
        link_rx_reset(&rx_down);
        rx_errors = 0u;
        rx_bytes_up = 0u;
        rx_bytes_down = 0u;
        bad_crc = 0u;
    }

    if (systick_start(TICK_RELOAD) != SYSTICK_OK) {
        trap_error();
    }

    /* Seed VSYS before the first round so the first ANNOUNCE carries a real
     * reading rather than zero. */
    adc_read_vdda_mv((uint32_t *)&vdda_mv);

    uint32_t ticks = 0u;
    uint32_t last_discover = 0u;
    uint32_t last_adc = 0u;
    uint32_t last_beat = 0u;
    uint8_t arm_toggle = 0u;
    int led_on = 0;

    while (1) {
        /*
         * Hot path: both ports every iteration. Everything below is gated on
         * elapsed ticks so nothing here blocks.
         */
        handle_frames();

        int elapsed = 0;
        if (systick_period_elapsed(&elapsed) == SYSTICK_OK && elapsed) {
            ticks++;
        }

#if defined(ROLE_MASTER)
        if (ticks - last_discover >= DISCOVER_TICKS) {
            last_discover = ticks;
            if (arm_toggle) {
                run_arm(&right_arm, right_chain, &right_count, right_mv, 0,
                        UART_ID_2);
            } else {
                /* Left arm reads outward from the master, i.e. right-to-left,
                 * so it is reversed on publication. */
                run_arm(&left_arm, left_chain, &left_count, left_mv, 1,
                        UART_ID_1);
            }
            arm_toggle ^= 1u;
        }
#endif

        if (ticks - last_adc >= ADC_TICKS) {
            last_adc = ticks;
            /* The one slow operation in the loop; kept to once a second so it
             * cannot sit in the way of the byte stream. */
            adc_read_vdda_mv((uint32_t *)&vdda_mv);
        }

        if (ticks - last_beat >= HEARTBEAT_TICKS) {
            last_beat = ticks;
            led_on = !led_on;
            led_write(led_on);
        }
    }
}
