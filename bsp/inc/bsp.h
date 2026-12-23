#ifndef BSP_H
#define BSP_H

#include <stdint.h>
#include <stdbool.h>

#include "gpio.h"
#include "systick.h"
#include "button.h"
#include "fault.h"
#include "uart.h"
#include "dma.h"
#include "adc.h"
#include "profiler.h"
#include "tim2.h"
#include "tim1_pwm.h"
#include "i2c.h"
#include "oled_ssd1306.h"
#include "mpu6050.h"
#include "bme280.h"
#include "power.h"
#include "flash.h"

void BSP_Init(void);

#endif /* BSP_H */
