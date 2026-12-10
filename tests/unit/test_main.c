/*
 * SafeDose unit tests. Dependency-free; builds with the host compiler and with
 * QNX qcc, and is executed on both. Output: one line per test
 *   RESULT <ID> PASS|FAIL <description> [: failure detail]
 * followed by "SUMMARY total=N pass=P fail=F". Exit code = number of failures.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../../qnx/common/sd_types.h"
#include "../../qnx/common/sd_crc16.h"
#include "../../qnx/common/sd_validate.h"
#include "../../qnx/common/sd_state.h"
#include "../../qnx/common/sd_policy.h"
#include "../../qnx/common/sd_events.h"
#include "../../qnx/common/sd_sha256.h"

static int g_total, g_fail, g_cur_fail;
static char g_msg[256];

#define CHECK(cond) do { if (!(cond) && !g_cur_fail) { g_cur_fail = 1; \
    snprintf(g_msg, sizeof g_msg, "line %d: %s", __LINE__, #cond); } } while (0)

static void begin(void) { g_cur_fail = 0; g_msg[0] = 0; }
static void end(const char *id, const char *desc)
{
    g_total++;
    if (g_cur_fail) g_fail++;
    printf("RESULT %s %s %s%s%s\n", id, g_cur_fail ? "FAIL" : "PASS", desc,
           g_cur_fail ? " : " : "", g_cur_fail ? g_msg : "");
}
#define TEST(id, desc) static void t_##id(void); static const char *d_##id = desc; static void t_##id(void)
#define RUN(id, sid) do { begin(); t_##id(); end(sid, d_##id); } while (0)

/* ------------------------------------------------------------ helpers */
static sd_config_t CFG;

static sd_sample_t mk(uint32_t seq, uint64_t t, int32_t f1, int32_t f2, uint32_t flags)
{
    sd_sample_t s;
    memset(&s, 0, sizeof s);
    s.seq = seq; s.t_ms = t; s.flow_milli = f1; s.flow2_milli = f2; s.flags = flags;
    sd_sample_seal(&s);
    return s;
}

/* event capture */
#define CAP 4096
static sd_event_t cap[CAP];
static int ncap;
static void capture(void *u, const sd_event_t *e) { (void)u; if (ncap < CAP) cap[ncap++] = *e; }
static int count_ev(int type) { int n = 0; for (int i = 0; i < ncap; i++) if (cap[i].type == type) n++; return n; }

static sd_ctl_t C;
static uint64_t T;
static uint32_t SEQ;

static void fresh_ctl(void)
{
    ncap = 0; T = 1000; SEQ = 0;
    sd_ctl_init(&C, &CFG, capture, NULL);
    sd_ctl_start(&C, T);
}
static void ok(int n) { for (int i = 0; i < n; i++) { T += 100; sd_sample_t s = mk(++SEQ, T, 50000, 50000, 0); sd_ctl_on_sample(&C, SD_V_OK, &s, T); } }
static void bad(sd_vresult_t r) { T += 100; sd_sample_t s = mk(++SEQ, T, 50000, 50000, 0); sd_ctl_on_sample(&C, r, r == SD_V_IO ? NULL : &s, T); }
static void to_ready(void) { fresh_ctl(); ok(1 + 1 + 49); sd_ctl_ack(&C, T); }

/* ------------------------------------------------------------ CRC */
TEST(crc1, "CRC-16/CCITT-FALSE known vector '123456789' = 0x29B1") { CHECK(sd_crc16("123456789", 9) == 0x29B1); }
TEST(crc2, "sealed sample CRC verifies; one flipped bit breaks it") {
    sd_sample_t s = mk(1, 10, 1, 1, 0); CHECK(sd_sample_crc(&s) == s.crc);
    s.flow_milli ^= 1; CHECK(sd_sample_crc(&s) != s.crc);
}

/* ------------------------------------------------------------ validation */
static sd_vctx_t V;
static sd_vresult_t val(const sd_sample_t *s, size_t len, uint64_t now) { return sd_validate(&CFG, &V, s, len, now); }

