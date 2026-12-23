#include "protocol.h"
#ifndef HOST_TEST
#include "uart.h"
#endif

static ParserState_t current_state = STATE_WAIT_HEADER;

static Packet_t rx_packet;

static uint8_t payload_counter = 0;

static uint8_t computed_checksum = 0;

void Protocol_Init(void) {
    current_state = STATE_WAIT_HEADER;
    payload_counter = 0;
    computed_checksum = 0;
}

uint8_t Protocol_ParseChar(uint8_t byte, Packet_t *packet) {
    uint8_t packet_ready = 0;

    switch (current_state) {
        case STATE_WAIT_HEADER:
            if (byte == PROTOCOL_HEADER) {
                computed_checksum = 0;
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

            if (rx_packet.len == 0) {
                current_state = STATE_WAIT_CHECKSUM;
            }
            else {
                payload_counter = 0;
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
            /*So sánh Checksum nhận được với Checksum tự tính */
            if (byte == computed_checksum) {
                // Checksum trùng khớp 
                if (packet != 0) {
                    packet->cmd = rx_packet.cmd;
                    packet->len = rx_packet.len;
                    for (uint8_t i = 0; i < rx_packet.len; i++) {
                        packet->payload[i] = rx_packet.payload[i];
                    }
                }
                packet_ready = 1;             
            }
            current_state = STATE_WAIT_HEADER;
            break;
        default:
            current_state = STATE_WAIT_HEADER;
            break;
    }

    return packet_ready;
}

#ifndef HOST_TEST
void Protocol_SendPacket(uint8_t cmd, const uint8_t *payload, uint8_t len) {
    uint8_t checksum = 0;
    // 1. Giới hạn độ dài payload tối đa
    if (len > PROTOCOL_MAX_PAYLOAD) {
        len = PROTOCOL_MAX_PAYLOAD;
    }
    // 2. Gửi byte Header
    UART2_WriteChar(PROTOCOL_HEADER);
    // 3. Gửi Command và cập nhật Checksum
    UART2_WriteChar(cmd);
    checksum ^= cmd;
    // 4. Gửi Length và cập nhật Checksum
    UART2_WriteChar(len);
    checksum ^= len;
    // 5. Gửi từng byte Payload và cập nhật Checksum
    for (uint8_t i = 0; i < len; i++) {
        UART2_WriteChar(payload[i]);
        checksum ^= payload[i];
    }
    // 6. Gửi byte Checksum cuối cùng
    UART2_WriteChar(checksum);
}
#endif

