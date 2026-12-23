#include "protocol.h"
#include "uart.h"

static ParserState_t current_state     = STATE_WAIT_HEADER;
static Packet_t      rx_packet;
static uint8_t       payload_counter   = 0U;
static uint8_t       computed_checksum = 0U;
static uint32_t      last_byte_ms      = 0U;

void Protocol_Init(void) {
    current_state     = STATE_WAIT_HEADER;
    payload_counter   = 0U;
    computed_checksum = 0U;
    last_byte_ms      = 0U;
}

void Protocol_CheckTimeout(uint32_t now_ms) {
    if ((current_state != STATE_WAIT_HEADER) &&
        ((now_ms - last_byte_ms) >= PROTOCOL_BYTE_TIMEOUT_MS)) {
        current_state     = STATE_WAIT_HEADER;
        payload_counter   = 0U;
        computed_checksum = 0U;
    }
}

uint8_t Protocol_ParseByte(uint8_t byte, uint32_t now_ms, Packet_t *packet) {
    Protocol_CheckTimeout(now_ms);
    last_byte_ms = now_ms;
    return Protocol_ParseChar(byte, packet);
}

uint8_t Protocol_ParseChar(uint8_t byte, Packet_t *packet) {
    uint8_t packet_ready = 0U;

    switch (current_state) {
        case STATE_WAIT_HEADER:
            if (byte == PROTOCOL_HEADER) {
                computed_checksum = 0U;
                current_state = STATE_WAIT_CMD;
            }
            break;

        case STATE_WAIT_CMD:
            rx_packet.cmd = byte;
            computed_checksum ^= byte;
            current_state = STATE_WAIT_LEN;
            break;

        case STATE_WAIT_LEN:
            rx_packet.len = byte;
            if (rx_packet.len > PROTOCOL_MAX_PAYLOAD) {
                current_state = STATE_WAIT_HEADER;
                break;
            }
            computed_checksum ^= byte;

            if (rx_packet.len == 0U) {
                current_state = STATE_WAIT_CHECKSUM;
            } else {
                payload_counter = 0U;
                current_state = STATE_WAIT_PAYLOAD;
            }
            break;

        case STATE_WAIT_PAYLOAD:
            rx_packet.payload[payload_counter] = byte;
            computed_checksum ^= byte;
            payload_counter++;

            if (payload_counter == rx_packet.len) {
                current_state = STATE_WAIT_CHECKSUM;
            }
            break;

        case STATE_WAIT_CHECKSUM:
            if (byte == computed_checksum) {
                if (packet != 0) {
                    packet->cmd = rx_packet.cmd;
                    packet->len = rx_packet.len;
                    for (uint8_t i = 0U; i < rx_packet.len; i++) {
                        packet->payload[i] = rx_packet.payload[i];
                    }
                }
                packet_ready = 1U;
            }
            current_state = STATE_WAIT_HEADER;
            break;

        default:
            current_state = STATE_WAIT_HEADER;
            break;
    }

    return packet_ready;
}

void Protocol_SendPacket(uint8_t cmd, const uint8_t *payload, uint8_t len) {
    uint8_t checksum = 0U;

    if (len > PROTOCOL_MAX_PAYLOAD) {
        len = PROTOCOL_MAX_PAYLOAD;
    }

    UART2_WriteChar((char)PROTOCOL_HEADER);

    UART2_WriteChar((char)cmd);
    checksum ^= cmd;

    UART2_WriteChar((char)len);
    checksum ^= len;

    for (uint8_t i = 0U; i < len; i++) {
        UART2_WriteChar((char)payload[i]);
        checksum ^= payload[i];
    }

    UART2_WriteChar((char)checksum);
}