TEST(v01, "valid first sample is OK") { sd_vctx_reset(&V); sd_sample_t s = mk(1, 1000, 100000, 100000, 0); CHECK(val(&s, sizeof s, 1000) == SD_V_OK); }
TEST(v02, "wrong received size is CORRUPT (SR-4)") { sd_vctx_reset(&V); sd_sample_t s = mk(1, 1000, 1, 1, 0); CHECK(val(&s, sizeof s - 1, 1000) == SD_V_CORRUPT); CHECK(val(NULL, sizeof s, 1000) == SD_V_CORRUPT); }
TEST(v03, "bad CRC is CORRUPT (SR-4)") { sd_vctx_reset(&V); sd_sample_t s = mk(1, 1000, 1, 1, 0); s.crc ^= 0x5555; CHECK(val(&s, sizeof s, 1000) == SD_V_CORRUPT); }
TEST(v04, "bad version / size / reserved is CORRUPT") {
    sd_vctx_reset(&V); sd_sample_t s = mk(1, 1000, 1, 1, 0); s.version = 2; s.crc = sd_sample_crc(&s); CHECK(val(&s, sizeof s, 1000) == SD_V_CORRUPT);
    s = mk(1, 1000, 1, 1, 0); s.size = 8; s.crc = sd_sample_crc(&s); CHECK(val(&s, sizeof s, 1000) == SD_V_CORRUPT);
    s = mk(1, 1000, 1, 1, 0); s.reserved = 1; CHECK(val(&s, sizeof s, 1000) == SD_V_CORRUPT);
}
TEST(v05, "sequence 0 is CORRUPT") { sd_vctx_reset(&V); sd_sample_t s = mk(0, 1000, 1, 1, 0); CHECK(val(&s, sizeof s, 1000) == SD_V_CORRUPT); }
TEST(v06, "timestamp in the future is CORRUPT") { sd_vctx_reset(&V); sd_sample_t s = mk(1, 2000, 1, 1, 0); CHECK(val(&s, sizeof s, 1000) == SD_V_CORRUPT); }
TEST(v07, "sequence going backwards is CORRUPT") {
    sd_vctx_reset(&V); sd_sample_t a = mk(5, 1000, 1000, 1000, 0), b = mk(4, 1100, 1000, 1000, 0);
    CHECK(val(&a, sizeof a, 1000) == SD_V_OK); CHECK(val(&b, sizeof b, 1100) == SD_V_CORRUPT);
}
TEST(v08, "same sample re-read while fresh is REPEAT (no new information)") {
    sd_vctx_reset(&V); sd_sample_t a = mk(5, 1000, 1000, 1000, 0);
    CHECK(val(&a, sizeof a, 1000) == SD_V_OK); CHECK(val(&a, sizeof a, 1100) == SD_V_REPEAT);
}
TEST(v09, "same sample re-read after the freshness limit is STALE (SR-1)") {
    sd_vctx_reset(&V); sd_sample_t a = mk(5, 1000, 1000, 1000, 0);
    CHECK(val(&a, sizeof a, 1000) == SD_V_OK); CHECK(val(&a, sizeof a, 1301) == SD_V_STALE);
}
TEST(v10, "new sequence with an old timestamp is STALE; 300 ms boundary OK, 301 ms stale") {
    sd_vctx_reset(&V); sd_sample_t a = mk(1, 1000, 1000, 1000, 0); CHECK(val(&a, sizeof a, 1300) == SD_V_OK);
    sd_vctx_reset(&V); a = mk(1, 1000, 1000, 1000, 0); CHECK(val(&a, sizeof a, 1301) == SD_V_STALE);
}
TEST(v11, "occlusion or air-in-line flag is FLAG (SR-5)") {
    sd_vctx_reset(&V); sd_sample_t a = mk(1, 1000, 1000, 1000, SD_FLAG_OCCLUSION); CHECK(val(&a, sizeof a, 1000) == SD_V_FLAG);
    sd_vctx_reset(&V); a = mk(1, 1000, 1000, 1000, SD_FLAG_AIR_IN_LINE); CHECK(val(&a, sizeof a, 1000) == SD_V_FLAG);
}
TEST(v12, "impossible values on either channel are RANGE (SR-2)") {
    sd_vctx_reset(&V); sd_sample_t a = mk(1, 1000, 1000000, 1000000, 0); CHECK(val(&a, sizeof a, 1000) == SD_V_RANGE);
    sd_vctx_reset(&V); a = mk(1, 1000, -1, -1, 0); CHECK(val(&a, sizeof a, 1000) == SD_V_RANGE);
    sd_vctx_reset(&V); a = mk(1, 1000, 1000, 1000000, 0); CHECK(val(&a, sizeof a, 1000) == SD_V_RANGE);
    sd_vctx_reset(&V); a = mk(1, 1000, 999900, 999900, 0); CHECK(val(&a, sizeof a, 1000) == SD_V_OK);
}
TEST(v13, "redundant channels disagreeing beyond max(5 mL/h, 10%) is DISAGREE (SR-16)") {
    sd_vctx_reset(&V); sd_sample_t a = mk(1, 1000, 100000, 111000, 0); CHECK(val(&a, sizeof a, 1000) == SD_V_DISAGREE);
    sd_vctx_reset(&V); a = mk(1, 1000, 100000, 110000, 0); CHECK(val(&a, sizeof a, 1000) == SD_V_OK);
    sd_vctx_reset(&V); a = mk(1, 1000, 10000, 15000, 0); CHECK(val(&a, sizeof a, 1000) == SD_V_OK);
    sd_vctx_reset(&V); a = mk(1, 1000, 10000, 15001, 0); CHECK(val(&a, sizeof a, 1000) == SD_V_DISAGREE);
}
TEST(v14, "change larger than 50 mL/h per sample is SPIKE (SR-3); exactly 50 is OK") {
    sd_vctx_reset(&V); sd_sample_t a = mk(1, 1000, 100000, 100000, 0), b = mk(2, 1100, 150000, 150000, 0), c = mk(3, 1200, 200001, 200001, 0);
    CHECK(val(&a, sizeof a, 1000) == SD_V_OK); CHECK(val(&b, sizeof b, 1100) == SD_V_OK); CHECK(val(&c, sizeof c, 1200) == SD_V_SPIKE);
}
TEST(v15, "rate-of-change tolerance scales with missed samples (bounded)") {
    sd_vctx_reset(&V); sd_sample_t a = mk(1, 1000, 100000, 100000, 0), b = mk(4, 1100, 240000, 240000, 0);
    CHECK(val(&a, sizeof a, 1000) == SD_V_OK); CHECK(val(&b, sizeof b, 1100) == SD_V_OK);
}
TEST(v16, "reason and rule mapping covers every failure result") {
    for (int r = SD_V_STALE; r < SD_V__COUNT; r++) { CHECK(sd_vresult_reason((sd_vresult_t)r) != SD_R_NONE); CHECK(sd_vresult_rule((sd_vresult_t)r) != 0); }
}
TEST(v17, "new sample with an older capture time than the previous one is CORRUPT (SR-4)") {
    sd_vctx_t v; sd_vctx_reset(&v);
    sd_sample_t a = mk(1, 1000, 50000, 50000, 0); CHECK(sd_validate(&CFG, &v, &a, sizeof a, 1010) == SD_V_OK);
    sd_sample_t b = mk(2, 900, 50000, 50000, 0);  CHECK(sd_validate(&CFG, &v, &b, sizeof b, 1020) == SD_V_CORRUPT);
    sd_sample_t c = mk(3, 1100, 50000, 50000, 0); CHECK(sd_validate(&CFG, &v, &c, sizeof c, 1110) == SD_V_OK);
}

