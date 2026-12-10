#ifndef SD_STATE_H
#define SD_STATE_H
/*
 * SafeDose safety controller core: the state machine and dosing rules.
 * Pure C, no I/O, no OS calls: every input (sample result, time, command)
 * is passed in, and every decision is reported through the emit callback.
 * This makes it exhaustively unit-testable on the host and on QNX.
 */
#include "sd_types.h"

typedef void (*sd_emit_fn)(void *user, const sd_event_t *ev);

typedef struct {
    sd_config_t cfg;
    sd_state_t  state;

    /* sensor trust */
    int      sensor_down;        /* supervisor says the driver process is gone */
    int      latched;            /* SR-10 restart limit reached */
    int      have_valid;
    uint64_t last_valid_ms;      /* time (controller clock) of the last valid sample */
    int32_t  last_flow_milli;
    uint32_t last_seq;
    int      stale_active;
    uint64_t stale_since_ms;
    uint64_t spike_ms[8];
    uint32_t spike_n;
    uint32_t corrupt_run;
    uint32_t valid_run;          /* SR-11 consecutive valid samples during recovery */
    uint32_t clean_run;          /* consecutive clean samples in WARNING */
    sd_vresult_t last_reject;    /* used to avoid flooding the log with identical rejections */
    uint32_t reject_repeat;

    /* simulated infusion */
    int      infusing;
    int32_t  rate_milli;         /* mL/h x1000 */
    int32_t  vtbi_milli;         /* mL x1000 */
    int64_t  delivered_nl;       /* nanolitres delivered in the current infusion */
    uint64_t last_dose_ms;
    int64_t  dose_rem;           /* remainder of rate*dt/3600 carried to the next cycle (no rounding loss) */

    /* statistics (counts of SafeDose's own decisions) */
    uint32_t samples_total;
    uint32_t samples_rejected[SD_V__COUNT];
    uint32_t doses_accepted;
    uint32_t doses_rejected;

    /* last decision, for status displays */
    sd_reason_t last_reason;
    uint16_t    last_rule;

    sd_emit_fn emit;
    void      *user;
} sd_ctl_t;

void sd_ctl_init(sd_ctl_t *c, const sd_config_t *cfg, sd_emit_fn emit, void *user);
/* SR-12: start-up always ends in SAFE_HOLD; READY is never restored. */
void sd_ctl_start(sd_ctl_t *c, uint64_t now_ms);
/* One control cycle with a validated sample (s may be NULL for SD_V_IO). */
void sd_ctl_on_sample(sd_ctl_t *c, sd_vresult_t r, const sd_sample_t *s, uint64_t now_ms);
void sd_ctl_on_sensor_down(sd_ctl_t *c, uint64_t now_ms);
void sd_ctl_on_sensor_up(sd_ctl_t *c, uint64_t now_ms);
void sd_ctl_on_sensor_unavailable(sd_ctl_t *c, uint64_t now_ms);
void sd_ctl_on_latch_cleared(sd_ctl_t *c, uint64_t now_ms);

/* Commands. Return SD_R_OK when accepted, otherwise the rejection reason. */
sd_reason_t sd_ctl_dose_start(sd_ctl_t *c, int32_t rate_milli, int32_t vtbi_milli, uint64_t now_ms);
sd_reason_t sd_ctl_dose_stop(sd_ctl_t *c, uint64_t now_ms);
sd_reason_t sd_ctl_ack(sd_ctl_t *c, uint64_t now_ms);
void        sd_ctl_shutdown(sd_ctl_t *c, uint64_t now_ms);

/* Simulated pump output: non-zero only while infusing in READY. */
int32_t sd_ctl_pump_rate(const sd_ctl_t *c);

#endif
