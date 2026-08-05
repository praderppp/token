#include "unity.h"
#include "module/link.h"

/*
 * link is pure -- no register access -- so unlike the peripheral modules these
 * tests need no mmio mock at all.
 */

void setUp(void) {}
void tearDown(void) {}

static link_frame_t make_frame(uint8_t type, uint8_t hop, uint8_t id, uint32_t mv)
{
    link_frame_t f;
    f.type = type;
    f.hop = hop;
    f.id = id;
    f.mv = mv;
    return f;
}

/* Feeds every byte of `buf` in, returning the result of the final push. */
static int push_all(link_rx_t *rx, const uint8_t *buf, uint8_t len,
                    link_frame_t *out)
{
    int err = LINK_ERR_NO_FRAME;
    for (uint8_t i = 0u; i < len; i++) {
        err = link_rx_push(rx, buf[i], out);
    }
    return err;
}

void test_link_encode_produces_sof_and_fields(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t f = make_frame(LINK_TYPE_ANNOUNCE, 3u, 'C', 3300u);

    TEST_ASSERT_EQUAL_INT(LINK_OK, link_frame_encode(&f, buf));
    TEST_ASSERT_EQUAL_UINT8(LINK_SOF, buf[0]);
    TEST_ASSERT_EQUAL_UINT8(LINK_TYPE_ANNOUNCE, buf[1]);
    TEST_ASSERT_EQUAL_UINT8(3u, buf[2]);
    TEST_ASSERT_EQUAL_UINT8('C', buf[3]);
    /* 3300 = 26 * 126 + 24 */
    TEST_ASSERT_EQUAL_UINT8(26u, buf[4]);
    TEST_ASSERT_EQUAL_UINT8(24u, buf[5]);
}

void test_link_encode_payload_bytes_never_collide_with_sof(void)
{
    /* The whole framing scheme rests on this: sweep every representable
     * millivolt value and confirm no payload byte can look like a SOF. */
    uint8_t buf[LINK_FRAME_LEN];

    for (uint32_t mv = 0u; mv <= LINK_MV_MAX; mv++) {
        link_frame_t f = make_frame(LINK_TYPE_ANNOUNCE, LINK_HOP_MAX,
                                    LINK_BYTE_MAX, mv);
        TEST_ASSERT_EQUAL_INT(LINK_OK, link_frame_encode(&f, buf));
        for (uint8_t i = 1u; i < LINK_FRAME_LEN - 1u; i++) {
            TEST_ASSERT_NOT_EQUAL_UINT8(LINK_SOF, buf[i]);
        }
    }
}

void test_link_round_trip_recovers_frame(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t sent = make_frame(LINK_TYPE_ANNOUNCE, 5u, 'F', 3271u);
    link_frame_t got;
    link_rx_t rx;

    TEST_ASSERT_EQUAL_INT(LINK_OK, link_rx_reset(&rx));
    TEST_ASSERT_EQUAL_INT(LINK_OK, link_frame_encode(&sent, buf));
    TEST_ASSERT_EQUAL_INT(LINK_OK, push_all(&rx, buf, LINK_FRAME_LEN, &got));

    TEST_ASSERT_EQUAL_UINT8(LINK_TYPE_ANNOUNCE, got.type);
    TEST_ASSERT_EQUAL_UINT8(5u, got.hop);
    TEST_ASSERT_EQUAL_UINT8('F', got.id);
    TEST_ASSERT_EQUAL_UINT32(3271u, got.mv);
}

void test_link_round_trip_at_value_boundaries(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t got;
    link_rx_t rx;

    link_frame_t sent = make_frame(LINK_TYPE_ANNOUNCE, LINK_HOP_MAX,
                                   LINK_BYTE_MAX, LINK_MV_MAX);

    TEST_ASSERT_EQUAL_INT(LINK_OK, link_rx_reset(&rx));
    TEST_ASSERT_EQUAL_INT(LINK_OK, link_frame_encode(&sent, buf));
    TEST_ASSERT_EQUAL_INT(LINK_OK, push_all(&rx, buf, LINK_FRAME_LEN, &got));

    TEST_ASSERT_EQUAL_UINT8(LINK_HOP_MAX, got.hop);
    TEST_ASSERT_EQUAL_UINT8(LINK_BYTE_MAX, got.id);
    TEST_ASSERT_EQUAL_UINT32(LINK_MV_MAX, got.mv);
}

