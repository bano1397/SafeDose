/* SafeDose - bounded restart policy with exponential backoff and latch (SR-10). */
#include "sd_policy.h"
#include <string.h>

void sd_rp_init(sd_rpolicy_t *p, uint32_t max_restarts, uint32_t window_ms,
                uint32_t backoff_base_ms, uint32_t backoff_max_ms)
{
    memset(p, 0, sizeof *p);
    p->max_restarts = max_restarts > SD_RP_MAX_TRACK - 1 ? SD_RP_MAX_TRACK - 1 : max_restarts;
    p->window_ms = window_ms;
    p->backoff_base_ms = backoff_base_ms;
    p->backoff_max_ms = backoff_max_ms;
}

uint32_t sd_rp_failures_in_window(const sd_rpolicy_t *p, uint64_t now)
{
    uint32_t have = p->n < SD_RP_MAX_TRACK ? p->n : SD_RP_MAX_TRACK, k = 0;
    for (uint32_t i = 0; i < have; i++)
        if (now >= p->fail_ms[i] && now - p->fail_ms[i] <= p->window_ms)
            k++;
    return k;
}

int sd_rp_on_failure(sd_rpolicy_t *p, uint64_t now, uint32_t *delay_ms)
{
    if (p->latched)
        return 0;
    p->fail_ms[p->n % SD_RP_MAX_TRACK] = now;
    p->n++;
    uint32_t k = sd_rp_failures_in_window(p, now);
    if (k > p->max_restarts) {
        p->latched = 1;
        return 0;
    }
    uint64_t d = p->backoff_base_ms;
    for (uint32_t i = 1; i < k && d < p->backoff_max_ms; i++)
        d *= 2u;
    if (d > p->backoff_max_ms)
        d = p->backoff_max_ms;
    if (delay_ms)
        *delay_ms = (uint32_t)d;
    p->restarts++;
    return 1;
}

void sd_rp_reset(sd_rpolicy_t *p)
{
    p->n = 0;
    p->latched = 0;
    memset(p->fail_ms, 0, sizeof p->fail_ms);
}
