#include "unity.h"
#include "module/uart.h"
#include "Mockmmio.h"

#define RCC_APBENR1_ADDR 0x4002103Cu
#define RCC_APBENR2_ADDR 0x40021040u

#define RCC_USART1EN (1u << 14) /* in APBENR2 */
#define RCC_USART2EN (1u << 17) /* in APBENR1 */

#define USART1_CR1_ADDR 0x40013800u
#define USART1_BRR_ADDR 0x4001380Cu
#define USART1_ISR_ADDR 0x4001381Cu
#define USART1_ICR_ADDR 0x40013820u
#define USART1_RDR_ADDR 0x40013824u
#define USART1_TDR_ADDR 0x40013828u

#define USART2_CR1_ADDR 0x40004400u
#define USART2_BRR_ADDR 0x4000440Cu
#define USART2_ISR_ADDR 0x4000441Cu
#define USART2_ICR_ADDR 0x40004420u
#define USART2_RDR_ADDR 0x40004424u
#define USART2_TDR_ADDR 0x40004428u

#define CR1_UE (1u << 0)
#define CR1_RE (1u << 2)
#define CR1_TE (1u << 3)

#define ISR_ORE  (1u << 3)
#define ISR_RXNE (1u << 5)
#define ISR_TXE  (1u << 7)

#define UART_TX_TIMEOUT 1000000u

/* Not a recognized uart_id_t value, for exercising UART_ERR_INVALID_ID. */
#define UART_ID_BOGUS ((uart_id_t)99)

void setUp(void) {}
void tearDown(void) {}

static void expect_init(uint32_t brr)
{
    mmio_read32_ExpectAndReturn(RCC_APBENR2_ADDR, 0x00000000u);
    mmio_write32_Expect(RCC_APBENR2_ADDR, RCC_USART1EN);
    mmio_write32_Expect(USART1_CR1_ADDR, 0u);
    mmio_write32_Expect(USART1_BRR_ADDR, brr);
    mmio_write32_Expect(USART1_CR1_ADDR, CR1_TE | CR1_RE | CR1_UE);
}

static void expect_init_usart2(uint32_t brr)
{
    mmio_read32_ExpectAndReturn(RCC_APBENR1_ADDR, 0x00000000u);
    mmio_write32_Expect(RCC_APBENR1_ADDR, RCC_USART2EN);
    mmio_write32_Expect(USART2_CR1_ADDR, 0u);
    mmio_write32_Expect(USART2_BRR_ADDR, brr);
    mmio_write32_Expect(USART2_CR1_ADDR, CR1_TE | CR1_RE | CR1_UE);
}

void test_uart_init_12mhz_115200_programs_brr_104(void)
{
    /* 12000000 / 115200 = 104.17 -> 104, i.e. 115385 baud (+0.16%). */
    expect_init(104u);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_init(UART_ID_1, 12000000u, 115200u));
}

void test_uart_init_12mhz_9600_programs_brr_1250(void)
{
    expect_init(1250u);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_init(UART_ID_1, 12000000u, 9600u));
}

void test_uart_init_48mhz_115200_programs_brr_416(void)
{
    expect_init(416u);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_init(UART_ID_1, 48000000u, 115200u));
}

void test_uart_init_disables_peripheral_before_writing_brr(void)
{
    mmio_read32_ExpectAndReturn(RCC_APBENR2_ADDR, 0x00000000u);
    mmio_write32_Expect(RCC_APBENR2_ADDR, RCC_USART1EN);
    mmio_write32_Expect(USART1_CR1_ADDR, 0u);
    mmio_write32_Expect(USART1_BRR_ADDR, 104u);
    mmio_write32_Expect(USART1_CR1_ADDR, CR1_TE | CR1_RE | CR1_UE);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_init(UART_ID_1, 12000000u, 115200u));
}

void test_uart_init_preserves_other_apbenr2_bits(void)
{
    mmio_read32_ExpectAndReturn(RCC_APBENR2_ADDR, 0x00000001u);
    mmio_write32_Expect(RCC_APBENR2_ADDR, 0x00000001u | RCC_USART1EN);
    mmio_write32_Expect(USART1_CR1_ADDR, 0u);
    mmio_write32_Expect(USART1_BRR_ADDR, 104u);
    mmio_write32_Expect(USART1_CR1_ADDR, CR1_TE | CR1_RE | CR1_UE);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_init(UART_ID_1, 12000000u, 115200u));
}

