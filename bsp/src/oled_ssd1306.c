#include "oled_ssd1306.h"

static uint8_t          s_fb[OLED_PAGES][OLED_WIDTH];
static OLED_DirtyRect_t s_dirty;

/* Compact 5x7 ASCII font for ' ' (32) .. 'Z' (90) + lowercase mapped to uppercase */
static const uint8_t s_font5x7[][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, /* ' ' */
    {0x00, 0x00, 0x5F, 0x00, 0x00}, /* '!' */
    {0x00, 0x07, 0x00, 0x07, 0x00}, /* '"' */
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, /* '#' */
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, /* '$' */
    {0x23, 0x13, 0x08, 0x64, 0x62}, /* '%' */
    {0x36, 0x49, 0x55, 0x22, 0x50}, /* '&' */
    {0x00, 0x05, 0x03, 0x00, 0x00}, /* ''' */
    {0x00, 0x1C, 0x22, 0x41, 0x00}, /* '(' */
    {0x00, 0x41, 0x22, 0x1C, 0x00}, /* ')' */
    {0x14, 0x08, 0x3E, 0x08, 0x14}, /* '*' */
    {0x08, 0x08, 0x3E, 0x08, 0x08}, /* '+' */
    {0x00, 0x50, 0x30, 0x00, 0x00}, /* ',' */
    {0x08, 0x08, 0x08, 0x08, 0x08}, /* '-' */
    {0x00, 0x60, 0x60, 0x00, 0x00}, /* '.' */
    {0x20, 0x10, 0x08, 0x04, 0x02}, /* '/' */
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, /* '0' */
    {0x00, 0x42, 0x7F, 0x40, 0x00}, /* '1' */
    {0x42, 0x61, 0x51, 0x49, 0x46}, /* '2' */
    {0x21, 0x41, 0x45, 0x4B, 0x31}, /* '3' */
    {0x18, 0x14, 0x12, 0x7F, 0x10}, /* '4' */
    {0x27, 0x45, 0x45, 0x45, 0x39}, /* '5' */
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, /* '6' */
    {0x01, 0x71, 0x09, 0x05, 0x03}, /* '7' */
    {0x36, 0x49, 0x49, 0x49, 0x36}, /* '8' */
    {0x06, 0x49, 0x49, 0x29, 0x1E}, /* '9' */
    {0x00, 0x36, 0x36, 0x00, 0x00}, /* ':' */
    {0x00, 0x56, 0x36, 0x00, 0x00}, /* ';' */
    {0x08, 0x14, 0x22, 0x41, 0x00}, /* '<' */
    {0x14, 0x14, 0x14, 0x14, 0x14}, /* '=' */
    {0x00, 0x41, 0x22, 0x14, 0x08}, /* '>' */
    {0x02, 0x01, 0x51, 0x09, 0x06}, /* '?' */
    {0x32, 0x49, 0x79, 0x41, 0x3E}, /* '@' */
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, /* 'A' */
    {0x7F, 0x49, 0x49, 0x49, 0x36}, /* 'B' */
    {0x3E, 0x41, 0x41, 0x41, 0x22}, /* 'C' */
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, /* 'D' */
    {0x7F, 0x49, 0x49, 0x49, 0x41}, /* 'E' */
    {0x7F, 0x09, 0x09, 0x09, 0x01}, /* 'F' */
    {0x3E, 0x41, 0x49, 0x49, 0x7A}, /* 'G' */
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, /* 'H' */
    {0x00, 0x41, 0x7F, 0x41, 0x00}, /* 'I' */
    {0x20, 0x40, 0x41, 0x3F, 0x01}, /* 'J' */
    {0x7F, 0x08, 0x14, 0x22, 0x41}, /* 'K' */
    {0x7F, 0x40, 0x40, 0x40, 0x40}, /* 'L' */
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, /* 'M' */
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, /* 'N' */
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, /* 'O' */
    {0x7F, 0x09, 0x09, 0x09, 0x06}, /* 'P' */
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, /* 'Q' */
    {0x7F, 0x09, 0x19, 0x29, 0x46}, /* 'R' */
    {0x46, 0x49, 0x49, 0x49, 0x31}, /* 'S' */
    {0x01, 0x01, 0x7F, 0x01, 0x01}, /* 'T' */
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, /* 'U' */
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, /* 'V' */
    {0x3F, 0x40, 0x38, 0x40, 0x3F}, /* 'W' */
    {0x63, 0x14, 0x08, 0x14, 0x63}, /* 'X' */
    {0x07, 0x08, 0x70, 0x08, 0x07}, /* 'Y' */
    {0x61, 0x51, 0x49, 0x45, 0x43}  /* 'Z' */
};

void OLED_DirtyReset(OLED_DirtyRect_t *rect) {
    if (rect == 0) {
        return;
    }
    rect->min_x    = OLED_WIDTH - 1U;
    rect->max_x    = 0U;
    rect->min_page = OLED_PAGES - 1U;
    rect->max_page = 0U;
    rect->dirty    = 0U;
}

void OLED_DirtyMarkPixel(OLED_DirtyRect_t *rect, uint8_t x, uint8_t y) {
    if ((rect == 0) || (x >= OLED_WIDTH) || (y >= OLED_HEIGHT)) {
        return;
    }
    uint8_t page = (uint8_t)(y >> 3U);
    if (!rect->dirty) {
        rect->min_x    = x;
        rect->max_x    = x;
        rect->min_page = page;
        rect->max_page = page;
        rect->dirty    = 1U;
    } else {
        if (x < rect->min_x)       { rect->min_x = x; }
        if (x > rect->max_x)       { rect->max_x = x; }
        if (page < rect->min_page) { rect->min_page = page; }
        if (page > rect->max_page) { rect->max_page = page; }
    }
}

