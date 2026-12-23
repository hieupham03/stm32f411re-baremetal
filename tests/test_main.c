#include "unity_mini.h"
#include "protocol.h"
#include "uart.h"

/* --- Mock UART TX capture buffer for testing Protocol_SendPacket on Host PC --- */
static uint8_t  s_mock_tx_buf[256];
static uint16_t s_mock_tx_len = 0U;

void UART2_WriteChar(char c) {
    if (s_mock_tx_len < sizeof(s_mock_tx_buf)) {
        s_mock_tx_buf[s_mock_tx_len++] = (uint8_t)c;
    }
}

static void mock_tx_reset(void) {
    s_mock_tx_len = 0U;
    memset(s_mock_tx_buf, 0, sizeof(s_mock_tx_buf));
}

/* --- Ring Buffer helpers mirroring bsp/src/uart.c ISR + Read logic --- */
static uint8_t rb_push(UART_RingBuffer_t *rb, uint8_t byte) {
    uint16_t next_tail = (uint16_t)((rb->tail + 1U) % UART_RX_BUFFER_SIZE);
    if (next_tail != rb->head) {
        rb->buffer[rb->tail] = byte;
        rb->tail = next_tail;
        return 1U;
    }
    rb->overflow_count++;
    return 0U;
}

static uint8_t rb_pop(UART_RingBuffer_t *rb, uint8_t *out) {
    if (rb->head == rb->tail) {
        return 0U;
    }
    *out = rb->buffer[rb->head];
    rb->head = (uint16_t)((rb->head + 1U) % UART_RX_BUFFER_SIZE);
    return 1U;
}

/* ===================== PROTOCOL PARSER TESTS ===================== */

static void test_protocol_zero_length_payload(void) {
    Protocol_Init();
    Packet_t pkt;
    const uint8_t frame[] = {0xAA, 0x01, 0x00, 0x01};
    uint8_t ready = 0U;

    for (size_t i = 0U; i < sizeof(frame); i++) {
        ready = Protocol_ParseByte(frame[i], (uint32_t)i, &pkt);
    }
    TEST_ASSERT_EQUAL_UINT8(1U, ready);
    TEST_ASSERT_EQUAL_UINT8(0x01U, pkt.cmd);
    TEST_ASSERT_EQUAL_UINT8(0U, pkt.len);
}

static void test_protocol_max_64_byte_payload(void) {
    Protocol_Init();
    Packet_t pkt;
    uint8_t expected[PROTOCOL_MAX_PAYLOAD];
    uint8_t cs = (uint8_t)(0x10U ^ PROTOCOL_MAX_PAYLOAD);

    TEST_ASSERT_EQUAL_UINT8(0U, Protocol_ParseByte(0xAAU, 0U, &pkt));
    TEST_ASSERT_EQUAL_UINT8(0U, Protocol_ParseByte(0x10U, 1U, &pkt));
    TEST_ASSERT_EQUAL_UINT8(0U, Protocol_ParseByte(PROTOCOL_MAX_PAYLOAD, 2U, &pkt));

    for (uint8_t i = 0U; i < PROTOCOL_MAX_PAYLOAD; i++) {
        expected[i] = (uint8_t)(i + 1U);
        cs ^= expected[i];
        TEST_ASSERT_EQUAL_UINT8(0U, Protocol_ParseByte(expected[i], (uint32_t)(3U + i), &pkt));
    }

    uint8_t ready = Protocol_ParseByte(cs, 70U, &pkt);
    TEST_ASSERT_EQUAL_UINT8(1U, ready);
    TEST_ASSERT_EQUAL_UINT8(0x10U, pkt.cmd);
    TEST_ASSERT_EQUAL_UINT8(PROTOCOL_MAX_PAYLOAD, pkt.len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, pkt.payload, PROTOCOL_MAX_PAYLOAD);
}

static void test_protocol_bad_checksum_rejected(void) {
    Protocol_Init();
    Packet_t pkt;
    const uint8_t bad_frame[] = {0xAA, 0x02, 0x02, 0x11, 0x22, 0xFF};
    uint8_t ready = 0U;

    for (size_t i = 0U; i < sizeof(bad_frame); i++) {
        ready = Protocol_ParseByte(bad_frame[i], (uint32_t)i, &pkt);
    }
    TEST_ASSERT_EQUAL_UINT8(0U, ready);
}

static void test_protocol_oversized_length_rejected(void) {
    Protocol_Init();
    Packet_t pkt;
    const uint8_t stream[] = {
        0xAA, 0x02, (uint8_t)(PROTOCOL_MAX_PAYLOAD + 1U),
        0xAA, 0x01, 0x00, 0x01
    };
    uint8_t ready = 0U;

    for (size_t i = 0U; i < sizeof(stream); i++) {
        ready = Protocol_ParseByte(stream[i], (uint32_t)i, &pkt);
    }
    TEST_ASSERT_EQUAL_UINT8(1U, ready);
    TEST_ASSERT_EQUAL_UINT8(0x01U, pkt.cmd);
}

static void test_protocol_back_to_back_packets(void) {
    Protocol_Init();
    Packet_t pkt;
    const uint8_t stream[] = {
        0xAA, 0x01, 0x01, 0x55, (uint8_t)(0x01 ^ 0x01 ^ 0x55),
        0xAA, 0x02, 0x02, 0x12, 0x34, (uint8_t)(0x02 ^ 0x02 ^ 0x12 ^ 0x34)
    };
    uint8_t count = 0U;

    for (size_t i = 0U; i < sizeof(stream); i++) {
        if (Protocol_ParseByte(stream[i], (uint32_t)i, &pkt)) {
            count++;
        }
    }
    TEST_ASSERT_EQUAL_UINT8(2U, count);
    TEST_ASSERT_EQUAL_UINT8(0x02U, pkt.cmd);
    TEST_ASSERT_EQUAL_UINT8(2U, pkt.len);
    TEST_ASSERT_EQUAL_UINT8(0x12U, pkt.payload[0]);
    TEST_ASSERT_EQUAL_UINT8(0x34U, pkt.payload[1]);
}

