/*
 * SafeDose - shared, OS-independent data types and configuration.
 * Engineering simulation only. NOT a medical device.
 *
 * This header has no QNX dependencies so the safety logic can also be
 * unit-tested on a development host. QNX IPC definitions live in sd_ipc.h.
 */
#ifndef SD_TYPES_H
#define SD_TYPES_H

#include <stdint.h>
#include <stddef.h>

/* ---------- Sensor sample (binary, returned by devctl on /dev/flow0) ---------- */
#define SD_SAMPLE_VERSION 1u

/* Sensor status flags reported by the (simulated) sensor hardware. */
#define SD_FLAG_OCCLUSION   0x0001u
#define SD_FLAG_AIR_IN_LINE 0x0002u
#define SD_FLAG_MASK_FAULTS (SD_FLAG_OCCLUSION | SD_FLAG_AIR_IN_LINE)

typedef struct {
    uint16_t version;      /* SD_SAMPLE_VERSION */
    uint16_t size;         /* sizeof(sd_sample_t) */
    uint32_t seq;          /* increases by 1 per new measurement; restarts at 1 when the driver restarts */
    uint64_t t_ms;         /* CLOCK_MONOTONIC time of the measurement, milliseconds */
    int32_t  flow_milli;   /* channel A flow, mL/h x 1000 (fixed point, no floats over IPC) */
    int32_t  flow2_milli;  /* channel B (redundant) flow, mL/h x 1000 */
    uint32_t flags;        /* SD_FLAG_* */
    uint16_t crc;          /* CRC-16/CCITT-FALSE over all bytes before this field */
    uint16_t reserved;     /* must be 0 */
} sd_sample_t;

/* ---------- Configuration (simulation parameters, not clinical values) ---------- */
typedef struct {
    uint32_t stale_ms;            /* SR-1: sample older than this is stale            */
    uint32_t stale_hold_ms;       /* SR-1: stale for longer than this -> SAFE_HOLD    */
    int32_t  flow_min_milli;      /* SR-2: plausible range                            */
    int32_t  flow_max_milli;
    int32_t  max_delta_milli;     /* SR-3: max change between consecutive samples     */
    uint32_t spike_limit;         /* SR-3: this many spikes ...                       */
    uint32_t spike_window_ms;     /*       ... within this window -> SAFE_HOLD        */
    uint32_t corrupt_limit;       /* SR-4: consecutive corrupt samples -> SAFE_HOLD   */
    int32_t  disagree_abs_milli;  /* SR-16: channel A/B allowed absolute difference   */
    uint32_t disagree_pct;        /*        ... or percentage of channel A            */
    uint32_t validation_samples;  /* SR-11: consecutive valid samples for recovery    */
    uint32_t warning_clear_samples; /* clean samples to leave WARNING                 */
    int32_t  rate_min_milli;      /* SR-6: dose request limits                        */
    int32_t  rate_max_milli;
    int32_t  vtbi_min_milli;      /* volume to be infused, mL x 1000                  */
    int32_t  vtbi_max_milli;
} sd_config_t;

void sd_config_default(sd_config_t *cfg);

/* ---------- Validation result of one sample ---------- */
typedef enum {
    SD_V_OK = 0,
    SD_V_REPEAT,    /* same sample as last time and still fresh: no new information */
    SD_V_STALE,     /* SR-1 */
    SD_V_RANGE,     /* SR-2 */
    SD_V_SPIKE,     /* SR-3 */
    SD_V_CORRUPT,   /* SR-4 */
    SD_V_FLAG,      /* SR-5 */
    SD_V_DISAGREE,  /* SR-16 */
    SD_V_IO,        /* SR-8: sample could not be obtained (driver gone, timeout) */
    SD_V__COUNT
} sd_vresult_t;

