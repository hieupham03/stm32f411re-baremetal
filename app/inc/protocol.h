#ifndef APP_PROTOCOL_H
#define APP_PROTOCOL_H

#include <stdint.h>

#define PROTOCOL_HEADER          0xAAU
#define PROTOCOL_MAX_PAYLOAD     64U
#define PROTOCOL_BYTE_TIMEOUT_MS 50U

typedef enum {
    STATE_WAIT_HEADER = 0,
    STATE_WAIT_CMD,
    STATE_WAIT_LEN,
    STATE_WAIT_PAYLOAD,
    STATE_WAIT_CHECKSUM
} ParserState_t;

typedef struct {
    uint8_t cmd;
    uint8_t len;
    uint8_t payload[PROTOCOL_MAX_PAYLOAD];
} Packet_t;

void Protocol_Init(void);

/**
 * @brief Reset parser FSM to STATE_WAIT_HEADER if an incomplete packet exceeded
 *        PROTOCOL_BYTE_TIMEOUT_MS since the last received byte.
 */
void Protocol_CheckTimeout(uint32_t now_ms);

/**
 * @brief Parse one incoming byte with inter-byte timeout recovery.
 * @return 1 if a complete, valid packet was decoded into `packet`, 0 otherwise.
 */
uint8_t Protocol_ParseByte(uint8_t byte, uint32_t now_ms, Packet_t *packet);

/**
 * @brief Legacy byte parser without timestamp (delegates to FSM directly).
 */
uint8_t Protocol_ParseChar(uint8_t byte, Packet_t *packet);

/**
 * @brief Encode and transmit a packet over USART2 (Header | CMD | LEN | Payload | XOR).
 */
void Protocol_SendPacket(uint8_t cmd, const uint8_t *payload, uint8_t len);

#endif /* APP_PROTOCOL_H */