/* ------------------------------------------------------------ state machine */
TEST(s01, "start-up: INITIALIZING then SAFE_HOLD with reason STARTUP (SR-12)") {
    ncap = 0; sd_ctl_init(&C, &CFG, capture, NULL); CHECK(C.state == SD_ST_INITIALIZING);
    sd_sample_t s = mk(1, 1, 1, 1, 0); sd_ctl_on_sample(&C, SD_V_OK, &s, 1); CHECK(C.state == SD_ST_INITIALIZING);
    sd_ctl_start(&C, 5); CHECK(C.state == SD_ST_SAFE_HOLD); CHECK(C.last_reason == SD_R_STARTUP);
}
TEST(s02, "full recovery path: SAFE_HOLD > PENDING > VALIDATION(50) > AWAITING_ACK > ACK > READY") {
    fresh_ctl(); ok(1); CHECK(C.state == SD_ST_RECOVERY_PENDING);
    ok(1); CHECK(C.state == SD_ST_RECOVERY_VALIDATION); CHECK(C.valid_run == 1);
    ok(48); CHECK(C.state == SD_ST_RECOVERY_VALIDATION); CHECK(C.valid_run == 49);
    ok(1); CHECK(C.state == SD_ST_AWAITING_ACK);
    CHECK(sd_ctl_dose_start(&C, 100000, 50000, T) == SD_R_NOT_READY);
    CHECK(sd_ctl_ack(&C, T) == SD_R_OK); CHECK(C.state == SD_ST_READY);
    CHECK(sd_ctl_dose_start(&C, 100000, 50000, T) == SD_R_OK); CHECK(sd_ctl_pump_rate(&C) == 100000);
}
TEST(s03, "invalid sample during validation returns to SAFE_HOLD and resets the count (SR-11)") {
    fresh_ctl(); ok(31); CHECK(C.valid_run == 30); bad(SD_V_SPIKE); CHECK(C.state == SD_ST_SAFE_HOLD); CHECK(C.valid_run == 0);
    CHECK(C.last_reason == SD_R_VALIDATION_FAILED);
    ok(1 + 49); CHECK(C.state == SD_ST_RECOVERY_VALIDATION); ok(1); CHECK(C.state == SD_ST_AWAITING_ACK);
}
TEST(s04, "invalid sample while AWAITING_ACK returns to SAFE_HOLD") {
    fresh_ctl(); ok(51); CHECK(C.state == SD_ST_AWAITING_ACK); bad(SD_V_STALE); CHECK(C.state == SD_ST_SAFE_HOLD);
}
TEST(s05, "acknowledgement is rejected outside AWAITING_ACK") {
    fresh_ctl(); CHECK(sd_ctl_ack(&C, T) == SD_R_ACK_NOT_EXPECTED); CHECK(C.state == SD_ST_SAFE_HOLD);
    ok(10); CHECK(sd_ctl_ack(&C, T) == SD_R_ACK_NOT_EXPECTED); CHECK(C.state == SD_ST_RECOVERY_VALIDATION);
    to_ready(); CHECK(sd_ctl_ack(&C, T) == SD_R_ACK_NOT_EXPECTED); CHECK(count_ev(SD_EV_ACK_REJECTED) == 1);
}
TEST(s06, "acknowledgement needs fresh data") {
    fresh_ctl(); ok(51); T += 1000; CHECK(sd_ctl_ack(&C, T) == SD_R_NO_FRESH_DATA); CHECK(C.state == SD_ST_AWAITING_ACK);
}
TEST(s07, "READY + impossible value: SAFE_HOLD, pump stopped (SR-2, SR-9)") {
    to_ready(); sd_ctl_dose_start(&C, 120000, 100000, T); CHECK(sd_ctl_pump_rate(&C) > 0);
    bad(SD_V_RANGE); CHECK(C.state == SD_ST_SAFE_HOLD); CHECK(sd_ctl_pump_rate(&C) == 0); CHECK(!C.infusing);
    CHECK(count_ev(SD_EV_DOSE_STOPPED) == 1);
}
TEST(s08, "READY + flag / disagreement / I/O failure: SAFE_HOLD") {
    sd_vresult_t crit[] = {SD_V_FLAG, SD_V_DISAGREE, SD_V_IO};
    for (int i = 0; i < 3; i++) { to_ready(); bad(crit[i]); CHECK(C.state == SD_ST_SAFE_HOLD); }
}
TEST(s09, "stale data: WARNING and dose rejected; stale for 1 s: SAFE_HOLD (SR-1)") {
    to_ready(); bad(SD_V_STALE); CHECK(C.state == SD_ST_WARNING);
    CHECK(sd_ctl_dose_start(&C, 100000, 1000, T) == SD_R_NOT_READY);
    for (int i = 0; i < 8; i++) bad(SD_V_STALE);
    CHECK(C.state == SD_ST_WARNING); bad(SD_V_STALE); bad(SD_V_STALE); CHECK(C.state == SD_ST_SAFE_HOLD);
}
TEST(s10, "WARNING clears after 10 clean samples; infusion is NOT resumed automatically") {
    to_ready(); sd_ctl_dose_start(&C, 120000, 100000, T); bad(SD_V_SPIKE); CHECK(C.state == SD_ST_WARNING); CHECK(sd_ctl_pump_rate(&C) == 0);
    ok(9); CHECK(C.state == SD_ST_WARNING); ok(1); CHECK(C.state == SD_ST_READY); CHECK(sd_ctl_pump_rate(&C) == 0);
}
TEST(s11, "3 spikes within 2 s: SAFE_HOLD; spikes spread out do not escalate (SR-3)") {
    to_ready(); bad(SD_V_SPIKE); bad(SD_V_SPIKE); CHECK(C.state == SD_ST_WARNING); bad(SD_V_SPIKE); CHECK(C.state == SD_ST_SAFE_HOLD);
    to_ready(); for (int i = 0; i < 4; i++) { bad(SD_V_SPIKE); ok(25); } CHECK(C.state == SD_ST_READY);
}
TEST(s12, "corrupt samples: 1-2 WARNING, 3 consecutive SAFE_HOLD; a good sample resets the run (SR-4)") {
    to_ready(); bad(SD_V_CORRUPT); bad(SD_V_CORRUPT); CHECK(C.state == SD_ST_WARNING); ok(1); bad(SD_V_CORRUPT); bad(SD_V_CORRUPT); CHECK(C.state == SD_ST_WARNING);
    bad(SD_V_CORRUPT); CHECK(C.state == SD_ST_SAFE_HOLD);
}
TEST(s13, "sensor down: SAFE_HOLD; samples cannot start recovery until sensor up (SR-8, SR-11)") {
    to_ready(); sd_ctl_on_sensor_down(&C, T); CHECK(C.state == SD_ST_SAFE_HOLD);
    ok(5); CHECK(C.state == SD_ST_SAFE_HOLD);
    sd_ctl_on_sensor_up(&C, T); CHECK(C.state == SD_ST_RECOVERY_PENDING);
    ok(1); CHECK(C.state == SD_ST_RECOVERY_VALIDATION);
}
TEST(s14, "restart-limit latch: stays SAFE_HOLD, recovery and dosing refused until latch cleared (SR-10)") {
    to_ready(); sd_ctl_on_sensor_unavailable(&C, T); CHECK(C.state == SD_ST_SAFE_HOLD);
    sd_ctl_on_sensor_up(&C, T); ok(60); CHECK(C.state == SD_ST_SAFE_HOLD);
    CHECK(sd_ctl_dose_start(&C, 100000, 1000, T) == SD_R_LATCHED);
    sd_ctl_on_latch_cleared(&C, T); ok(1); CHECK(C.state == SD_ST_RECOVERY_PENDING);
}
TEST(s15, "dose limits: rate 0.1-500 mL/h, VTBI 0.1-1000 mL; boundaries accepted (SR-6)") {
    to_ready();
    CHECK(sd_ctl_dose_start(&C, 99, 1000, T) == SD_R_RATE_LIMIT);
    CHECK(sd_ctl_dose_start(&C, 500001, 1000, T) == SD_R_RATE_LIMIT);
    CHECK(sd_ctl_dose_start(&C, -5, 1000, T) == SD_R_RATE_LIMIT);
    CHECK(sd_ctl_dose_start(&C, 1000, 99, T) == SD_R_VTBI_LIMIT);
    CHECK(sd_ctl_dose_start(&C, 1000, 1000001, T) == SD_R_VTBI_LIMIT);
    CHECK(sd_ctl_dose_start(&C, 100, 100, T) == SD_R_OK);
    CHECK(sd_ctl_dose_start(&C, 500000, 1000000, T) == SD_R_ALREADY_INFUSING);   /* review fix */
    CHECK(sd_ctl_dose_stop(&C, T) == SD_R_OK);
    CHECK(sd_ctl_dose_start(&C, 500000, 1000000, T) == SD_R_OK);
}
TEST(s16, "dose needs a fresh valid sample even in READY (SR-0)") {
    to_ready(); T += 301; CHECK(sd_ctl_dose_start(&C, 1000, 1000, T) == SD_R_NO_FRESH_DATA);
}
TEST(s17, "infusion completes after the requested volume and the pump stops") {
    to_ready(); CHECK(sd_ctl_dose_start(&C, 360000, 500, T) == SD_R_OK); /* 360 mL/h = 0.1 mL/s, 0.5 mL */
    ok(49); CHECK(C.infusing); ok(2); CHECK(!C.infusing); CHECK(count_ev(SD_EV_DOSE_COMPLETE) == 1); CHECK(sd_ctl_pump_rate(&C) == 0);
}
TEST(s18, "a re-created controller never starts in READY (SR-12)") {
    to_ready(); CHECK(C.state == SD_ST_READY); fresh_ctl(); CHECK(C.state == SD_ST_SAFE_HOLD);
}
TEST(s19, "REPEAT samples change nothing") {
    fresh_ctl(); ok(10); uint32_t vr = C.valid_run; sd_ctl_on_sample(&C, SD_V_REPEAT, NULL, T + 100); CHECK(C.valid_run == vr);
}
TEST(s20, "shutdown from any state; later samples and commands have no effect") {
    to_ready(); sd_ctl_shutdown(&C, T); CHECK(C.state == SD_ST_SHUTDOWN); ok(60); CHECK(C.state == SD_ST_SHUTDOWN);
    CHECK(sd_ctl_dose_start(&C, 1000, 1000, T) == SD_R_NOT_READY);
}
TEST(s21, "every state x every sample result: READY only reachable from READY/WARNING with OK") {
    sd_vresult_t all[] = {SD_V_OK, SD_V_REPEAT, SD_V_STALE, SD_V_RANGE, SD_V_SPIKE, SD_V_CORRUPT, SD_V_FLAG, SD_V_DISAGREE, SD_V_IO};
    for (int st = 0; st < SD_ST__COUNT; st++) for (unsigned k = 0; k < sizeof all / sizeof all[0]; k++) {
        fresh_ctl(); ok(1); C.state = (sd_state_t)st; C.valid_run = 10; C.clean_run = 9;
        sd_state_t before = C.state; bad(all[k]);
        if (C.state == SD_ST_READY && before != SD_ST_READY) CHECK(before == SD_ST_WARNING && all[k] == SD_V_OK);
        if (before == SD_ST_READY && all[k] != SD_V_OK && all[k] != SD_V_REPEAT) CHECK(C.state != SD_ST_READY);
    }
}
/* Property test: random event sequences must never violate the safety invariants. */
static uint32_t rng = 12345u;
static uint32_t rnd(void) { rng = rng * 1103515245u + 12345u; return rng >> 8; }
TEST(s23, "low-rate dose accounting: 0.1 mL at 0.1 mL/h completes after 1 h, not later (no rounding loss)") {
    to_ready(); uint64_t t0 = T;
    CHECK(sd_ctl_dose_start(&C, 100, 100, T) == SD_R_OK);
    for (int i = 0; i < 60000 && C.infusing; i++) ok(1);
    CHECK(!C.infusing);
    CHECK(T - t0 >= 3599000u && T - t0 <= 3601000u);
}

