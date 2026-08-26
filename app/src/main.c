#include "bsp.h"
#include "protocol.h"
#include <stddef.h>

volatile uint8_t g_mode = 0;

/**
 * @brief Tác vụ nhấp nháy LED theo chu kỳ
 */
static void Task_BlinkLED(void) {
    static uint32_t last_toggle = 0;

    if (g_mode == 0) {
        if (get_tick() - last_toggle >= 500) {
            GPIO_ToggleLED();
            last_toggle = get_tick();
        }
    }
}

/**
 * @brief Tác vụ phân tích và xử lý gói tin Protocol từ UART
 */
static void Task_ProcessProtocol(void) {
    uint8_t rx_byte;
    Packet_t rx_packet;

    // Rút từng byte từ Ring Buffer
    while (UART2_RxBuffer_Read(&rx_byte)) {
        if (Protocol_ParseChar(rx_byte, &rx_packet)) {
            switch (rx_packet.cmd) {
                case 0x01: {
                    // Lệnh 0x01: Điều khiển LED
                    if (rx_packet.len >= 1) {
                        g_mode = 1; // Tắt auto blink
                        uint8_t led_state = rx_packet.payload[0];
                        GPIO_WriteLED(led_state);

                        // Gửi phản hồi ACK (CMD = 0x81) kèm trạng thái hiện tại
                        Protocol_SendPacket(0x81, &led_state, 1);
                    }
                    break;
                }

                case 0x02: {
                    // Lệnh 0x02: Đọc nút bấm PC13
                    uint8_t btn = (uint8_t)Button_ReadState();
                    // Gửi phản hồi (CMD = 0x82)
                    Protocol_SendPacket(0x82, &btn, 1);
                    break;
                }

                case 0x03: {
                    // Lệnh 0x03: Echo toàn bộ Payload
                    // Gửi ngược lại đúng dữ liệu nhận được với CMD = 0x83
                    Protocol_SendPacket(0x83, rx_packet.payload, rx_packet.len);
                    break;
                }

                case 0x04: {
                    // Lệnh 0x04: Điều khiển chế độ Auto Blink 
                    if (rx_packet.len >= 1) {
                        if (rx_packet.payload[0] == 1) {
                            g_mode = 0; // Bật Auto Blink 500ms
                        } else {
                            g_mode = 1; // Tắt Auto Blink
                            GPIO_WriteLED(0);
                        }
                    } else {
                        g_mode = !g_mode;
                    }
                    // Gửi phản hồi ACK (CMD = 0x84) kèm trạng thái g_mode hiện tại
                    uint8_t current_blink = (g_mode == 0) ? 1 : 0;
                    Protocol_SendPacket(0x84, &current_blink, 1);
                    break;
                }

                default:
                    // Lệnh không hỗ trợ: Gửi NACK (CMD = 0xFF)
                    Protocol_SendPacket(0xFF, &rx_packet.cmd, 1);
                    break;
            }
        }
    }
}

int main(void) {
    // Khởi tạo phần cứng và bộ phân tích gói tin
    BSP_Init();
    Protocol_Init();

    const uint8_t ready_msg[] = {'R', 'E', 'A', 'D', 'Y'};
    Protocol_SendPacket(0x00, ready_msg, sizeof(ready_msg));

    while (1) {
        Task_BlinkLED();
        Task_ProcessProtocol();
    }

    return 0;
}
