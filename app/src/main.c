#include <stdint.h>
#include <stdbool.h>
#include "bsp.h"
#include "protocol.h"
#include "main.h"

/* --- Select active demo mode (Polling TX and DMA TX are strictly separated) --- */
#define MODE_BLINK_EXTI     1   /* Non-blocking SysTick LED blink + EXTI13 button debounce */
#define MODE_UART_ECHO      2   /* Interrupt-driven UART2 RX Ring Buffer echo */
#define MODE_PROTOCOL       3   /* Interrupt RX + FSM Packet Parser (Polling TX only) */
#define MODE_DMA_TX         4   /* Non-blocking USART2 TX prototype via DMA1 Stream 6 only */

#ifndef APP_MODE
#define APP_MODE            MODE_PROTOCOL
#endif

/* Supported Protocol Commands */
#define CMD_PING            0x01U
#define CMD_LED_CTRL        0x02U
#define CMD_GET_BTN_COUNT   0x03U

static void handle_packet(const Packet_t *pkt) {
    switch (pkt->cmd) {
        case CMD_PING: {
            static const uint8_t pong[4] = {'P', 'O', 'N', 'G'};
            Protocol_SendPacket(CMD_PING, pong, 4U);
            break;
        }
        case CMD_LED_CTRL: {
            if (pkt->len >= 1U) {
                GPIO_WriteLED(pkt->payload[0]);
                Protocol_SendPacket(CMD_LED_CTRL, &pkt->payload[0], 1U);
            }
            break;
        }
        case CMD_GET_BTN_COUNT: {
            uint32_t count = Button_GetPressCount();
            uint8_t resp[4] = {
                (uint8_t)(count & 0xFFU),
                (uint8_t)((count >> 8U) & 0xFFU),
                (uint8_t)((count >> 16U) & 0xFFU),
                (uint8_t)((count >> 24U) & 0xFFU)
            };
            Protocol_SendPacket(CMD_GET_BTN_COUNT, resp, 4U);
            break;
        }
        default:
            break;
    }
}

#if (APP_MODE == MODE_BLINK_EXTI)
static void app_run(void) {
    uint32_t last_tick = 0U;
    uint32_t period_ms = 500U;

    while (1) {
        if (Button_WasPressed()) {
            period_ms = (period_ms == 500U) ? 100U : 500U;
        }
        if ((get_tick() - last_tick) >= period_ms) {
            last_tick = get_tick();
            GPIO_ToggleLED();
        }
    }
}
#elif (APP_MODE == MODE_UART_ECHO)
static void app_run(void) {
    UART2_WriteString("UART2 RXNE Interrupt + Ring Buffer Echo Ready\r\n");
    while (1) {
        uint8_t ch = 0U;
        if (UART2_RxBuffer_Read(&ch)) {
            UART2_WriteChar((char)ch);
        }
    }
}
#elif (APP_MODE == MODE_PROTOCOL)
static void app_run(void) {
    uint32_t last_tick = 0U;
    Packet_t pkt;

    Protocol_Init();
    UART2_WriteString("[SYS] Protocol Mode Ready (100 MHz, UART RX IRQ + FSM Parser)\r\n");

    while (1) {
        uint32_t now = get_tick();

        /* 1. Reset FSM if an incomplete packet timed out */
        Protocol_CheckTimeout(now);

        /* 2. Drain interrupt-driven UART RX ring buffer into FSM packet parser */
        uint8_t rx_byte = 0U;
        while (UART2_RxBuffer_Read(&rx_byte)) {
            if (Protocol_ParseByte(rx_byte, now, &pkt)) {
                handle_packet(&pkt);
            }
        }

        /* 3. Handle debounced EXTI13 Blue User Button presses (Polling TX only) */
        if (Button_WasPressed()) {
            GPIO_ToggleLED();
            UART2_WriteString("[EXTI13] Button PC13 pressed\r\n");
        }

        /* 4. Non-blocking LED heartbeat every 500 ms */
        if ((now - last_tick) >= 500U) {
            last_tick = now;
            GPIO_ToggleLED();
        }
    }
}
#elif (APP_MODE == MODE_DMA_TX)
static void app_run(void) {
    static const uint8_t msg[] = "[DMA] USART2 TX transferred via DMA1 Stream 6 without CPU overhead\r\n";
    uint32_t last_tx_tick  = 0U;
    uint32_t last_led_tick = 0U;

    /* Enable DMA1 Stream 6 TX exclusively in DMA mode (no Polling TX contention) */
    DMA1_USART2_TxInit();

    while (1) {
        uint32_t now = get_tick();

        if ((now - last_tx_tick) >= 1000U) {
            last_tx_tick = now;
            if (DMA1_USART2_TxIsIdle()) {
                DMA1_USART2_TxStart(msg, (uint16_t)(sizeof(msg) - 1U));
            }
        }

        if ((now - last_led_tick) >= 100U) {
            last_led_tick = now;
            GPIO_ToggleLED();
        }
    }
}
#endif

int main(void) {
    BSP_Init();
    (void)handle_packet;
    app_run();
    return 0;
}
