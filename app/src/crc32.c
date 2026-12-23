#include "crc32.h"

uint32_t CRC32_Update(uint32_t crc_state, const uint8_t *data, size_t len) {
    uint32_t crc = crc_state ^ 0xFFFFFFFFUL;
    for (size_t i = 0U; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (uint8_t bit = 0U; bit < 8U; bit++) {
            if (crc & 1UL) {
                crc = (crc >> 1U) ^ 0xEDB88320UL;
            } else {
                crc >>= 1U;
            }
        }
    }
    return crc ^ 0xFFFFFFFFUL;
}

uint32_t CRC32_Calculate(const uint8_t *data, size_t len) {
    if ((data == 0) || (len == 0U)) {
        return 0U;
    }
    return CRC32_Update(0U, data, len);
}
