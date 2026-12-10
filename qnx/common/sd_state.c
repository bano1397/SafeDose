/* SafeDose - safety state machine (SR-0..SR-16). See docs/STATE_MACHINE.md. */
#include "sd_state.h"
#include "sd_validate.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

/* ---------------------------------------------------------------- events */

static void emit(sd_ctl_t *c, sd_event_type_t type, sd_state_t from, sd_state_t to,
                 sd_reason_t reason, uint16_t rule, int32_t value, uint64_t now,
                 const char *fmt, ...)
{
    c->last_reason = reason;
    c->last_rule = rule;
    if (!c->emit)
        return;
    sd_event_t e;
    memset(&e, 0, sizeof e);
    e.type = (uint16_t)type;
    e.state_from = (uint8_t)from;
    e.state_to = (uint8_t)to;
    e.reason = (uint16_t)reason;
    e.rule = rule;
    e.t_ms = now;
    e.sample_seq = c->last_seq;
    e.flow_milli = c->last_flow_milli;
    e.value_milli = value;
    if (fmt) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(e.detail, sizeof e.detail, fmt, ap);
        va_end(ap);
    }
    c->emit(c->user, &e);
}

static void stop_infusion(sd_ctl_t *c, sd_reason_t why, uint16_t rule, uint64_t now)
{
    if (!c->infusing)
        return;
    c->infusing = 0;
    emit(c, SD_EV_DOSE_STOPPED, c->state, c->state, why, rule, c->rate_milli, now,
         "infusion stopped after %lld uL", (long long)(c->delivered_nl / 1000));
}

static void set_state(sd_ctl_t *c, sd_state_t to, sd_reason_t why, uint16_t rule, uint64_t now,
                      const char *detail)
{
    if (c->state == to)
        return;
    sd_state_t from = c->state;
    /* Any state other than READY stops the pump (fail closed, SR-7/SR-9). */
    if (to != SD_ST_READY)
        stop_infusion(c, why, rule, now);
    c->state = to;
    if (to == SD_ST_SAFE_HOLD || to == SD_ST_RECOVERY_PENDING)
        c->valid_run = 0;
    if (to == SD_ST_WARNING)
        c->clean_run = 0;
    emit(c, SD_EV_STATE_CHANGE, from, to, why, rule, 0, now, "%s", detail ? detail : sd_reason_text(why));
}

static void to_safe_hold(sd_ctl_t *c, sd_reason_t why, uint16_t rule, uint64_t now)
{
    set_state(c, SD_ST_SAFE_HOLD, why, rule, now, NULL);
}

/* ---------------------------------------------------------------- lifecycle */

void sd_ctl_init(sd_ctl_t *c, const sd_config_t *cfg, sd_emit_fn fn, void *user)
{
    memset(c, 0, sizeof *c);
    c->cfg = *cfg;
    c->state = SD_ST_INITIALIZING;
    c->last_reject = SD_V_OK;
    c->emit = fn;
    c->user = user;
}

void sd_ctl_start(sd_ctl_t *c, uint64_t now)
{
    if (c->state != SD_ST_INITIALIZING)
        return;
    /* SR-12: whatever happened before, a (re)started controller trusts nothing. */
    set_state(c, SD_ST_SAFE_HOLD, SD_R_STARTUP, 12, now, NULL);
}

void sd_ctl_shutdown(sd_ctl_t *c, uint64_t now)
{
    if (c->state == SD_ST_SHUTDOWN)
        return;
    set_state(c, SD_ST_SHUTDOWN, SD_R_SHUTDOWN, 0, now, NULL);
}

int32_t sd_ctl_pump_rate(const sd_ctl_t *c)
{
    return (c->infusing && c->state == SD_ST_READY) ? c->rate_milli : 0;
}

/* ---------------------------------------------------------------- samples */

static int fresh(const sd_ctl_t *c, uint64_t now)
{
    return c->have_valid && now >= c->last_valid_ms && (now - c->last_valid_ms) <= c->cfg.stale_ms;
}

