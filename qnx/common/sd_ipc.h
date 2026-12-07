#ifndef SD_IPC_H
#define SD_IPC_H
/*
 * SafeDose - QNX IPC protocol: device path, devctl commands, message types,
 * pulse codes, request/reply structures. QNX only.
 *
 * Rules learned in the Phase 0 probe:
 *  - QNX already defines msg_t, so every SafeDose type is prefixed sd_.
 *  - Custom message types must be above _IO_MAX (0x1FF); 0x100 is _IO_CONNECT,
 *    which name_open() sends first. Servers must answer _IO_CONNECT with EOK.
 */
#include <stdint.h>
#include <devctl.h>
#include <sys/iomsg.h>
#include "sd_types.h"

#define SD_DEV_PATH   "/dev/flow0"
#define SD_CTL_NAME   "safedose_ctl"
#define SD_SUP_NAME   "safedose_sup"
#define SD_RUN_DIR    "/data/safedose"
#define SD_EVENT_LOG  SD_RUN_DIR "/events.log"
#define SD_TOKEN_FILE SD_RUN_DIR "/token"
#define SD_LATCH_FILE SD_RUN_DIR "/sensor_latched"   /* SR-10 latch survives a supervisor restart */
#define SD_LOG_ROTATE_BYTES (1024 * 1024)          /* events.log -> events.log.1 when larger */
#define SD_GW_PORT    7100

/* ---- simulated sensor faults (devctl SET_FAULT or "fault <name>" written to /dev/flow0) ---- */
typedef enum {
    SD_FAULT_NONE = 0,
    SD_FAULT_STALE,     /* driver keeps returning its last sample (frozen)        */
    SD_FAULT_RANGE,     /* physically impossible reading                          */
    SD_FAULT_SPIKE,     /* implausible jumps between samples                      */
    SD_FAULT_CORRUPT,   /* sample fails its CRC                                   */
    SD_FAULT_FLAG,      /* sensor reports occlusion                               */
    SD_FAULT_DISAGREE,  /* redundant channel B disagrees with channel A           */
    SD_FAULT_HANG,      /* driver stops replying to clients (hung driver)         */
    SD_FAULT__COUNT
} sd_fault_t;

const char *sd_fault_name(sd_fault_t f);
int sd_fault_parse(const char *name, sd_fault_t *out);   /* 0 on success */

/* ---- devctl commands on /dev/flow0 ---- */
#define DCMD_SD_GET_SAMPLE  __DIOF(_DCMD_MISC, 0x51, sd_sample_t)
#define DCMD_SD_SET_FAULT   __DIOT(_DCMD_MISC, 0x52, int32_t)
#define DCMD_SD_PING        __DION(_DCMD_MISC, 0x53)
#define DCMD_SD_SET_TARGET  __DIOT(_DCMD_MISC, 0x54, int32_t)   /* simulated line flow driven by the pump, mL/h x1000 */

/* ---- pulse codes (within _PULSE_CODE_MINAVAIL.._PULSE_CODE_MAXAVAIL) ---- */
#define SD_PULSE_TICK               1
#define SD_PULSE_SENSOR_DOWN        2
#define SD_PULSE_SENSOR_UP          3
#define SD_PULSE_SENSOR_UNAVAILABLE 4
#define SD_PULSE_LATCH_CLEARED      5

/* ---- message types (all above _IO_MAX) ---- */
#define SD_MSG_BASE (_IO_MAX + 0x100)
enum {
    SD_MSG_DOSE_START = SD_MSG_BASE + 1,  /* a = rate mL/h x1000, b = vtbi mL x1000 */
    SD_MSG_DOSE_STOP,
    SD_MSG_OP_ACK,
    SD_MSG_GET_STATUS,
    SD_MSG_GET_EVENTS,                    /* since = last event id already seen */
    SD_MSG_SUP_KILL_SENSOR,               /* simulation: crash the sensor driver */
    SD_MSG_SUP_RESET_LATCH,               /* operator reset of the restart latch */
    SD_MSG_SUP_GET_STATUS,
    SD_MSG_SUP_KILL_CTL,                  /* simulation: crash the controller */
    SD_MSG__END
};

#define SD_PROTO_VERSION 1
typedef struct {
    uint16_t type;      /* first 16 bits, like every QNX message */
    uint16_t version;   /* SD_PROTO_VERSION */
    int32_t  a;
    int32_t  b;
    uint32_t since;
} sd_req_t;

typedef struct {
    int32_t result;     /* 0 = accepted, else sd_reason_t of the rejection */
    int32_t reason;     /* sd_reason_t */
} sd_reply_t;

typedef struct {
    int32_t  result;
    uint8_t  state;              /* sd_state_t */
    uint8_t  sensor_down;
    uint8_t  latched;
    uint8_t  infusing;
    uint8_t  sensor_link;        /* controller currently has /dev/flow0 open and answering */
    uint8_t  last_vresult;       /* sd_vresult_t of the latest sample */
    uint16_t last_reason;
    uint16_t last_rule;
    uint16_t pad;
    uint32_t valid_run;
    uint32_t validation_target;
    uint32_t last_seq;
    int32_t  last_flow_milli;
    int32_t  last_flow2_milli;
    uint32_t last_flags;
    int32_t  pump_rate_milli;
    int32_t  rate_milli;
    int32_t  vtbi_milli;
    int64_t  delivered_nl;
    uint64_t now_ms;
    uint64_t last_valid_ms;
    uint64_t started_ms;
    uint32_t samples_total;
    uint32_t samples_rejected[SD_V__COUNT];
    uint32_t doses_accepted;
    uint32_t doses_rejected;
    uint32_t last_event_id;
    uint32_t cycles;
    uint32_t overruns;           /* SafeDose's own control cycles that started late (own-software metric) */
    uint32_t watchdog_trips;     /* times the watchdog found the control cycle stalled */
    uint32_t log_lost;           /* events that left the ring before the logger wrote them */
    uint32_t log_errors;         /* failed audit-file writes */
    int32_t  pid;
} sd_status_t;

#define SD_EVENTS_MAX 16
typedef struct {
    int32_t    result;
    uint32_t   count;
    uint32_t   last_id;
    sd_event_t ev[SD_EVENTS_MAX];
} sd_events_reply_t;

typedef struct {
    int32_t  result;
    int32_t  sensor_pid;
    int32_t  ctl_pid;
    uint32_t sensor_restarts;
    uint32_t ctl_restarts;
    uint32_t sensor_failures;
    uint32_t failures_in_window;
    uint32_t max_restarts;
    uint32_t window_ms;
    uint32_t last_backoff_ms;
    uint8_t  latched;
    uint8_t  sensor_alive;
    uint8_t  ctl_alive;
    uint8_t  restart_pending;
    uint32_t hang_detections;
    uint64_t last_fail_ms;
    uint64_t now_ms;
    char     last_action[64];
} sd_sup_status_t;

#endif
