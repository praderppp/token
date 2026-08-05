#include "module/link.h"

#define CRC8_POLY 0x07u /* CRC-8-ATM, the usual choice for short frames */

/*
 * Bitwise rather than table-driven: the frames are 5 payload bytes and this
 * runs a handful of times per 50 ms round, so a 256-byte table would cost more
 * flash than the loop costs time.
 */
static uint8_t crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0x00u;

    for (uint8_t i = 0u; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0u; bit < 8u; bit++) {
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ CRC8_POLY)
                                : (uint8_t)(crc << 1);
        }
    }

    return crc;
}

int link_frame_encode(const link_frame_t *frame, uint8_t *out)
{
    if (frame == 0 || out == 0) {
        return LINK_ERR_NULL_ARG;
    }

    if (frame->type != LINK_TYPE_DISCOVER && frame->type != LINK_TYPE_ANNOUNCE) {
        return LINK_ERR_TYPE;
    }

    if (frame->hop > LINK_HOP_MAX) {
        return LINK_ERR_HOP_RANGE;
    }

    if (frame->id > LINK_BYTE_MAX) {
        return LINK_ERR_INVALID_ID;
    }

    if (frame->mv > LINK_MV_MAX) {
        return LINK_ERR_MV_RANGE;
    }

    out[0] = LINK_SOF;
    out[1] = frame->type;
    out[2] = frame->hop;
    out[3] = frame->id;
    out[4] = (uint8_t)(frame->mv / LINK_MV_BASE);
    out[5] = (uint8_t)(frame->mv % LINK_MV_BASE);
    out[6] = crc8(&out[1], LINK_FRAME_LEN - 2u);

    return LINK_OK;
}

int link_rx_reset(link_rx_t *rx)
{
    if (rx == 0) {
        return LINK_ERR_NULL_ARG;
    }

    rx->len = 0u;
    rx->in_frame = 0u;

    return LINK_OK;
}

int link_rx_push(link_rx_t *rx, uint8_t byte, link_frame_t *frame)
{
    if (rx == 0 || frame == 0) {
        return LINK_ERR_NULL_ARG;
    }

    /*
     * Outside a frame, everything that is not a SOF is noise from a partial
     * frame or a peer that was reset mid-transmission. Drop it silently.
     */
    if (!rx->in_frame) {
        if (byte != LINK_SOF) {
            return LINK_ERR_NO_FRAME;
        }
        rx->in_frame = 1u;
        rx->len = 0u;
    }

    rx->buf[rx->len] = byte;
    rx->len++;

    if (rx->len < LINK_FRAME_LEN) {
        return LINK_ERR_NO_FRAME;
    }

    /* A full frame is buffered; the next byte starts a fresh hunt either way. */
    rx->in_frame = 0u;
    rx->len = 0u;

    if (crc8(&rx->buf[1], LINK_FRAME_LEN - 2u) != rx->buf[LINK_FRAME_LEN - 1u]) {
        return LINK_ERR_BAD_CRC;
    }

    frame->type = rx->buf[1];
    frame->hop  = rx->buf[2];
    frame->id   = rx->buf[3];
    frame->mv   = (uint32_t)rx->buf[4] * LINK_MV_BASE + (uint32_t)rx->buf[5];

    return LINK_OK;
}
