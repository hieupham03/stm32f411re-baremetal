#ifndef APP_PROTOCOL_H
#define APP_PROTOCOL_H

#include <stdint.h>

#define PROTOCOL_HEADER        0xAA
#define PROTOCOL_MAX_PAYLOAD   64

/**
 * @brief Định nghĩa các trạng thái của bộ phân tích cú pháp (Protocol Parser States)
 */
typedef enum {
    STATE_WAIT_HEADER = 0,
    STATE_WAIT_CMD,
    STATE_WAIT_LEN,
    STATE_WAIT_PAYLOAD,
    STATE_WAIT_CHECKSUM
} ParserState_t;

/**
 * @brief Cấu trúc lưu trữ một gói tin hoàn chỉnh sau khi giải mã
 */
typedef struct {
    uint8_t cmd;                   // Mã lệnh điều khiển
    uint8_t len;                   // Độ dài phần Payload thực tế
    uint8_t payload[PROTOCOL_MAX_PAYLOAD]; // Mảng chứa dữ liệu Payload
} Packet_t;

/**
 * @brief Khởi tạo bộ phân tích cú pháp gói tin
 */
void Protocol_Init(void);

/**
 * @brief Phân tích cú pháp từng ký tự nhận được qua UART
 * @param byte: Byte vừa nhận được từ UART
 * @param[out] packet: Con trỏ trỏ tới struct để ghi kết quả nếu nhận thành công gói tin
 * @return 1 nếu giải mã thành công một gói tin hợp lệ (Checksum đúng), 0 nếu đang trong tiến trình nhận
 * 
 * Hàm này hoạt động theo mô hình State Machine (máy trạng thái). Mỗi khi nhận được 1 byte mới từ UART,
 * ta truyền byte đó vào hàm này để cập nhật trạng thái nhận. Hàm này hoàn toàn phi chặn (non-blocking).
 */
uint8_t Protocol_ParseChar(uint8_t byte, Packet_t *packet);

/**
 * @brief Đóng gói và gửi một gói tin từ MCU lên PC
 * @param cmd: Mã lệnh gửi đi
 * @param payload: Mảng dữ liệu payload cần gửi
 * @param len: Độ dài payload
 * 
 * Hàm này sẽ:
 * 1. Gửi Header (0xAA)
 * 2. Gửi Command
 * 3. Gửi Length
 * 4. Gửi lần lượt các byte trong Payload
 * 5. Tính toán Checksum và gửi byte Checksum cuối cùng
 */
void Protocol_SendPacket(uint8_t cmd, const uint8_t *payload, uint8_t len);

#endif // APP_PROTOCOL_H