TEST(s22, "200k random events: dose only accepted in READY with fresh data; pump>0 only in READY; READY entered only via ACK or WARNING-clear") {
    int violations = 0, accepted = 0;
    fresh_ctl();
    for (int i = 0; i < 200000 && !violations; i++) {
        int ev = (int)(rnd() % 100);
        int before_n = ncap;
        if (ev < 80) { int r = (int)(rnd() % 100); bad(r < 98 ? SD_V_OK : (sd_vresult_t)(2 + rnd() % 7)); }
        else if (ev < 86) { sd_state_t st = C.state; int fr = C.have_valid && T - C.last_valid_ms <= CFG.stale_ms;
            if (sd_ctl_dose_start(&C, (int32_t)(rnd() % 600000), (int32_t)(rnd() % 1100000), T) == SD_R_OK) { accepted++; if (st != SD_ST_READY || !fr) violations++; } }
        else if (ev < 92) sd_ctl_ack(&C, T);
        else if (ev < 93) sd_ctl_on_sensor_down(&C, T);
        else if (ev < 96) sd_ctl_on_sensor_up(&C, T);
        else if (ev < 97) sd_ctl_on_sensor_unavailable(&C, T);
        else if (ev < 98) sd_ctl_on_latch_cleared(&C, T);
        else sd_ctl_dose_stop(&C, T);
        if (sd_ctl_pump_rate(&C) > 0 && C.state != SD_ST_READY) violations++;
        for (int j = before_n; j < ncap; j++)
            if (cap[j].type == SD_EV_STATE_CHANGE && cap[j].state_to == SD_ST_READY &&
                !((cap[j].state_from == SD_ST_AWAITING_ACK && cap[j].reason == SD_R_ACK_ACCEPTED) ||
                  (cap[j].state_from == SD_ST_WARNING && cap[j].reason == SD_R_WARNING_CLEARED))) violations++;
        if (ncap > CAP - 64) ncap = 0;
    }
    CHECK(violations == 0); CHECK(accepted > 0);
    printf("INFO UT-STATE-22 accepted_doses=%d\n", accepted);
}