static void log_rejected_sample(sd_ctl_t *c, sd_vresult_t r, uint64_t now)
{
    /* Log the first rejection of a kind and then every 20th repeat, so a
     * persistent fault cannot flood the 512-entry audit ring. */
    if (r == c->last_reject) {
        c->reject_repeat++;
        if (c->reject_repeat % 20u != 0u)
            return;
    } else {
        c->last_reject = r;
        c->reject_repeat = 0;
    }
    emit(c, SD_EV_SAMPLE_REJECTED, c->state, c->state, sd_vresult_reason(r), sd_vresult_rule(r),
         (int32_t)c->reject_repeat, now, "sample rejected: %s", sd_vresult_name(r));
}

static void deliver(sd_ctl_t *c, uint64_t now)
{
    if (!c->infusing || c->state != SD_ST_READY)
        return;
    uint64_t dt = now > c->last_dose_ms ? now - c->last_dose_ms : 0;
    if (dt > 1000u)
        dt = 1000u;               /* never credit more than 1 s per cycle */
    c->last_dose_ms = now;
    /* rate_milli is uL/h. nL = uL/h * 1000 nL/uL * dt_ms / 3 600 000 ms/h = rate_milli * dt / 3600 */
    int64_t num = (int64_t)c->rate_milli * (int64_t)dt + c->dose_rem;   /* keep the remainder: no under-count */
    c->delivered_nl += num / 3600;
    c->dose_rem = num % 3600;
    if (c->delivered_nl / 1000 >= c->vtbi_milli) {
        c->infusing = 0;
        emit(c, SD_EV_DOSE_COMPLETE, c->state, c->state, SD_R_DOSE_COMPLETE, 0, c->vtbi_milli, now,
             "delivered %lld uL", (long long)(c->delivered_nl / 1000));
    }
}

static void count_spike(sd_ctl_t *c, uint64_t now)
{
    c->spike_ms[c->spike_n % 8u] = now;
    c->spike_n++;
}

static uint32_t spikes_in_window(const sd_ctl_t *c, uint64_t now)
{
    uint32_t n = 0, have = c->spike_n < 8u ? c->spike_n : 8u;
    for (uint32_t i = 0; i < have; i++)
        if (now - c->spike_ms[i] <= c->cfg.spike_window_ms)
            n++;
    return n;
}

/* READY / WARNING handling of a non-OK sample. Returns after any transition. */
static void degrade(sd_ctl_t *c, sd_vresult_t r, uint64_t now)
{
    sd_reason_t why = sd_vresult_reason(r);
    uint16_t rule = sd_vresult_rule(r);
    switch (r) {
    case SD_V_STALE:
        if (!c->stale_active) {
            c->stale_active = 1;
            c->stale_since_ms = now;
        }
        if (now - c->stale_since_ms >= c->cfg.stale_hold_ms)
            to_safe_hold(c, why, rule, now);
        else
            set_state(c, SD_ST_WARNING, why, rule, now, NULL);
        break;
    case SD_V_SPIKE:
        count_spike(c, now);
        if (spikes_in_window(c, now) >= c->cfg.spike_limit)
            to_safe_hold(c, why, rule, now);
        else
            set_state(c, SD_ST_WARNING, why, rule, now, NULL);
        break;
    case SD_V_CORRUPT:
        if (c->corrupt_run >= c->cfg.corrupt_limit)
            to_safe_hold(c, why, rule, now);
        else
            set_state(c, SD_ST_WARNING, why, rule, now, NULL);
        break;
    default: /* RANGE, FLAG, DISAGREE, IO: critical */
        to_safe_hold(c, why, rule, now);
        break;
    }
    if (c->state == SD_ST_WARNING)
        c->clean_run = 0;
}

