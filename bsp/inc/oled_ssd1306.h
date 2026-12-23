#ifndef BSP_OLED_SSD1306_H
#define BSP_OLED_SSD1306_H

#include <stdint.h>
#include "i2c.h"

#define OLED_WIDTH          128U
#define OLED_HEIGHT         64U
#define OLED_PAGES          (OLED_HEIGHT / 8U)
#define OLED_I2C_ADDR       0x3CU

typedef struct {
    uint8_t min_x;
    uint8_t max_x;
    uint8_t min_page;
    uint8_t max_page;
    uint8_t dirty;
} OLED_DirtyRect_t;

/* Pure Dirty-Rectangle helpers (host-testable) */
void OLED_DirtyReset(OLED_DirtyRect_t *rect);
void OLED_DirtyMarkPixel(OLED_DirtyRect_t *rect, uint8_t x, uint8_t y);

/* Display API */
I2C_Status_t OLED_Init(void);
void OLED_Clear(void);
void OLED_DrawPixel(uint8_t x, uint8_t y, uint8_t on);
void OLED_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t on);
void OLED_DrawChar(uint8_t x, uint8_t y, char c);
void OLED_DrawString(uint8_t x, uint8_t y, const char *str);

/**
 * @brief Flush only the modified bounding box ("Dirty Rectangle") over I2C1.
 */
I2C_Status_t OLED_FlushDirty(void);

#endif /* BSP_OLED_SSD1306_H */