void test_uart_init_zero_baud_rejected(void)
{
    TEST_ASSERT_EQUAL_INT(UART_ERR_INVALID_BAUD, uart_init(UART_ID_1, 12000000u, 0u));
}

void test_uart_init_zero_clock_rejected(void)
{
    TEST_ASSERT_EQUAL_INT(UART_ERR_INVALID_BAUD, uart_init(UART_ID_1, 0u, 115200u));
}

void test_uart_init_brr_below_16_rejected(void)
{
    /* 12 MHz / 1 Mbaud = 12, below the hardware minimum of 16. */
    TEST_ASSERT_EQUAL_INT(UART_ERR_INVALID_BAUD, uart_init(UART_ID_1, 12000000u, 1000000u));
}

void test_uart_init_brr_at_16_boundary_accepted(void)
{
    expect_init(16u);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_init(UART_ID_1, 1600u, 100u));
}

void test_uart_init_brr_above_65535_rejected(void)
{
    /* 12 MHz / 100 baud = 120000, wider than the 16-bit BRR register. */
    TEST_ASSERT_EQUAL_INT(UART_ERR_INVALID_BAUD, uart_init(UART_ID_1, 12000000u, 100u));
}

/* USART2 is a distinct register block clocked from a different RCC register. */

void test_uart_init_usart2_uses_apbenr1_and_its_own_registers(void)
{
    expect_init_usart2(104u);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_init(UART_ID_2, 12000000u, 115200u));
}

void test_uart_init_usart2_preserves_other_apbenr1_bits(void)
{
    mmio_read32_ExpectAndReturn(RCC_APBENR1_ADDR, 0x00000001u);
    mmio_write32_Expect(RCC_APBENR1_ADDR, 0x00000001u | RCC_USART2EN);
    mmio_write32_Expect(USART2_CR1_ADDR, 0u);
    mmio_write32_Expect(USART2_BRR_ADDR, 104u);
    mmio_write32_Expect(USART2_CR1_ADDR, CR1_TE | CR1_RE | CR1_UE);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_init(UART_ID_2, 12000000u, 115200u));
}

void test_uart_init_invalid_id_rejected(void)
{
    TEST_ASSERT_EQUAL_INT(UART_ERR_INVALID_ID, uart_init(UART_ID_BOGUS, 12000000u, 115200u));
}

void test_uart_init_invalid_id_beats_invalid_baud(void)
{
    /* Both arguments are bad; the id is validated first and touches nothing. */
    TEST_ASSERT_EQUAL_INT(UART_ERR_INVALID_ID, uart_init(UART_ID_BOGUS, 0u, 0u));
}

void test_uart_write_byte_waits_for_txe_then_writes_tdr(void)
{
    mmio_read32_ExpectAndReturn(USART1_ISR_ADDR, 0x00000000u); /* not empty yet */
    mmio_read32_ExpectAndReturn(USART1_ISR_ADDR, ISR_TXE);
    mmio_write32_Expect(USART1_TDR_ADDR, 0x41u);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_write_byte(UART_ID_1, 0x41u));
}

void test_uart_write_byte_ready_immediately(void)
{
    mmio_read32_ExpectAndReturn(USART1_ISR_ADDR, ISR_TXE);
    mmio_write32_Expect(USART1_TDR_ADDR, 0xFFu);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_write_byte(UART_ID_1, 0xFFu));
}

void test_uart_write_byte_usart2_uses_its_own_registers(void)
{
    mmio_read32_ExpectAndReturn(USART2_ISR_ADDR, ISR_TXE);
    mmio_write32_Expect(USART2_TDR_ADDR, 0x41u);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_write_byte(UART_ID_2, 0x41u));
}

void test_uart_write_byte_invalid_id_touches_no_registers(void)
{
    TEST_ASSERT_EQUAL_INT(UART_ERR_INVALID_ID, uart_write_byte(UART_ID_BOGUS, 0x41u));
}

static uint32_t txe_never_sets(uint32_t addr, int cmock_num_calls)
{
    (void)addr;
    (void)cmock_num_calls;
    return 0x00000000u;
}

