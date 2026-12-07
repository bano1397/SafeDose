/* SafeDose - small QNX-side utilities shared by the four programs. */
#include "sd_util.h"
#include <string.h>
#include <time.h>

uint64_t sd_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static const char *const fault_names[SD_FAULT__COUNT] = {
    "none", "stale", "range", "spike", "corrupt", "flag", "disagree", "hang"
};

const char *sd_fault_name(sd_fault_t f)
{
    return ((unsigned)f < SD_FAULT__COUNT) ? fault_names[f] : "unknown";
}

int sd_fault_parse(const char *name, sd_fault_t *out)
{
    for (int i = 0; i < SD_FAULT__COUNT; i++) {
        if (strcmp(name, fault_names[i]) == 0) {
            *out = (sd_fault_t)i;
            return 0;
        }
    }
    if (strcmp(name, "clear") == 0) {
        *out = SD_FAULT_NONE;
        return 0;
    }
    return -1;
}
