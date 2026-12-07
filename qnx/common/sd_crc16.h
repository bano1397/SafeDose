#ifndef SD_CRC16_H
#define SD_CRC16_H
#include "sd_types.h"

uint16_t sd_crc16(const void *data, size_t len);
/* CRC over the sample bytes before the crc field. */
uint16_t sd_sample_crc(const sd_sample_t *s);
/* Fill version/size/reserved and compute the CRC. */
void sd_sample_seal(sd_sample_t *s);

#endif
