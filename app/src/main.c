#include <stdint.h>
#include <stdbool.h>
#include "bsp.h"
#include "protocol.h"
#include "crc32.h"
#include "main.h"

/* --- Select active firmware demo mode --- */
#define MODE_FULL_SYSTEM    0   /* Integrated: DMA UART + Protocol + ADC + PWM + I2C/OLED + Profiler */
#define MODE_BLINK_SYSTICK  1   /* Stage 2: Non-blocking LED blink + EXTI button */
#define MODE_TIM2_PWM       2   /* Stage 4: TIM2 1ms tick + TIM1 PWM breathing LED on PA8 */
#define MODE_DMA_PROFILE    3   /* Stage 3: Polling vs DMA CPU profiling + ADC DMA */
#define MODE_SLEEP_EXTI     4   /* Stage 6: Sleep Mode awakened by PC13 EXTI */
#define MODE_FLASH_CONFIG   5   /* Stage 7: Internal Flash Sector 7 read/write/verify */
#define MODE_HARDFAULT_LAB  6   /* Stage 2: Intentional HardFault for GDB PC/LR analysis */

#ifndef APP_MODE
#define APP_MODE            MODE_FULL_SYSTEM
#endif

/* Protocol command IDs */
#define CMD_PING            0x01U
#define CMD_SET_LED         0x02U
#define CMD_SET_PWM         0x03U
#define CMD_GET_TELEMETRY   0x04U
#define CMD_ENTER_SLEEP     0x05U

/* Minimal integer-to-ASCII helper (no stdio/printf needed in bare-metal) */
static void uart_send_uint(uint32_t val) {
    char buf[12];
    uint8_t i = 0U;
    if (val == 0U) {
        UART2_WriteChar('0');
        return;
    }
    while (val > 0U) {
        buf[i++] = (char)('0' + (val % 10U));
        val /= 10U;
    }
    while (i > 0U) {
        UART2_WriteChar(buf[--i]);
    }
}

static void handle_protocol_packet(const Packet_t *pkt) {
    switch (pkt->cmd) {
        case CMD_PING: {
            static const uint8_t pong[4] = {'P', 'O', 'N', 'G'};
            Protocol_SendPacket(CMD_PING, pong, 4U);
            break;
        }
        case CMD_SET_LED: {
            if (pkt->len >= 1U) {
                GPIO_WriteLED(pkt->payload[0]);
                Protocol_SendPacket(CMD_SET_LED, &pkt->payload[0], 1U);
            }
            break;
        }
        case CMD_SET_PWM: {
            if (pkt->len >= 1U) {
                TIM1_PWM_SetDuty(pkt->payload[0]);
                Protocol_SendPacket(CMD_SET_PWM, &pkt->payload[0], 1U);
            }
            break;
        }
        case CMD_GET_TELEMETRY: {
            uint16_t adc_avg = ADC1_DMA_GetAverage();
            uint32_t ticks   = TIM2_GetTicks();
            uint8_t resp[6];
            resp[0] = (uint8_t)(adc_avg & 0xFFU);
            resp[1] = (uint8_t)(adc_avg >> 8U);
            resp[2] = (uint8_t)(ticks & 0xFFU);
            resp[3] = (uint8_t)((ticks >> 8U) & 0xFFU);
            resp[4] = (uint8_t)((ticks >> 16U) & 0xFFU);
            resp[5] = (uint8_t)((ticks >> 24U) & 0xFFU);
            Protocol_SendPacket(CMD_GET_TELEMETRY, resp, 6U);
            break;
        }
        case CMD_ENTER_SLEEP: {
            UART2_WriteString("[PWR] Entering Sleep Mode (press B1 PC13 to wake)...\r\n");
            Power_EnterSleepUntilEXTI();
            UART2_WriteString("[PWR] Woke up from Sleep Mode!\r\n");
            break;
        }
        default:
            break;
    }
}

