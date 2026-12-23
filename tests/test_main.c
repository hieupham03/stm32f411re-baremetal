#include "unity_mini.h"
#include "protocol.h"
#include "crc32.h"
#include "uart.h"
#include "oled_ssd1306.h"

/* --- Helper Ring Buffer ops mirroring bsp/src/uart.c for Host-PC verification --- */
static uint8_t rb_push(UART_RingBuffer_t *rb, uint8_t byte) {
    uint16_t next_tail = (uint16_t)((rb->tail + 1U) % UART_RX_BUFFER_SIZE);
    if (next_tail == rb->head) {
        return 0U; /* Full */
    }
    rb->buffer[rb->tail] = byte;
    rb->tail = next_tail;
    return 1U;
}

static uint8_t rb_pop(UART_RingBuffer_t *rb, uint8_t *out) {
    if (rb->head == rb->tail) {
        return 0U; /* Empty */
    }
    *out = rb->buffer[rb->head];
    rb->head = (uint16_t)((rb->head + 1U) % UART_RX_BUFFER_SIZE);
    return 1U;
}

/* --- Minimal Dirty Rect helpers verified on Host --- */
static void host_dirty_reset(OLED_DirtyRect_t *rect) {
    rect->min_x    = OLED_WIDTH - 1U;
    rect->max_x    = 0U;
    rect->min_page = OLED_PAGES - 1U;
    rect->max_page = 0U;
    rect->dirty    = 0U;
}

static void host_dirty_mark(OLED_DirtyRect_t *rect, uint8_t x, uint8_t y) {
    if ((x >= OLED_WIDTH) || (y >= OLED_HEIGHT)) {
        return;
    }
    uint8_t page = (uint8_t)(y >> 3U);
    if (!rect->dirty) {
        rect->min_x = rect->max_x = x;
        rect->min_page = rect->max_page = page;
        rect->dirty = 1U;
    } else {
        if (x < rect->min_x)       { rect->min_x = x; }
        if (x > rect->max_x)       { rect->max_x = x; }
        if (page < rect->min_page) { rect->min_page = page; }
        if (page > rect->max_page) { rect->max_page = page; }
    }
}

/* ===================== PROTOCOL PARSER TESTS ===================== */

static void test_protocol_valid_packet_with_payload(void) {
    Protocol_Init();
    Packet_t pkt;
    memset(&pkt, 0, sizeof(pkt));

    /* Frame: [0xAA | CMD=0x02 | LEN=3 | 0x10, 0x20, 0x30 | XOR=0x02^3^0x10^0x20^0x30=0x01] */
    const uint8_t frame[] = {0xAA, 0x02, 0x03, 0x10, 0x20, 0x30, (uint8_t)(0x02 ^ 0x03 ^ 0x10 ^ 0x20 ^ 0x30)};
    uint8_t ready = 0U;
    for (size_t i = 0U; i < sizeof(frame); i++) {
        ready = Protocol_ParseChar(frame[i], &pkt);
        if (i < sizeof(frame) - 1U) {
            TEST_ASSERT_EQUAL_UINT8(0U, ready);
        }
    }
    TEST_ASSERT_EQUAL_UINT8(1U, ready);
    TEST_ASSERT_EQUAL_UINT8(0x02U, pkt.cmd);
    TEST_ASSERT_EQUAL_UINT8(3U, pkt.len);
    const uint8_t expected[3] = {0x10, 0x20, 0x30};
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, pkt.payload, 3U);
}

static void test_protocol_zero_length_payload(void) {
    Protocol_Init();
    Packet_t pkt;
    /* Frame: [0xAA | CMD=0x01 | LEN=0 | XOR=0x01] */
    const uint8_t frame[] = {0xAA, 0x01, 0x00, 0x01};
    uint8_t ready = 0U;
    for (size_t i = 0U; i < sizeof(frame); i++) {
        ready = Protocol_ParseChar(frame[i], &pkt);
    }
    TEST_ASSERT_EQUAL_UINT8(1U, ready);
    TEST_ASSERT_EQUAL_UINT8(0x01U, pkt.cmd);
    TEST_ASSERT_EQUAL_UINT8(0U, pkt.len);
}

static void test_protocol_noise_and_bad_checksum_recovery(void) {
    Protocol_Init();
    Packet_t pkt;
    /* Noise + bad checksum packet + valid packet */
    const uint8_t stream[] = {
        0x12, 0x34, 0xFF,                  /* Garbage noise */
        0xAA, 0x05, 0x01, 0x77, 0x00,      /* Bad checksum (should be 0x05^1^0x77=0x73) */
        0xAA, 0x03, 0x01, 0x55, (uint8_t)(0x03 ^ 0x01 ^ 0x55) /* Valid */
    };
    uint8_t valid_count = 0U;
    for (size_t i = 0U; i < sizeof(stream); i++) {
        if (Protocol_ParseChar(stream[i], &pkt)) {
            valid_count++;
        }
    }
    TEST_ASSERT_EQUAL_UINT8(1U, valid_count);
    TEST_ASSERT_EQUAL_UINT8(0x03U, pkt.cmd);
    TEST_ASSERT_EQUAL_UINT8(0x55U, pkt.payload[0]);
}

