#include <stdint.h>
#include <stdbool.h>
#include "stm32f411xe.h"
#include "gpio.h"
#include "systick.h"
#include "uart.h"
#include "dma.h"
#include "protocol.h"
#include "main.h"

/* --- Cấu hình chế độ chạy --- */
#define MODE_GPIO           1
#define MODE_SYSTICK        2
#define MODE_UART           3
#define MODE_EXTI           4
#define MODE_PROTOCOL       5
#define MODE_DMA            6

#define APP_MODE            MODE_DMA

/* --- Khai báo hàm --- */
static void bsp_init(void);
static void app_gpio_run(void);
static void app_systick_run(void);
static void app_uart_run(void);
static void app_exti_run(void);
static void app_protocol_run(void);
static void app_dma_run(void);

int main(void) {
    bsp_init();

#if (APP_MODE == MODE_GPIO)
    app_gpio_run();
#elif (APP_MODE == MODE_SYSTICK)
    app_systick_run();
#elif (APP_MODE == MODE_UART)
    app_uart_run();
#elif (APP_MODE == MODE_EXTI)
    app_exti_run();
#elif (APP_MODE == MODE_PROTOCOL)
    app_protocol_run();
#elif (APP_MODE == MODE_DMA)
    app_dma_run();
#endif

    return 0;
}

/* Khởi tạo ngoại vi */
static void bsp_init(void) {
    systick_init();
    gpio_init();
    uart2_init(115200);
    dma1_usart2_tx_init();
}

/* 1. Test GPIO (Nút nhấn & LED) */
static void app_gpio_run(void) {
    while (1) {
        if (gpio_read_pin(GPIOC, 13) == 0) {
            gpio_set_pin(GPIOA, 5);
        } else {
            gpio_reset_pin(GPIOA, 5);
        }
    }
}

/* 2. Test SysTick Delay */
static void app_systick_run(void) {
    while (1) {
        gpio_toggle_pin(GPIOA, 5);
        systick_delay_ms(500);
    }
}

/* 3. Test UART Echo */
static void app_uart_run(void) {
    uart_send_string("UART Echo Mode Ready\r\n");
    while (1) {
        char c = uart_read_char();
        uart_send_char(c);
    }
}

/* 4. Test Ngắt ngoài EXTI */
static void app_exti_run(void) {
    uart_send_string("EXTI Mode Ready\r\n");
    while (1) {
        __WFI();
    }
}

/* 5. Giao thức Protocol & Parser */
static void app_protocol_run(void) {
    uart_send_string("Protocol Mode Ready\r\n");
    while (1) {
        if (protocol_is_packet_ready()) {
            protocol_process_command();
        }
    }
}

/* 6. Truyền UART tốc độ cao qua DMA */
static void app_dma_run(void) {
    const uint8_t msg[] = "[DMA] Data transferred without CPU overhead!\r\n";
    uint32_t last_tick = 0;

    while (1) {
        /* Gửi chuỗi định kỳ 1 giây qua DMA */
        if (systick_get_tick() - last_tick >= 1000) {
            last_tick = systick_get_tick();

            if (dma1_usart2_tx_is_completed()) {
                dma1_usart2_tx_start(msg, sizeof(msg) - 1);
            }
        }

        /* CPU xử lý tác vụ khác đồng thời */
        gpio_toggle_pin(GPIOA, 5);
        systick_delay_ms(100);
    }
}
