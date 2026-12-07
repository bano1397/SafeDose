/* SafeDose - CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF). */
#include "sd_crc16.h"

uint16_t sd_crc16(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint16_t crc = 0xFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)p[i] << 8);
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
    }
    return crc;
}

uint16_t sd_sample_crc(const sd_sample_t *s)
{
    return sd_crc16(s, offsetof(sd_sample_t, crc));
}

void sd_sample_seal(sd_sample_t *s)
{
    s->version = SD_SAMPLE_VERSION;
    s->size = (uint16_t)sizeof(*s);
    s->reserved = 0;
    s->crc = sd_sample_crc(s);
}