/* ---------- Controller states ---------- */
typedef enum {
    SD_ST_INITIALIZING = 0,
    SD_ST_READY,
    SD_ST_WARNING,
    SD_ST_SAFE_HOLD,
    SD_ST_RECOVERY_PENDING,
    SD_ST_RECOVERY_VALIDATION,
    SD_ST_AWAITING_ACK,
    SD_ST_SHUTDOWN,
    SD_ST__COUNT
} sd_state_t;

/* ---------- Reason codes (why something happened / was rejected) ---------- */
typedef enum {
    SD_R_NONE = 0,
    SD_R_OK,
    SD_R_NOT_READY,          /* SR-0: dose only in READY */
    SD_R_RATE_LIMIT,         /* SR-6 */
    SD_R_VTBI_LIMIT,         /* SR-6 */
    SD_R_NO_FRESH_DATA,      /* SR-0/SR-1: no fresh valid sample */
    SD_R_STALE_DATA,
    SD_R_OUT_OF_RANGE,
    SD_R_IMPLAUSIBLE_CHANGE,
    SD_R_CORRUPT_DATA,
    SD_R_SENSOR_FLAG,
    SD_R_SENSOR_DISAGREE,
    SD_R_SENSOR_IO,
    SD_R_SENSOR_DOWN,
    SD_R_SENSOR_UP,
    SD_R_SENSOR_UNAVAILABLE, /* SR-10 latch */
    SD_R_LATCH_CLEARED,
    SD_R_VALIDATION_STARTED,
    SD_R_VALIDATION_PASSED,
    SD_R_VALIDATION_FAILED,
    SD_R_ACK_ACCEPTED,
    SD_R_ACK_NOT_EXPECTED,
    SD_R_STARTUP,            /* SR-12 */
    SD_R_SHUTDOWN,
    SD_R_DOSE_STARTED,
    SD_R_DOSE_STOPPED,
    SD_R_DOSE_COMPLETE,
    SD_R_WARNING_CLEARED,
    SD_R_BAD_REQUEST,
    SD_R_LATCHED,            /* request refused because sensor latched unavailable */
    SD_R_ALREADY_INFUSING,   /* SR-6: a running infusion must be stopped before a new one starts */
    SD_R_NOT_AUTHORIZED,     /* SR-19: only root (the gateway, sd_cli) may start a dose, acknowledge or inject process faults */
    SD_R__COUNT
} sd_reason_t;

/* ---------- Events recorded in the audit log (SR-14) ---------- */
typedef enum {
    SD_EV_STATE_CHANGE = 1,
    SD_EV_DOSE_ACCEPTED,
    SD_EV_DOSE_REJECTED,
    SD_EV_DOSE_STOPPED,
    SD_EV_DOSE_COMPLETE,
    SD_EV_SAMPLE_REJECTED,
    SD_EV_SENSOR_DOWN,
    SD_EV_SENSOR_UP,
    SD_EV_SENSOR_UNAVAILABLE,
    SD_EV_LATCH_CLEARED,
    SD_EV_VALIDATION_PROGRESS,
    SD_EV_ACK,
    SD_EV_ACK_REJECTED,
    SD_EV_INFO,
    SD_EV__COUNT
} sd_event_type_t;

#define SD_DETAIL_LEN 64
typedef struct {
    uint32_t id;
    uint32_t sample_seq;
    uint64_t t_ms;
    uint16_t type;        /* sd_event_type_t */
    uint8_t  state_from;  /* sd_state_t */
    uint8_t  state_to;
    uint16_t reason;      /* sd_reason_t */
    uint16_t rule;        /* SR number, 0 = none */
    int32_t  flow_milli;
    int32_t  value_milli; /* request rate, count, etc. depending on type */
    char     detail[SD_DETAIL_LEN];
} sd_event_t;

/* Text helpers (never NULL). */
const char *sd_state_name(sd_state_t s);
const char *sd_reason_name(sd_reason_t r);
const char *sd_reason_text(sd_reason_t r);
const char *sd_vresult_name(sd_vresult_t v);
const char *sd_event_type_name(sd_event_type_t t);

#endif