static void test_protocol_encode_and_decode_roundtrip(void) {
    Protocol_Init();
    mock_tx_reset();

    const uint8_t tx_payload[4] = {'P', 'O', 'N', 'G'};
    Protocol_SendPacket(0x01U, tx_payload, 4U);
    TEST_ASSERT_EQUAL_UINT32(8U, s_mock_tx_len);

    Packet_t rx_pkt;
    uint8_t ready = 0U;
    for (uint16_t i = 0U; i < s_mock_tx_len; i++) {
        ready = Protocol_ParseByte(s_mock_tx_buf[i], (uint32_t)i, &rx_pkt);
    }
    TEST_ASSERT_EQUAL_UINT8(1U, ready);
    TEST_ASSERT_EQUAL_UINT8(0x01U, rx_pkt.cmd);
    TEST_ASSERT_EQUAL_UINT8(4U, rx_pkt.len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(tx_payload, rx_pkt.payload, 4U);
}

static void test_protocol_truncated_packet_timeout_recovery(void) {
    Protocol_Init();
    Packet_t pkt;

    /* Truncated packet: claims LEN=5, but only 1 payload byte arrives at t=0..3 ms */
    TEST_ASSERT_EQUAL_UINT8(0U, Protocol_ParseByte(0xAAU, 0U, &pkt));
    TEST_ASSERT_EQUAL_UINT8(0U, Protocol_ParseByte(0x09U, 1U, &pkt));
    TEST_ASSERT_EQUAL_UINT8(0U, Protocol_ParseByte(0x05U, 2U, &pkt));
    TEST_ASSERT_EQUAL_UINT8(0U, Protocol_ParseByte(0xABU, 3U, &pkt));

    /* After PROTOCOL_BYTE_TIMEOUT_MS (50 ms), a new valid packet arrives at t=100 ms */
    const uint8_t next_pkt[] = {0xAA, 0x02, 0x01, 0x01, (uint8_t)(0x02 ^ 0x01 ^ 0x01)};
    uint8_t ready = 0U;
    for (size_t i = 0U; i < sizeof(next_pkt); i++) {
        ready = Protocol_ParseByte(next_pkt[i], (uint32_t)(100U + i), &pkt);
    }
    TEST_ASSERT_EQUAL_UINT8(1U, ready);
    TEST_ASSERT_EQUAL_UINT8(0x02U, pkt.cmd);
    TEST_ASSERT_EQUAL_UINT8(1U, pkt.len);
    TEST_ASSERT_EQUAL_UINT8(0x01U, pkt.payload[0]);
}

/* ===================== RING BUFFER TESTS ===================== */

static void test_ring_buffer_capacity_wraparound_and_overflow_counter(void) {
    UART_RingBuffer_t rb;
    memset(&rb, 0, sizeof(rb));

    /* Usable capacity = 127 bytes (UART_RX_BUFFER_SIZE - 1) */
    for (uint16_t i = 0U; i < UART_RX_BUFFER_SIZE - 1U; i++) {
        TEST_ASSERT_EQUAL_UINT8(1U, rb_push(&rb, (uint8_t)(i & 0xFFU)));
    }
    TEST_ASSERT_EQUAL_UINT32(0U, rb.overflow_count);

    /* 3 additional pushes while full must fail and increment overflow_count to 3 */
    TEST_ASSERT_EQUAL_UINT8(0U, rb_push(&rb, 0xE1U));
    TEST_ASSERT_EQUAL_UINT8(0U, rb_push(&rb, 0xE2U));
    TEST_ASSERT_EQUAL_UINT8(0U, rb_push(&rb, 0xE3U));
    TEST_ASSERT_EQUAL_UINT32(3U, rb.overflow_count);

    /* Pop 64 bytes and push 64 new bytes to verify wrap-around */
    uint8_t b = 0U;
    for (uint16_t i = 0U; i < 64U; i++) {
        TEST_ASSERT_EQUAL_UINT8(1U, rb_pop(&rb, &b));
        TEST_ASSERT_EQUAL_UINT8((uint8_t)i, b);
    }
    for (uint16_t i = 0U; i < 64U; i++) {
        TEST_ASSERT_EQUAL_UINT8(1U, rb_push(&rb, (uint8_t)(0x80U + i)));
    }

    uint16_t drained = 0U;
    while (rb_pop(&rb, &b)) {
        drained++;
    }
    TEST_ASSERT_EQUAL_UINT32(UART_RX_BUFFER_SIZE - 1U, drained);
    TEST_ASSERT_EQUAL_UINT8(0U, rb_pop(&rb, &b));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_protocol_zero_length_payload);
    RUN_TEST(test_protocol_max_64_byte_payload);
    RUN_TEST(test_protocol_bad_checksum_rejected);
    RUN_TEST(test_protocol_oversized_length_rejected);
    RUN_TEST(test_protocol_back_to_back_packets);
    RUN_TEST(test_protocol_encode_and_decode_roundtrip);
    RUN_TEST(test_protocol_truncated_packet_timeout_recovery);
    RUN_TEST(test_ring_buffer_capacity_wraparound_and_overflow_counter);
    return UNITY_END();
}
