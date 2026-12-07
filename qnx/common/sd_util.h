#ifndef SD_UTIL_H
#define SD_UTIL_H
#include <stdint.h>
#include "sd_ipc.h"

/* CLOCK_MONOTONIC in milliseconds (same clock in every SafeDose process). */
uint64_t sd_now_ms(void);

#endif
