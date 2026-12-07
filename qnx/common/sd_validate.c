/* SafeDose - sensor sample validation (SR-1..SR-5, SR-16). Pure C, no I/O. */
#include "sd_validate.h"
#include "sd_crc16.h"

void sd_vctx_reset(sd_vctx_t *v)
{
    v->have_prev = 0;
    v->last_seq = 0;
    v->last_t_ms = 0;
    v->have_flow = 0;
    v->last_flow_milli = 0;
}

static int64_t iabs64(int64_t x) { return x < 0 ? -x : x; }

sd_vresult_t sd_validate(const sd_config_t *cfg, sd_vctx_t *v,
                         const sd_sample_t *s, size_t got_len, uint64_t now_ms)
{
    if (s == NULL || got_len != sizeof(sd_sample_t))
        return SD_V_CORRUPT;                                  /* SR-4 size */
    if (s->version != SD_SAMPLE_VERSION || s->size != sizeof(sd_sample_t) ||
        s->reserved != 0 || s->crc != sd_sample_crc(s) || s->seq == 0)
        return SD_V_CORRUPT;                                  /* SR-4 integrity */

    /* A measurement time in the future (beyond small tolerance) is impossible. */
    if (s->t_ms > now_ms + 50u)
        return SD_V_CORRUPT;

    uint64_t age = now_ms - (s->t_ms > now_ms ? now_ms : s->t_ms);

    if (v->have_prev) {
        if (s->seq < v->last_seq)
            return SD_V_CORRUPT;                              /* SR-4 sequence went backwards */
        if (s->seq == v->last_seq)
            return (age > cfg->stale_ms) ? SD_V_STALE : SD_V_REPEAT; /* SR-1 */
        if (s->t_ms < v->last_t_ms)
            return SD_V_CORRUPT;                              /* SR-4 new sample older than the previous one */
    }
    uint32_t gap = v->have_prev ? (s->seq - v->last_seq) : 1u;
    v->have_prev = 1;
    v->last_seq = s->seq;
    v->last_t_ms = s->t_ms;

    if (age > cfg->stale_ms)
        return SD_V_STALE;                                    /* SR-1 */
    if (s->flags & SD_FLAG_MASK_FAULTS)
        return SD_V_FLAG;                                     /* SR-5 */
    if (s->flow_milli < cfg->flow_min_milli || s->flow_milli > cfg->flow_max_milli ||
        s->flow2_milli < cfg->flow_min_milli || s->flow2_milli > cfg->flow_max_milli)
        return SD_V_RANGE;                                    /* SR-2 */

    int64_t diff = iabs64((int64_t)s->flow_milli - (int64_t)s->flow2_milli);
    int64_t allowed = (int64_t)s->flow_milli * (int64_t)cfg->disagree_pct / 100;
    if (allowed < cfg->disagree_abs_milli)
        allowed = cfg->disagree_abs_milli;
    if (diff > allowed)
        return SD_V_DISAGREE;                                 /* SR-16 */

    if (v->have_flow) {
        if (gap > 10u) gap = 10u;                             /* bound tolerance after missed samples */
        int64_t delta = iabs64((int64_t)s->flow_milli - (int64_t)v->last_flow_milli);
        if (delta > (int64_t)cfg->max_delta_milli * (int64_t)gap) {
            v->last_flow_milli = s->flow_milli;               /* track it so a return jump is also caught */
            return SD_V_SPIKE;                                /* SR-3 */
        }
    }
    v->have_flow = 1;
    v->last_flow_milli = s->flow_milli;
    return SD_V_OK;
}

sd_reason_t sd_vresult_reason(sd_vresult_t r)
{
    switch (r) {
    case SD_V_OK:       return SD_R_OK;
    case SD_V_REPEAT:   return SD_R_NONE;
    case SD_V_STALE:    return SD_R_STALE_DATA;
    case SD_V_RANGE:    return SD_R_OUT_OF_RANGE;
    case SD_V_SPIKE:    return SD_R_IMPLAUSIBLE_CHANGE;
    case SD_V_CORRUPT:  return SD_R_CORRUPT_DATA;
    case SD_V_FLAG:     return SD_R_SENSOR_FLAG;
    case SD_V_DISAGREE: return SD_R_SENSOR_DISAGREE;
    case SD_V_IO:       return SD_R_SENSOR_IO;
    default:            return SD_R_BAD_REQUEST;
    }
}

uint16_t sd_vresult_rule(sd_vresult_t r)
{
    switch (r) {
    case SD_V_STALE:    return 1;
    case SD_V_RANGE:    return 2;
    case SD_V_SPIKE:    return 3;
    case SD_V_CORRUPT:  return 4;
    case SD_V_FLAG:     return 5;
    case SD_V_IO:       return 8;
    case SD_V_DISAGREE: return 16;
    default:            return 0;
    }
}
