#pragma once

#include <stdint.h>

/*
 * Framing for the tile-chain protocol. This module is pure: it converts
 * between frames and bytes and touches no hardware, so main.c is responsible
 * for actually moving the bytes with the uart module.
 *
 * Wire format, 7 bytes:
 *
 *   byte 0  SOF    0x7E
 *   byte 1  TYPE   LINK_TYPE_DISCOVER | LINK_TYPE_ANNOUNCE
 *   byte 2  HOP    0..125
 *   byte 3  ID     tile id character (0 in DISCOVER)
 *   byte 4  MV_HI  millivolts / 126  (0..125)
 *   byte 5  MV_LO  millivolts % 126  (0..125)
 *   byte 6  CRC8   over bytes 1..5
 *
 * Every byte between the SOF and the CRC is held at 0x7D or below, so a 0x7E
 * can only ever be a start-of-frame. That is what makes resynchronisation
 * deterministic rather than a guess. The CRC byte itself is unconstrained and
 * may happen to equal 0x7E, which is harmless: the receiver reads a fixed
 * number of bytes after a SOF and never scans inside a frame.
 */

#define LINK_FRAME_LEN 7u
#define LINK_SOF       0x7Eu

/* Payload bytes must not collide with the SOF. */
#define LINK_BYTE_MAX 0x7Du

/* Millivolts are sent as two base-126 digits, so this is the largest value
 * that survives a round trip. */
#define LINK_MV_BASE 126u
#define LINK_MV_MAX  (LINK_MV_BASE * LINK_MV_BASE - 1u) /* 15875 */

#define LINK_HOP_MAX 125u

#define LINK_TYPE_DISCOVER 0x01u
#define LINK_TYPE_ANNOUNCE 0x02u

#define LINK_OK              0
#define LINK_ERR_NULL_ARG   -1
#define LINK_ERR_INVALID_ID -2
#define LINK_ERR_HOP_RANGE  -3
#define LINK_ERR_MV_RANGE   -4
#define LINK_ERR_TYPE       -5
#define LINK_ERR_NO_FRAME   -6
#define LINK_ERR_BAD_CRC    -7

typedef struct {
    uint8_t  type;
    uint8_t  hop;
    uint8_t  id;
    uint32_t mv;
} link_frame_t;

/*
 * Receiver state. Zero-initialise, or call link_rx_reset(), before first use.
 * One instance per port; the fields are internal and should not be read
 * directly.
 */
typedef struct {
    uint8_t buf[LINK_FRAME_LEN];
    uint8_t len;      /* bytes buffered so far, 0 when hunting for a SOF */
    uint8_t in_frame; /* nonzero once a SOF has been seen */
} link_rx_t;

/*
 * Serialises a frame into `out`, which must have room for LINK_FRAME_LEN bytes.
 *
 * frame: the frame to encode. `id` must be 0 or a byte no greater than
 *        LINK_BYTE_MAX, `hop` no greater than LINK_HOP_MAX, and `mv` no
 *        greater than LINK_MV_MAX.
 * out:   destination buffer, LINK_FRAME_LEN bytes.
 *
 * Returns LINK_OK on success, LINK_ERR_NULL_ARG if `frame` or `out` is NULL,
 * LINK_ERR_TYPE if `type` is not a recognised frame type, LINK_ERR_HOP_RANGE
 * if `hop` exceeds LINK_HOP_MAX, LINK_ERR_INVALID_ID if `id` exceeds
 * LINK_BYTE_MAX, or LINK_ERR_MV_RANGE if `mv` exceeds LINK_MV_MAX.
 */
int link_frame_encode(const link_frame_t *frame, uint8_t *out);

/*
 * Discards any partially received frame and returns to hunting for a SOF.
 *
 * rx: receiver state to reset.
 *
 * Returns LINK_OK on success, or LINK_ERR_NULL_ARG if `rx` is NULL.
 */
int link_rx_reset(link_rx_t *rx);

/*
 * Feeds one received byte into the receiver.
 *
 * Call this for every byte as it arrives. Bytes before a SOF are discarded, so
 * the receiver recovers on its own from garbage or a mid-frame disconnection.
 *
 * rx:    receiver state.
 * byte:  the received byte.
 * frame: out-parameter, populated only when LINK_OK is returned.
 *
 * Returns LINK_OK when `byte` completed a frame whose CRC checks out,
 * LINK_ERR_NO_FRAME when more bytes are needed (the common case),
 * LINK_ERR_BAD_CRC when a complete frame failed its CRC and was discarded, or
 * LINK_ERR_NULL_ARG if `rx` or `frame` is NULL.
 */
int link_rx_push(link_rx_t *rx, uint8_t byte, link_frame_t *frame);
