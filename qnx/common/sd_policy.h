#ifndef SD_POLICY_H
#define SD_POLICY_H
/* SafeDose - bounded restart policy for the supervisor (SR-10). Pure C. */
#include <stdint.h>

#define SD_RP_MAX_TRACK 16

typedef struct {
    uint32_t max_restarts;   /* restarts allowed inside the window */
    uint32_t window_ms;
    uint32_t backoff_base_ms;
    uint32_t backoff_max_ms;
    uint64_t fail_ms[SD_RP_MAX_TRACK];
    uint32_t n;              /* failures recorded (ring) */
    uint32_t restarts;       /* total restarts granted since last reset */
    int      latched;
} sd_rpolicy_t;

void sd_rp_init(sd_rpolicy_t *p, uint32_t max_restarts, uint32_t window_ms,
                uint32_t backoff_base_ms, uint32_t backoff_max_ms);
/* Number of failures recorded within the window ending at now. */
uint32_t sd_rp_failures_in_window(const sd_rpolicy_t *p, uint64_t now_ms);
/*
 * Record a failure at now. Returns 1 and sets *delay_ms when a restart is
 * allowed; returns 0 when the limit is exceeded (policy latches, no restart).
 * Once latched every call returns 0 until sd_rp_reset().
 */
int sd_rp_on_failure(sd_rpolicy_t *p, uint64_t now_ms, uint32_t *delay_ms);
/* Operator reset: clears the latch and the failure history. */
void sd_rp_reset(sd_rpolicy_t *p);

#endif