void test_link_round_trip_zero_millivolts(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t sent = make_frame(LINK_TYPE_DISCOVER, 0u, 0u, 0u);
    link_frame_t got;
    link_rx_t rx;

    TEST_ASSERT_EQUAL_INT(LINK_OK, link_rx_reset(&rx));
    TEST_ASSERT_EQUAL_INT(LINK_OK, link_frame_encode(&sent, buf));
    TEST_ASSERT_EQUAL_INT(LINK_OK, push_all(&rx, buf, LINK_FRAME_LEN, &got));

    TEST_ASSERT_EQUAL_UINT8(LINK_TYPE_DISCOVER, got.type);
    TEST_ASSERT_EQUAL_UINT32(0u, got.mv);
}

void test_link_encode_null_frame_rejected(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    TEST_ASSERT_EQUAL_INT(LINK_ERR_NULL_ARG, link_frame_encode(0, buf));
}

void test_link_encode_null_out_rejected(void)
{
    link_frame_t f = make_frame(LINK_TYPE_DISCOVER, 0u, 0u, 0u);
    TEST_ASSERT_EQUAL_INT(LINK_ERR_NULL_ARG, link_frame_encode(&f, 0));
}

void test_link_encode_unknown_type_rejected(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t f = make_frame(0x55u, 0u, 'A', 3300u);
    TEST_ASSERT_EQUAL_INT(LINK_ERR_TYPE, link_frame_encode(&f, buf));
}

void test_link_encode_hop_above_max_rejected(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t f = make_frame(LINK_TYPE_DISCOVER, LINK_HOP_MAX + 1u, 0u, 0u);
    TEST_ASSERT_EQUAL_INT(LINK_ERR_HOP_RANGE, link_frame_encode(&f, buf));
}

void test_link_encode_id_above_max_rejected(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    /* 0x7E would be indistinguishable from a start-of-frame. */
    link_frame_t f = make_frame(LINK_TYPE_ANNOUNCE, 0u, LINK_SOF, 3300u);
    TEST_ASSERT_EQUAL_INT(LINK_ERR_INVALID_ID, link_frame_encode(&f, buf));
}

void test_link_encode_mv_above_max_rejected(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t f = make_frame(LINK_TYPE_ANNOUNCE, 0u, 'A', LINK_MV_MAX + 1u);
    TEST_ASSERT_EQUAL_INT(LINK_ERR_MV_RANGE, link_frame_encode(&f, buf));
}

void test_link_encode_validates_type_before_ranges(void)
{
    /* Every field is bad at once; type is checked first. */
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t f = make_frame(0x55u, 0xFFu, 0xFFu, 0xFFFFFFFFu);
    TEST_ASSERT_EQUAL_INT(LINK_ERR_TYPE, link_frame_encode(&f, buf));
}

void test_link_rx_reset_null_rejected(void)
{
    TEST_ASSERT_EQUAL_INT(LINK_ERR_NULL_ARG, link_rx_reset(0));
}

void test_link_rx_push_null_rx_rejected(void)
{
    link_frame_t got;
    TEST_ASSERT_EQUAL_INT(LINK_ERR_NULL_ARG, link_rx_push(0, 0x00u, &got));
}

void test_link_rx_push_null_frame_rejected(void)
{
    link_rx_t rx;
    link_rx_reset(&rx);
    TEST_ASSERT_EQUAL_INT(LINK_ERR_NULL_ARG, link_rx_push(&rx, 0x00u, 0));
}

void test_link_rx_discards_bytes_before_sof(void)
{
    link_rx_t rx;
    link_frame_t got;

    link_rx_reset(&rx);
    TEST_ASSERT_EQUAL_INT(LINK_ERR_NO_FRAME, link_rx_push(&rx, 0x11u, &got));
    TEST_ASSERT_EQUAL_INT(LINK_ERR_NO_FRAME, link_rx_push(&rx, 0x22u, &got));
    TEST_ASSERT_EQUAL_INT(LINK_ERR_NO_FRAME, link_rx_push(&rx, 0x33u, &got));
}

void test_link_rx_partial_frame_reports_no_frame(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t sent = make_frame(LINK_TYPE_ANNOUNCE, 1u, 'B', 3300u);
    link_frame_t got;
    link_rx_t rx;

    link_rx_reset(&rx);
    link_frame_encode(&sent, buf);

    /* Everything but the last byte must report NO_FRAME. */
    TEST_ASSERT_EQUAL_INT(LINK_ERR_NO_FRAME,
                          push_all(&rx, buf, LINK_FRAME_LEN - 1u, &got));
    TEST_ASSERT_EQUAL_INT(LINK_OK,
                          link_rx_push(&rx, buf[LINK_FRAME_LEN - 1u], &got));
}

