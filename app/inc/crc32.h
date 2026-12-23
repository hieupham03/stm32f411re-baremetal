#ifndef APP_CRC32_H
#define APP_CRC32_H

#include <stdint.h>
#include <stddef.h>

/**
 * @brief Compute IEEE 802.3 CRC-32 (compatible with Python zlib.crc32 / binascii.crc32).
 */
uint32_t CRC32_Update(uint32_t crc_state, const uint8_t *data, size_t len);
uint32_t CRC32_Calculate(const uint8_t *data, size_t len);

#endif /* APP_CRC32_H */