/* ------------------------------------------------------------ restart policy */
TEST(p01, "3 restarts allowed with backoff 500/1000/2000 ms; 4th failure in window latches") {
    sd_rpolicy_t p; uint32_t d = 0; sd_rp_init(&p, 3, 60000, 500, 8000);
    CHECK(sd_rp_on_failure(&p, 1000, &d) == 1 && d == 500);
    CHECK(sd_rp_on_failure(&p, 2000, &d) == 1 && d == 1000);
    CHECK(sd_rp_on_failure(&p, 3000, &d) == 1 && d == 2000);
    CHECK(sd_rp_on_failure(&p, 4000, &d) == 0); CHECK(p.latched); CHECK(p.restarts == 3);
}
TEST(p02, "failures spread beyond the window do not latch") {
    sd_rpolicy_t p; uint32_t d; sd_rp_init(&p, 3, 60000, 500, 8000);
    for (int i = 0; i < 10; i++) CHECK(sd_rp_on_failure(&p, 1000 + (uint64_t)i * 30000, &d) == 1);
    CHECK(!p.latched);
}
TEST(p03, "latched policy refuses until operator reset, then allows again") {
    sd_rpolicy_t p; uint32_t d; sd_rp_init(&p, 1, 60000, 500, 8000);
    sd_rp_on_failure(&p, 1, &d); CHECK(sd_rp_on_failure(&p, 2, &d) == 0); CHECK(sd_rp_on_failure(&p, 100000, &d) == 0);
    sd_rp_reset(&p); CHECK(sd_rp_on_failure(&p, 100001, &d) == 1);
}
TEST(p04, "backoff is capped at the maximum") {
    sd_rpolicy_t p; uint32_t d = 0; sd_rp_init(&p, 10, 600000, 500, 3000);
    for (int i = 0; i < 6; i++) sd_rp_on_failure(&p, (uint64_t)i + 1, &d);
    CHECK(d == 3000);
}