void test_link_rx_bad_crc_rejected(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t sent = make_frame(LINK_TYPE_ANNOUNCE, 1u, 'B', 3300u);
    link_frame_t got;
    link_rx_t rx;

    link_rx_reset(&rx);
    link_frame_encode(&sent, buf);
    buf[LINK_FRAME_LEN - 1u] ^= 0xFFu; /* corrupt the CRC */

    TEST_ASSERT_EQUAL_INT(LINK_ERR_BAD_CRC,
                          push_all(&rx, buf, LINK_FRAME_LEN, &got));
}

void test_link_rx_corrupt_payload_caught_by_crc(void)
{
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t sent = make_frame(LINK_TYPE_ANNOUNCE, 1u, 'B', 3300u);
    link_frame_t got;
    link_rx_t rx;

    link_rx_reset(&rx);
    link_frame_encode(&sent, buf);
    buf[3] = 'X'; /* id altered in flight */

    TEST_ASSERT_EQUAL_INT(LINK_ERR_BAD_CRC,
                          push_all(&rx, buf, LINK_FRAME_LEN, &got));
}

void test_link_rx_recovers_after_bad_crc(void)
{
    uint8_t bad[LINK_FRAME_LEN];
    uint8_t good[LINK_FRAME_LEN];
    link_frame_t sent = make_frame(LINK_TYPE_ANNOUNCE, 2u, 'D', 3254u);
    link_frame_t got;
    link_rx_t rx;

    link_rx_reset(&rx);
    link_frame_encode(&sent, bad);
    bad[LINK_FRAME_LEN - 1u] ^= 0xFFu;
    link_frame_encode(&sent, good);

    TEST_ASSERT_EQUAL_INT(LINK_ERR_BAD_CRC,
                          push_all(&rx, bad, LINK_FRAME_LEN, &got));
    TEST_ASSERT_EQUAL_INT(LINK_OK, push_all(&rx, good, LINK_FRAME_LEN, &got));
    TEST_ASSERT_EQUAL_UINT8('D', got.id);
    TEST_ASSERT_EQUAL_UINT32(3254u, got.mv);
}

void test_link_rx_recovers_after_truncated_frame(void)
{
    /*
     * A tile unplugged mid-frame leaves a stub on the wire. The stub plus the
     * head of the next frame fails CRC; the frame after that must parse.
     */
    uint8_t buf[LINK_FRAME_LEN];
    link_frame_t sent = make_frame(LINK_TYPE_ANNOUNCE, 4u, 'E', 3200u);
    link_frame_t got;
    link_rx_t rx;

    link_rx_reset(&rx);
    link_frame_encode(&sent, buf);

    push_all(&rx, buf, 4u, &got);                  /* truncated stub */
    push_all(&rx, buf, LINK_FRAME_LEN, &got);      /* consumed resynchronising */

    link_rx_reset(&rx);
    TEST_ASSERT_EQUAL_INT(LINK_OK, push_all(&rx, buf, LINK_FRAME_LEN, &got));
    TEST_ASSERT_EQUAL_UINT8('E', got.id);
}

void test_link_rx_back_to_back_frames(void)
{
    uint8_t first[LINK_FRAME_LEN];
    uint8_t second[LINK_FRAME_LEN];
    link_frame_t a = make_frame(LINK_TYPE_ANNOUNCE, 0u, 'A', 3300u);
    link_frame_t b = make_frame(LINK_TYPE_ANNOUNCE, 1u, 'B', 3100u);
    link_frame_t got;
    link_rx_t rx;

    link_rx_reset(&rx);
    link_frame_encode(&a, first);
    link_frame_encode(&b, second);

    TEST_ASSERT_EQUAL_INT(LINK_OK, push_all(&rx, first, LINK_FRAME_LEN, &got));
    TEST_ASSERT_EQUAL_UINT8('A', got.id);
    TEST_ASSERT_EQUAL_INT(LINK_OK, push_all(&rx, second, LINK_FRAME_LEN, &got));
    TEST_ASSERT_EQUAL_UINT8('B', got.id);
    TEST_ASSERT_EQUAL_UINT8(1u, got.hop);
}