void sd_ctl_on_sample(sd_ctl_t *c, sd_vresult_t r, const sd_sample_t *s, uint64_t now)
{
    if (c->state == SD_ST_INITIALIZING || c->state == SD_ST_SHUTDOWN)
        return;
    if (r == SD_V_REPEAT)
        return;                                  /* no new information */

    c->samples_total++;
    if (r == SD_V_OK) {
        c->have_valid = 1;
        c->last_valid_ms = now;
        c->corrupt_run = 0;
        c->stale_active = 0;
        c->last_reject = SD_V_OK;
        if (s) {
            c->last_flow_milli = s->flow_milli;
            c->last_seq = s->seq;
        }
    } else {
        if ((unsigned)r < SD_V__COUNT)
            c->samples_rejected[r]++;
        if (r == SD_V_CORRUPT)
            c->corrupt_run++;
        else
            c->corrupt_run = 0;
        if (r != SD_V_STALE)
            c->stale_active = 0;
        if (s && r != SD_V_CORRUPT)
            c->last_seq = s->seq;
        log_rejected_sample(c, r, now);
    }

    switch (c->state) {
    case SD_ST_READY:
        if (r == SD_V_OK)
            deliver(c, now);
        else
            degrade(c, r, now);
        break;

    case SD_ST_WARNING:
        if (r == SD_V_OK) {
            if (++c->clean_run >= c->cfg.warning_clear_samples)
                set_state(c, SD_ST_READY, SD_R_WARNING_CLEARED, 0, now, NULL);
        } else {
            degrade(c, r, now);
        }
        break;

    case SD_ST_SAFE_HOLD:
        /* Leave SAFE_HOLD only toward recovery, never toward READY (SR-11). */
        if (r == SD_V_OK && !c->sensor_down && !c->latched)
            set_state(c, SD_ST_RECOVERY_PENDING, SD_R_OK, 11, now,
                      "valid sample received; recovery may begin");
        break;

    case SD_ST_RECOVERY_PENDING:
        if (r == SD_V_OK) {
            set_state(c, SD_ST_RECOVERY_VALIDATION, SD_R_VALIDATION_STARTED, 11, now, NULL);
            c->valid_run = 1;
        } else {
            to_safe_hold(c, sd_vresult_reason(r), sd_vresult_rule(r), now);
        }
        break;

    case SD_ST_RECOVERY_VALIDATION:
        if (r == SD_V_OK) {
            c->valid_run++;
            if (c->valid_run % 10u == 0u && c->valid_run < c->cfg.validation_samples)
                emit(c, SD_EV_VALIDATION_PROGRESS, c->state, c->state, SD_R_OK, 11,
                     (int32_t)c->valid_run, now, "%u of %u consecutive valid samples",
                     (unsigned)c->valid_run, (unsigned)c->cfg.validation_samples);
            if (c->valid_run >= c->cfg.validation_samples)
                set_state(c, SD_ST_AWAITING_ACK, SD_R_VALIDATION_PASSED, 11, now, NULL);
        } else {
            char d[SD_DETAIL_LEN];
            snprintf(d, sizeof d, "%s after %u valid samples; count reset",
                     sd_vresult_name(r), (unsigned)c->valid_run);
            set_state(c, SD_ST_SAFE_HOLD, SD_R_VALIDATION_FAILED, 11, now, d);
        }
        break;

    case SD_ST_AWAITING_ACK:
        if (r != SD_V_OK) {
            char d[SD_DETAIL_LEN];
            snprintf(d, sizeof d, "%s while awaiting acknowledgement", sd_vresult_name(r));
            set_state(c, SD_ST_SAFE_HOLD, SD_R_VALIDATION_FAILED, 11, now, d);
        }
        break;

    default:
        break;
    }
}

/* ---------------------------------------------------------------- supervisor input */

void sd_ctl_on_sensor_down(sd_ctl_t *c, uint64_t now)
{
    if (c->state == SD_ST_INITIALIZING || c->state == SD_ST_SHUTDOWN)
        return;
    c->sensor_down = 1;
    c->have_valid = 0;
    emit(c, SD_EV_SENSOR_DOWN, c->state, c->state, SD_R_SENSOR_DOWN, 8, 0, now, NULL);
    to_safe_hold(c, SD_R_SENSOR_DOWN, 8, now);
}

void sd_ctl_on_sensor_up(sd_ctl_t *c, uint64_t now)
{
    if (c->state == SD_ST_SHUTDOWN)
        return;
    c->sensor_down = 0;
    emit(c, SD_EV_SENSOR_UP, c->state, c->state, SD_R_SENSOR_UP, 11, 0, now, NULL);
    if (c->state == SD_ST_SAFE_HOLD && !c->latched)
        set_state(c, SD_ST_RECOVERY_PENDING, SD_R_SENSOR_UP, 11, now, NULL);
}