/* ------------------------------------------------------------ events */
TEST(e01, "event ring returns events after an id, oldest first") {
    static sd_ering_t r; sd_ering_init(&r, 1); sd_event_t e; memset(&e, 0, sizeof e);
    for (int i = 0; i < 5; i++) { e.value_milli = i; sd_ering_push(&r, &e); }
    sd_event_t out[10]; uint32_t n = sd_ering_since(&r, 2, out, 10);
    CHECK(n == 3); CHECK(out[0].id == 3 && out[2].id == 5); CHECK(sd_ering_last_id(&r) == 5);
    CHECK(sd_ering_since(&r, 5, out, 10) == 0);
}
TEST(e02, "ring wrap keeps the newest 512 events") {
    static sd_ering_t r; sd_ering_init(&r, 1); sd_event_t e; memset(&e, 0, sizeof e);
    for (int i = 0; i < 1000; i++) sd_ering_push(&r, &e);
    static sd_event_t out[600]; uint32_t n = sd_ering_since(&r, 0, out, 600);
    CHECK(n == 512); CHECK(out[0].id == 489); CHECK(out[511].id == 1000);
}
TEST(e03, "JSON escaping of quotes, backslashes and control characters") {
    char o[64]; sd_json_escape("a\"b\\c\nd\x01", o, sizeof o); CHECK(strcmp(o, "a\\\"b\\\\c\\nd\\u0001") == 0);
    sd_json_escape("abcdef", o, 4); CHECK(strlen(o) == 3);
}
TEST(e04, "event JSON is complete; truncation is reported") {
    sd_event_t e; memset(&e, 0, sizeof e); e.id = 7; e.type = SD_EV_STATE_CHANGE; e.state_from = SD_ST_READY; e.state_to = SD_ST_SAFE_HOLD;
    e.reason = SD_R_OUT_OF_RANGE; e.rule = 2; strcpy(e.detail, "x\"y");
    char b[512]; int n = sd_event_json(&e, b, sizeof b);
    CHECK(n > 0); CHECK(strstr(b, "\"to\":\"SAFE_HOLD\"") != NULL); CHECK(strstr(b, "\"detail\":\"x\\\"y\"") != NULL);
    CHECK(sd_event_json(&e, b, 20) == -1);
}