static void test_protocol_rejects_oversized_length(void) {
    Protocol_Init();
    Packet_t pkt;
    const uint8_t stream[] = {
        0xAA, 0x02, (uint8_t)(PROTOCOL_MAX_PAYLOAD + 1U), /* Oversized -> reset FSM */
        0xAA, 0x01, 0x00, 0x01                            /* Next valid packet */
    };
    uint8_t ready = 0U;
    for (size_t i = 0U; i < sizeof(stream); i++) {
        ready = Protocol_ParseChar(stream[i], &pkt);
    }
    TEST_ASSERT_EQUAL_UINT8(1U, ready);
    TEST_ASSERT_EQUAL_UINT8(0x01U, pkt.cmd);
}

/* ===================== RING BUFFER TESTS ===================== */

static void test_ring_buffer_fill_drain_and_wraparound(void) {
    UART_RingBuffer_t rb;
    memset(&rb, 0, sizeof(rb));

    /* Capacity is UART_RX_BUFFER_SIZE - 1 */
    for (uint16_t i = 0U; i < UART_RX_BUFFER_SIZE - 1U; i++) {
        TEST_ASSERT_EQUAL_UINT8(1U, rb_push(&rb, (uint8_t)(i & 0xFFU)));
    }
    /* Next push must fail (full) */
    TEST_ASSERT_EQUAL_UINT8(0U, rb_push(&rb, 0xEEU));

    /* Pop half, push again to verify wrap-around */
    uint8_t b = 0U;
    for (uint16_t i = 0U; i < 64U; i++) {
        TEST_ASSERT_EQUAL_UINT8(1U, rb_pop(&rb, &b));
        TEST_ASSERT_EQUAL_UINT8((uint8_t)i, b);
    }
    for (uint16_t i = 0U; i < 64U; i++) {
        TEST_ASSERT_EQUAL_UINT8(1U, rb_push(&rb, (uint8_t)(0xA0U + i)));
    }

    /* Drain remaining 127 bytes */
    uint16_t count = 0U;
    while (rb_pop(&rb, &b)) {
        count++;
    }
    TEST_ASSERT_EQUAL_UINT32(UART_RX_BUFFER_SIZE - 1U, count);
    TEST_ASSERT_EQUAL_UINT8(0U, rb_pop(&rb, &b));
}

/* ===================== CRC32 TESTS ===================== */

static void test_crc32_ieee_standard_vector(void) {
    const uint8_t vec[] = "123456789";
    uint32_t crc = CRC32_Calculate(vec, 9U);
    TEST_ASSERT_EQUAL_UINT32(0xCBF43926UL, crc);

    /* Incremental update must match single-shot calculation */
    uint32_t inc = CRC32_Update(0U, vec, 4U);
    inc = CRC32_Update(inc, vec + 4U, 5U);
    TEST_ASSERT_EQUAL_UINT32(0xCBF43926UL, inc);
}

/* ===================== DIRTY RECTANGLES TESTS ===================== */

static void test_oled_dirty_rect_bounding_box(void) {
    OLED_DirtyRect_t rect;
    host_dirty_reset(&rect);
    TEST_ASSERT_FALSE(rect.dirty);

    host_dirty_mark(&rect, 10U, 12U); /* page 1 */
    TEST_ASSERT_TRUE(rect.dirty);
    TEST_ASSERT_EQUAL_UINT8(10U, rect.min_x);
    TEST_ASSERT_EQUAL_UINT8(10U, rect.max_x);
    TEST_ASSERT_EQUAL_UINT8(1U, rect.min_page);
    TEST_ASSERT_EQUAL_UINT8(1U, rect.max_page);

    host_dirty_mark(&rect, 50U, 35U); /* page 4 */
    host_dirty_mark(&rect, 200U, 100U); /* out-of-bounds -> ignored */
    TEST_ASSERT_EQUAL_UINT8(10U, rect.min_x);
    TEST_ASSERT_EQUAL_UINT8(50U, rect.max_x);
    TEST_ASSERT_EQUAL_UINT8(1U, rect.min_page);
    TEST_ASSERT_EQUAL_UINT8(4U, rect.max_page);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_protocol_valid_packet_with_payload);
    RUN_TEST(test_protocol_zero_length_payload);
    RUN_TEST(test_protocol_noise_and_bad_checksum_recovery);
    RUN_TEST(test_protocol_rejects_oversized_length);
    RUN_TEST(test_ring_buffer_fill_drain_and_wraparound);
    RUN_TEST(test_crc32_ieee_standard_vector);
    RUN_TEST(test_oled_dirty_rect_bounding_box);
    return UNITY_END();
}