void sd_ctl_on_sensor_unavailable(sd_ctl_t *c, uint64_t now)
{
    if (c->state == SD_ST_SHUTDOWN)
        return;
    c->latched = 1;
    c->sensor_down = 1;
    c->have_valid = 0;
    emit(c, SD_EV_SENSOR_UNAVAILABLE, c->state, c->state, SD_R_SENSOR_UNAVAILABLE, 10, 0, now, NULL);
    to_safe_hold(c, SD_R_SENSOR_UNAVAILABLE, 10, now);
}

void sd_ctl_on_latch_cleared(sd_ctl_t *c, uint64_t now)
{
    if (!c->latched)
        return;
    c->latched = 0;
    emit(c, SD_EV_LATCH_CLEARED, c->state, c->state, SD_R_LATCH_CLEARED, 10, 0, now, NULL);
}

/* ---------------------------------------------------------------- commands */

sd_reason_t sd_ctl_dose_start(sd_ctl_t *c, int32_t rate, int32_t vtbi, uint64_t now)
{
    sd_reason_t why = SD_R_OK;
    /* SR-0: every condition must hold; checked in a fixed order. */
    if (c->state != SD_ST_READY)
        why = c->latched ? SD_R_LATCHED : SD_R_NOT_READY;
    else if (c->infusing)
        why = SD_R_ALREADY_INFUSING;   /* review fix: a repeat request must not reset the delivered volume */
    else if (rate < c->cfg.rate_min_milli || rate > c->cfg.rate_max_milli)
        why = SD_R_RATE_LIMIT;
    else if (vtbi < c->cfg.vtbi_min_milli || vtbi > c->cfg.vtbi_max_milli)
        why = SD_R_VTBI_LIMIT;
    else if (!fresh(c, now))
        why = SD_R_NO_FRESH_DATA;

    if (why != SD_R_OK) {
        c->doses_rejected++;
        emit(c, SD_EV_DOSE_REJECTED, c->state, c->state, why,
             why == SD_R_RATE_LIMIT || why == SD_R_VTBI_LIMIT ? 6 : 0, rate, now,
             "rate %d.%03d mL/h, vtbi %d.%03d mL rejected", rate / 1000, (rate < 0 ? -rate : rate) % 1000,
             vtbi / 1000, (vtbi < 0 ? -vtbi : vtbi) % 1000);
        return why;
    }
    c->infusing = 1;
    c->rate_milli = rate;
    c->vtbi_milli = vtbi;
    c->delivered_nl = 0;
    c->dose_rem = 0;
    c->last_dose_ms = now;
    c->doses_accepted++;
    emit(c, SD_EV_DOSE_ACCEPTED, c->state, c->state, SD_R_DOSE_STARTED, 0, rate, now,
         "rate %d.%03d mL/h, vtbi %d.%03d mL", rate / 1000, rate % 1000, vtbi / 1000, vtbi % 1000);
    return SD_R_OK;
}

sd_reason_t sd_ctl_dose_stop(sd_ctl_t *c, uint64_t now)
{
    if (!c->infusing)
        return SD_R_OK;
    stop_infusion(c, SD_R_DOSE_STOPPED, 0, now);
    return SD_R_OK;
}

sd_reason_t sd_ctl_ack(sd_ctl_t *c, uint64_t now)
{
    sd_reason_t why = SD_R_OK;
    if (c->state != SD_ST_AWAITING_ACK)
        why = SD_R_ACK_NOT_EXPECTED;
    else if (c->latched || c->sensor_down)
        why = SD_R_SENSOR_UNAVAILABLE;
    else if (!fresh(c, now))
        why = SD_R_NO_FRESH_DATA;
    if (why != SD_R_OK) {
        emit(c, SD_EV_ACK_REJECTED, c->state, c->state, why, 11, 0, now, NULL);
        return why;
    }
    emit(c, SD_EV_ACK, c->state, c->state, SD_R_ACK_ACCEPTED, 11, 0, now, NULL);
    set_state(c, SD_ST_READY, SD_R_ACK_ACCEPTED, 11, now, NULL);
    return SD_R_OK;
}