void test_uart_write_byte_times_out_when_txe_never_sets(void)
{
    /*
     * Stacking UART_TX_TIMEOUT individual expectations is impractical at this
     * timeout size, so drive the poll from a callback instead.
     */
    mmio_read32_StubWithCallback(txe_never_sets);

    TEST_ASSERT_EQUAL_INT(UART_ERR_TX_TIMEOUT, uart_write_byte(UART_ID_1, 0x41u));
}

void test_uart_read_byte_null_arg_touches_no_registers(void)
{
    TEST_ASSERT_EQUAL_INT(UART_ERR_NULL_ARG, uart_read_byte(UART_ID_1, 0));
}

void test_uart_read_byte_invalid_id_touches_no_registers(void)
{
    uint8_t byte = 0;
    TEST_ASSERT_EQUAL_INT(UART_ERR_INVALID_ID, uart_read_byte(UART_ID_BOGUS, &byte));
}

void test_uart_read_byte_invalid_id_beats_null_arg(void)
{
    /* Both arguments are bad; the id is validated first. */
    TEST_ASSERT_EQUAL_INT(UART_ERR_INVALID_ID, uart_read_byte(UART_ID_BOGUS, 0));
}

void test_uart_read_byte_returns_no_data_when_rxne_clear(void)
{
    uint8_t byte = 0xAAu;
    mmio_read32_ExpectAndReturn(USART1_ISR_ADDR, 0x00000000u);

    TEST_ASSERT_EQUAL_INT(UART_ERR_NO_DATA, uart_read_byte(UART_ID_1, &byte));
    TEST_ASSERT_EQUAL_UINT8(0xAAu, byte); /* left unmodified */
}

void test_uart_read_byte_returns_received_byte(void)
{
    uint8_t byte = 0;
    mmio_read32_ExpectAndReturn(USART1_ISR_ADDR, ISR_RXNE);
    mmio_read32_ExpectAndReturn(USART1_RDR_ADDR, 0x5Au);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_read_byte(UART_ID_1, &byte));
    TEST_ASSERT_EQUAL_UINT8(0x5Au, byte);
}

void test_uart_read_byte_usart2_uses_its_own_registers(void)
{
    uint8_t byte = 0;
    mmio_read32_ExpectAndReturn(USART2_ISR_ADDR, ISR_RXNE);
    mmio_read32_ExpectAndReturn(USART2_RDR_ADDR, 0x5Au);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_read_byte(UART_ID_2, &byte));
    TEST_ASSERT_EQUAL_UINT8(0x5Au, byte);
}

void test_uart_read_byte_masks_upper_rdr_bits(void)
{
    uint8_t byte = 0;
    mmio_read32_ExpectAndReturn(USART1_ISR_ADDR, ISR_RXNE);
    mmio_read32_ExpectAndReturn(USART1_RDR_ADDR, 0xFFFFFF5Au);

    TEST_ASSERT_EQUAL_INT(UART_OK, uart_read_byte(UART_ID_1, &byte));
    TEST_ASSERT_EQUAL_UINT8(0x5Au, byte);
}

void test_uart_read_byte_reports_and_clears_overrun(void)
{
    uint8_t byte = 0xAAu;
    mmio_read32_ExpectAndReturn(USART1_ISR_ADDR, ISR_ORE | ISR_RXNE);
    mmio_write32_Expect(USART1_ICR_ADDR, (1u << 3)); /* ORECF */

    TEST_ASSERT_EQUAL_INT(UART_ERR_OVERRUN, uart_read_byte(UART_ID_1, &byte));
    TEST_ASSERT_EQUAL_UINT8(0xAAu, byte); /* no byte handed back on overrun */
}

void test_uart_read_byte_usart2_reports_and_clears_overrun(void)
{
    uint8_t byte = 0xAAu;
    mmio_read32_ExpectAndReturn(USART2_ISR_ADDR, ISR_ORE | ISR_RXNE);
    mmio_write32_Expect(USART2_ICR_ADDR, (1u << 3)); /* ORECF */

    TEST_ASSERT_EQUAL_INT(UART_ERR_OVERRUN, uart_read_byte(UART_ID_2, &byte));
    TEST_ASSERT_EQUAL_UINT8(0xAAu, byte);
}