static I2C_Status_t oled_send_cmd(uint8_t cmd) {
    uint8_t buf[2] = {0x00U, cmd};
    return I2C1_Write(OLED_I2C_ADDR, buf, 2U);
}

I2C_Status_t OLED_Init(void) {
    static const uint8_t init_seq[] = {
        0xAEU,       /* Display OFF */
        0x20U, 0x00U,/* Horizontal addressing mode */
        0xB0U,       /* Page start 0 */
        0xC8U,       /* COM scan direction remapped */
        0x00U, 0x10U,/* Low & high column start */
        0x40U,       /* Start line 0 */
        0x81U, 0x7FU,/* Contrast */
        0xA1U,       /* Segment remap */
        0xA6U,       /* Normal display */
        0xA8U, 0x3FU,/* Multiplex ratio 64 */
        0xA4U,       /* Resume to RAM content */
        0xD3U, 0x00U,/* Display offset 0 */
        0xD5U, 0x80U,/* Display clock divide */
        0xD9U, 0xF1U,/* Pre-charge period */
        0xDAU, 0x12U,/* COM pins hardware config */
        0xDBU, 0x40U,/* VCOMH deselect level */
        0x8DU, 0x14U,/* Charge pump ON */
        0xAFU        /* Display ON */
    };

    for (uint32_t i = 0U; i < sizeof(init_seq); i++) {
        I2C_Status_t st = oled_send_cmd(init_seq[i]);
        if (st != I2C_OK) {
            return st;
        }
    }

    OLED_Clear();
    return OLED_FlushDirty();
}

void OLED_Clear(void) {
    for (uint8_t p = 0U; p < OLED_PAGES; p++) {
        for (uint8_t x = 0U; x < OLED_WIDTH; x++) {
            if (s_fb[p][x] != 0U) {
                s_fb[p][x] = 0U;
                OLED_DirtyMarkPixel(&s_dirty, x, (uint8_t)(p * 8U));
            }
        }
    }
}

void OLED_DrawPixel(uint8_t x, uint8_t y, uint8_t on) {
    if ((x >= OLED_WIDTH) || (y >= OLED_HEIGHT)) {
        return;
    }
    uint8_t page = (uint8_t)(y >> 3U);
    uint8_t mask = (uint8_t)(1U << (y & 7U));
    uint8_t prev = s_fb[page][x];

    if (on) {
        s_fb[page][x] |= mask;
    } else {
        s_fb[page][x] &= (uint8_t)(~mask);
    }

    if (s_fb[page][x] != prev) {
        OLED_DirtyMarkPixel(&s_dirty, x, y);
    }
}

void OLED_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t on) {
    for (uint8_t dx = 0U; dx < w; dx++) {
        OLED_DrawPixel((uint8_t)(x + dx), y, on);
        OLED_DrawPixel((uint8_t)(x + dx), (uint8_t)(y + h - 1U), on);
    }
    for (uint8_t dy = 0U; dy < h; dy++) {
        OLED_DrawPixel(x, (uint8_t)(y + dy), on);
        OLED_DrawPixel((uint8_t)(x + w - 1U), (uint8_t)(y + dy), on);
    }
}

void OLED_DrawChar(uint8_t x, uint8_t y, char c) {
    if ((c >= 'a') && (c <= 'z')) {
        c = (char)(c - 'a' + 'A');
    }
    if ((c < ' ') || (c > 'Z')) {
        c = '?';
    }
    const uint8_t *glyph = s_font5x7[(uint8_t)(c - ' ')];
    for (uint8_t col = 0U; col < 5U; col++) {
        uint8_t bits = glyph[col];
        for (uint8_t row = 0U; row < 7U; row++) {
            OLED_DrawPixel((uint8_t)(x + col), (uint8_t)(y + row), (uint8_t)((bits >> row) & 1U));
        }
    }
    /* 1px spacing column */
    for (uint8_t row = 0U; row < 7U; row++) {
        OLED_DrawPixel((uint8_t)(x + 5U), (uint8_t)(y + row), 0U);
    }
}

void OLED_DrawString(uint8_t x, uint8_t y, const char *str) {
    if (str == 0) {
        return;
    }
    while ((*str != '\0') && (x <= (OLED_WIDTH - 6U))) {
        OLED_DrawChar(x, y, *str++);
        x = (uint8_t)(x + 6U);
    }
}

I2C_Status_t OLED_FlushDirty(void) {
    if (!s_dirty.dirty) {
        return I2C_OK;
    }

    uint8_t width = (uint8_t)(s_dirty.max_x - s_dirty.min_x + 1U);
    uint8_t tx_buf[OLED_WIDTH + 1U];
    tx_buf[0] = 0x40U; /* Co=0, D/C#=1 (Data stream) */

    for (uint8_t page = s_dirty.min_page; page <= s_dirty.max_page; page++) {
        /* Set page address and column window for dirty region only */
        I2C_Status_t st = oled_send_cmd((uint8_t)(0xB0U | page));
        if (st != I2C_OK) { return st; }

        st = oled_send_cmd((uint8_t)(0x00U | (s_dirty.min_x & 0x0FU)));
        if (st != I2C_OK) { return st; }

        st = oled_send_cmd((uint8_t)(0x10U | ((s_dirty.min_x >> 4U) & 0x0FU)));
        if (st != I2C_OK) { return st; }

        for (uint8_t i = 0U; i < width; i++) {
            tx_buf[1U + i] = s_fb[page][s_dirty.min_x + i];
        }

        st = I2C1_Write(OLED_I2C_ADDR, tx_buf, (uint16_t)(width + 1U));
        if (st != I2C_OK) { return st; }
    }

    OLED_DirtyReset(&s_dirty);
    return I2C_OK;
}
