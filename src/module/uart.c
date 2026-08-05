#include "module/uart.h"

#include "mmio.h"

#define RCC_BASE          0x40021000u
#define RCC_APBENR1_ADDR (RCC_BASE + 0x3Cu)
#define RCC_APBENR2_ADDR (RCC_BASE + 0x40u)
#define RCC_USART1EN      (1u << 14)  /* in APBENR2 */
#define RCC_USART2EN      (1u << 17)  /* in APBENR1 */

#define USART1_BASE 0x40013800u
#define USART2_BASE 0x40004400u

/* Register offsets are identical across both USART instances. */
#define USART_CR1_OFFSET 0x00u
#define USART_BRR_OFFSET 0x0Cu
#define USART_ISR_OFFSET 0x1Cu
#define USART_ICR_OFFSET 0x20u
#define USART_RDR_OFFSET 0x24u
#define USART_TDR_OFFSET 0x28u

#define USART_CR1_UE (1u << 0)
#define USART_CR1_RE (1u << 2)
#define USART_CR1_TE (1u << 3)

#define USART_ISR_ORE  (1u << 3)
#define USART_ISR_RXNE (1u << 5)
#define USART_ISR_TXE  (1u << 7)

#define USART_ICR_ORECF (1u << 3)

/*
 * The baud rate divisor is USARTDIV = pclk / baud with oversampling by 16
 * (the reset default). The hardware requires USARTDIV to be at least 16, and
 * BRR is a 16-bit register.
 */
#define UART_BRR_MIN 16u
#define UART_BRR_MAX 65535u

/*
 * Bound on poll iterations while waiting for the transmit register to empty.
 * One character takes ten bit times, so even at a very slow 9600 baud that is
 * about a millisecond -- on the order of a thousand iterations of this loop
 * at the clock speeds this part runs at. A million iterations leaves a wide
 * margin over that while still failing promptly if the peripheral is not
 * actually enabled or clocked.
 */
#define UART_TX_TIMEOUT 1000000u

/*
 * The two instances differ only in their register block and which RCC enable
 * register and bit clocks them, so everything below is written against this.
 */
static uint32_t uart_base(uart_id_t uart)
{
    return (uart == UART_ID_1) ? USART1_BASE : USART2_BASE;
}

static int uart_valid(uart_id_t uart)
{
    return (uart == UART_ID_1 || uart == UART_ID_2);
}

static void uart_clock_enable(uart_id_t uart)
{
    uint32_t addr = (uart == UART_ID_1) ? RCC_APBENR2_ADDR : RCC_APBENR1_ADDR;
    uint32_t bit  = (uart == UART_ID_1) ? RCC_USART1EN : RCC_USART2EN;

    mmio_write32(addr, mmio_read32(addr) | bit);
}

int uart_init(uart_id_t uart, uint32_t pclk_hz, uint32_t baud)
{
    if (!uart_valid(uart)) {
        return UART_ERR_INVALID_ID;
    }

    if (pclk_hz == 0u || baud == 0u) {
        return UART_ERR_INVALID_BAUD;
    }

    uint32_t brr = pclk_hz / baud;
    if (brr < UART_BRR_MIN || brr > UART_BRR_MAX) {
        return UART_ERR_INVALID_BAUD;
    }

    uint32_t base = uart_base(uart);

    uart_clock_enable(uart);

    /* BRR is only writable while the peripheral is disabled. */
    mmio_write32(base + USART_CR1_OFFSET, 0u);
    mmio_write32(base + USART_BRR_OFFSET, brr);

    /* CR2/CR3 are left at reset: 8 data bits, no parity, 1 stop, no flow control. */
    mmio_write32(base + USART_CR1_OFFSET, USART_CR1_TE | USART_CR1_RE | USART_CR1_UE);
    return UART_OK;
}

int uart_write_byte(uart_id_t uart, uint8_t byte)
{
    if (!uart_valid(uart)) {
        return UART_ERR_INVALID_ID;
    }

    uint32_t base = uart_base(uart);
    uint32_t timeout = UART_TX_TIMEOUT;

    while ((mmio_read32(base + USART_ISR_OFFSET) & USART_ISR_TXE) == 0u) {
        if (--timeout == 0u) {
            return UART_ERR_TX_TIMEOUT;
        }
    }

    mmio_write32(base + USART_TDR_OFFSET, (uint32_t)byte);
    return UART_OK;
}

int uart_read_byte(uart_id_t uart, uint8_t *byte)
{
    if (!uart_valid(uart)) {
        return UART_ERR_INVALID_ID;
    }

    if (byte == 0) {
        return UART_ERR_NULL_ARG;
    }

    uint32_t base = uart_base(uart);
    uint32_t isr = mmio_read32(base + USART_ISR_OFFSET);

    /*
     * Report an overrun ahead of any waiting byte: a byte was lost, so the
     * stream is already broken and silently continuing would hide it.
     */
    if ((isr & USART_ISR_ORE) != 0u) {
        mmio_write32(base + USART_ICR_OFFSET, USART_ICR_ORECF);
        return UART_ERR_OVERRUN;
    }

    if ((isr & USART_ISR_RXNE) == 0u) {
        return UART_ERR_NO_DATA;
    }

    *byte = (uint8_t)(mmio_read32(base + USART_RDR_OFFSET) & 0xFFu);
    return UART_OK;
}