TEST(h01, "SHA-256 FIPS 180-4 vectors (\"abc\", 448-bit message)") {
    uint8_t d[32]; char x[65]; sd_sha256_t c;
    sd_sha256_init(&c); sd_sha256_update(&c, "abc", 3); sd_sha256_final(&c, d); sd_hex(d, 32, x);
    CHECK(strcmp(x, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
    const char *m = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    sd_sha256_init(&c); sd_sha256_update(&c, m, strlen(m)); sd_sha256_final(&c, d); sd_hex(d, 32, x);
    CHECK(strcmp(x, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0);
}
TEST(h02, "HMAC-SHA256 RFC 4231 test case 2 and a 131-byte key (case 6)") {
    uint8_t d[32]; char x[65];
    const char *m = "what do ya want for nothing?";
    sd_hmac_sha256("Jefe", 4, m, strlen(m), d); sd_hex(d, 32, x);
    CHECK(strcmp(x, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843") == 0);
    uint8_t k[131]; memset(k, 0xaa, sizeof k);
    const char *m6 = "Test Using Larger Than Block-Size Key - Hash Key First";
    sd_hmac_sha256(k, sizeof k, m6, strlen(m6), d); sd_hex(d, 32, x);
    CHECK(strcmp(x, "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54") == 0);
}

int main(void)
{
    sd_config_default(&CFG);
    RUN(crc1, "UT-CRC-01"); RUN(crc2, "UT-CRC-02");
    RUN(v01, "UT-VAL-01"); RUN(v02, "UT-VAL-02"); RUN(v03, "UT-VAL-03"); RUN(v04, "UT-VAL-04");
    RUN(v05, "UT-VAL-05"); RUN(v06, "UT-VAL-06"); RUN(v07, "UT-VAL-07"); RUN(v08, "UT-VAL-08");
    RUN(v09, "UT-VAL-09"); RUN(v10, "UT-VAL-10"); RUN(v11, "UT-VAL-11"); RUN(v12, "UT-VAL-12");
    RUN(v13, "UT-VAL-13"); RUN(v14, "UT-VAL-14"); RUN(v15, "UT-VAL-15"); RUN(v16, "UT-VAL-16");
    RUN(v17, "UT-VAL-17");
    RUN(s01, "UT-STATE-01"); RUN(s02, "UT-STATE-02"); RUN(s03, "UT-STATE-03"); RUN(s04, "UT-STATE-04");
    RUN(s05, "UT-STATE-05"); RUN(s06, "UT-STATE-06"); RUN(s07, "UT-STATE-07"); RUN(s08, "UT-STATE-08");
    RUN(s09, "UT-STATE-09"); RUN(s10, "UT-STATE-10"); RUN(s11, "UT-STATE-11"); RUN(s12, "UT-STATE-12");
    RUN(s13, "UT-STATE-13"); RUN(s14, "UT-STATE-14"); RUN(s15, "UT-STATE-15"); RUN(s16, "UT-STATE-16");
    RUN(s17, "UT-STATE-17"); RUN(s18, "UT-STATE-18"); RUN(s19, "UT-STATE-19"); RUN(s20, "UT-STATE-20");
    RUN(s21, "UT-STATE-21"); RUN(s22, "UT-STATE-22"); RUN(s23, "UT-STATE-23");
    RUN(p01, "UT-SUP-01"); RUN(p02, "UT-SUP-02"); RUN(p03, "UT-SUP-03"); RUN(p04, "UT-SUP-04");
    RUN(e01, "UT-EVT-01"); RUN(e02, "UT-EVT-02"); RUN(e03, "UT-EVT-03"); RUN(e04, "UT-EVT-04");
    RUN(h01, "UT-SHA-01"); RUN(h02, "UT-SHA-02");
    printf("SUMMARY total=%d pass=%d fail=%d\n", g_total, g_total - g_fail, g_fail);
    return g_fail;
}