#if (APP_MODE == MODE_FULL_SYSTEM)
static void app_run_full_system(void) {
    static const uint8_t dma_banner[] = "[DMA] STM32F411RE Bare-Metal System Online (100 MHz)\r\n";

    Protocol_Init();

    bool oled_ok   = (OLED_Init() == I2C_OK);
    bool bme_ok    = (BME280_Init() == I2C_OK);
    bool mpu_ok    = (MPU6050_Init() == I2C_OK);

    if (oled_ok) {
        OLED_DrawRect(0U, 0U, OLED_WIDTH, OLED_HEIGHT, 1U);
        OLED_DrawString(6U, 6U,  "STM32F411RE BARE");
        OLED_DrawString(6U, 18U, "SYSCLK: 100 MHZ");
        OLED_FlushDirty();
    }

    if (DMA1_USART2_TxIsIdle()) {
        DMA1_USART2_TxStart(dma_banner, (uint16_t)(sizeof(dma_banner) - 1U));
    }

    uint32_t last_led_tick    = 0U;
    uint32_t last_sensor_tick = 0U;
    uint8_t  pwm_duty         = 0U;
    int8_t   pwm_dir          = 5;
    Packet_t rx_pkt;

    while (1) {
        uint32_t now = get_tick();

        /* 1. Drain UART RX Circular DMA buffer into Protocol Parser (zero per-byte IRQ) */
        uint8_t rx_byte = 0U;
        while (DMA1_USART2_RxReadByte(&rx_byte)) {
            if (Protocol_ParseChar(rx_byte, &rx_pkt)) {
                handle_protocol_packet(&rx_pkt);
            }
        }

        /* 2. Handle EXTI13 Blue User Button event */
        if (Button_WasPressed()) {
            GPIO_ToggleLED();
            if (DMA1_USART2_TxIsIdle()) {
                static const uint8_t btn_msg[] = "[EXTI] Button PC13 pressed\r\n";
                DMA1_USART2_TxStart(btn_msg, (uint16_t)(sizeof(btn_msg) - 1U));
            }
        }

        /* 3. Non-blocking heartbeat LED + TIM1 PWM breathing effect every 100 ms */
        if ((now - last_led_tick) >= 100U) {
            last_led_tick = now;
            GPIO_ToggleLED();

            int16_t next_duty = (int16_t)pwm_duty + pwm_dir;
            if (next_duty >= 100) {
                next_duty = 100;
                pwm_dir = -5;
            } else if (next_duty <= 0) {
                next_duty = 0;
                pwm_dir = 5;
            }
            pwm_duty = (uint8_t)next_duty;
            TIM1_PWM_SetDuty(pwm_duty);
        }

        /* 4. Periodic sensor & OLED Dirty-Rect update every 1000 ms */
        if ((now - last_sensor_tick) >= 1000U) {
            last_sensor_tick = now;
            uint16_t adc_mv = (uint16_t)ADC1_ToMillivolts(ADC1_DMA_GetAverage());
            (void)adc_mv;

            if (bme_ok) {
                BME280_Data_t env;
                if (BME280_Read(&env) != I2C_OK) {
                    I2C1_BusRecover();
                }
            }
            if (mpu_ok) {
                MPU6050_Data_t imu;
                if (MPU6050_ReadScaled(&imu) != I2C_OK) {
                    I2C1_BusRecover();
                }
            }
            if (oled_ok) {
                OLED_DrawString(6U, 34U, "DMA+PWM+I2C OK");
                if (OLED_FlushDirty() != I2C_OK) {
                    I2C1_BusRecover();
                }
            }
        }
    }
}
#elif (APP_MODE == MODE_BLINK_SYSTICK)
static void app_run_blink(void) {
    uint32_t last = 0U;
    uint32_t interval = 500U;
    while (1) {
        if (Button_WasPressed()) {
            interval = (interval == 500U) ? 100U : 500U;
        }
        if ((get_tick() - last) >= interval) {
            last = get_tick();
            GPIO_ToggleLED();
        }
    }
}
#elif (APP_MODE == MODE_TIM2_PWM)
static void app_run_tim2_pwm(void) {
    uint8_t duty = 0U;
    int8_t step = 1;
    uint32_t last = 0U;
    while (1) {
        if ((TIM2_GetTicks() - last) >= 20U) {
            last = TIM2_GetTicks();
            TIM1_PWM_SetDuty(duty);
            if (duty == 100U) { step = -1; }
            else if (duty == 0U) { step = 1; }
            duty = (uint8_t)((int16_t)duty + step);
        }
    }
}
#elif (APP_MODE == MODE_DMA_PROFILE)
static void app_run_dma_profile(void) {
    static const uint8_t payload[] = "0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF\r\n";

    /* Measure CPU cycles for Polling TX */
    uint32_t t0 = Profiler_GetCycles();
    UART2_WriteString((const char *)payload);
    uint32_t poll_cycles = Profiler_GetCycles() - t0;

    /* Measure CPU cycles for DMA TX initiation */
    uint32_t t1 = Profiler_GetCycles();
    if (DMA1_USART2_TxIsIdle()) {
        DMA1_USART2_TxStart(payload, (uint16_t)(sizeof(payload) - 1U));
    }
    uint32_t dma_cycles = Profiler_GetCycles() - t1;
    while (!DMA1_USART2_TxIsIdle()) {
    }

    UART2_WriteString("\r\n[PROFILE] Polling TX (us): ");
    uart_send_uint(Profiler_CyclesToUs(poll_cycles));
    UART2_WriteString("\r\n[PROFILE] DMA TX setup (us): ");
    uart_send_uint(Profiler_CyclesToUs(dma_cycles));
    UART2_WriteString("\r\n[ADC-DMA] PA0 (mV): ");
    uart_send_uint(ADC1_ToMillivolts(ADC1_DMA_GetAverage()));
    UART2_WriteString("\r\n");

    while (1) {
        Power_EnterSleep();
    }
}
#elif (APP_MODE == MODE_SLEEP_EXTI)
static void app_run_sleep_exti(void) {
    while (1) {
        UART2_WriteString("[PWR] Sleeping... press PC13 to wake.\r\n");
        while (!(USART2->SR & USART_SR_TC)) {
        }
        Power_EnterSleepUntilEXTI();
        GPIO_ToggleLED();
        UART2_WriteString("[PWR] Awake! Press count = ");
        uart_send_uint(Button_GetPressCount());
        UART2_WriteString("\r\n");
        delay_ms(60U); /* Allow debounce window to advance before next sleep */
    }
}
#elif (APP_MODE == MODE_FLASH_CONFIG)
static void app_run_flash_config(void) {
    const uint32_t magic = 0xCAFEBABEUL;
    Flash_Unlock();
    Flash_EraseSector(7U);
    Flash_WriteWord(FLASH_CONFIG_ADDR, magic);
    Flash_Lock();

    uint32_t readback = Flash_ReadWord(FLASH_CONFIG_ADDR);
    if (readback == magic) {
        UART2_WriteString("[FLASH] Sector 7 verify OK!\r\n");
        GPIO_WriteLED(1U);
    } else {
        UART2_WriteString("[FLASH] Sector 7 verify FAILED!\r\n");
    }
    while (1) {
        Power_EnterSleep();
    }
}
#elif (APP_MODE == MODE_HARDFAULT_LAB)
static void app_run_hardfault_lab(void) {
    UART2_WriteString("[FAULT] Triggering intentional HardFault for GDB lab...\r\n");
    delay_ms(50U);
    Fault_TriggerTest();
    while (1) {
    }
}
#endif

int main(void) {
    BSP_Init();

    /* Keep uart_send_uint referenced cleanly across all build modes */
    (void)uart_send_uint;
    (void)handle_protocol_packet;

#if (APP_MODE == MODE_FULL_SYSTEM)
    app_run_full_system();
#elif (APP_MODE == MODE_BLINK_SYSTICK)
    app_run_blink();
#elif (APP_MODE == MODE_TIM2_PWM)
    app_run_tim2_pwm();
#elif (APP_MODE == MODE_DMA_PROFILE)
    app_run_dma_profile();
#elif (APP_MODE == MODE_SLEEP_EXTI)
    app_run_sleep_exti();
#elif (APP_MODE == MODE_FLASH_CONFIG)
    app_run_flash_config();
#elif (APP_MODE == MODE_HARDFAULT_LAB)
    app_run_hardfault_lab();
#endif

    return 0;
}
