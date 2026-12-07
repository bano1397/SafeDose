#ifndef SD_VALIDATE_H
#define SD_VALIDATE_H
#include "sd_types.h"

/* Memory of the previous accepted sample, used for sequence/plausibility checks. */
typedef struct {
    int      have_prev;
    uint32_t last_seq;
    uint64_t last_t_ms;   /* capture time of the previous new sample (must not go backwards) */
    int      have_flow;
    int32_t  last_flow_milli;
} sd_vctx_t;

void sd_vctx_reset(sd_vctx_t *v);

/*
 * Validate one sample (SR-1..SR-5, SR-16). Pure function of its inputs plus *v.
 *   got_len : number of bytes actually received (malformed size -> CORRUPT)
 *   now_ms  : current CLOCK_MONOTONIC time in ms (same clock as the sensor)
 * Checks run in a fixed order: integrity, sequence, freshness, status flags,
 * range, channel agreement, rate of change. The first failure is returned.
 */
sd_vresult_t sd_validate(const sd_config_t *cfg, sd_vctx_t *v,
                         const sd_sample_t *s, size_t got_len, uint64_t now_ms);

/* Map a validation failure to the reason code / rule number used in the log. */
sd_reason_t sd_vresult_reason(sd_vresult_t r);
uint16_t    sd_vresult_rule(sd_vresult_t r);

#endif
