/* SafeDose - names, human-readable texts and default configuration. */
#include "sd_types.h"

void sd_config_default(sd_config_t *c)
{
    c->stale_ms = 300;              /* 3 sensor periods at 10 Hz */
    c->stale_hold_ms = 1000;
    c->flow_min_milli = 0;
    c->flow_max_milli = 999900;     /* 999.9 mL/h */
    c->max_delta_milli = 50000;     /* 50 mL/h per 100 ms sample */
    c->spike_limit = 3;
    c->spike_window_ms = 2000;
    c->corrupt_limit = 3;
    c->disagree_abs_milli = 5000;   /* 5 mL/h */
    c->disagree_pct = 10;           /* or 10 % of channel A, whichever is larger */
    c->validation_samples = 50;     /* SR-11 */
    c->warning_clear_samples = 10;
    c->rate_min_milli = 100;        /* 0.1 mL/h */
    c->rate_max_milli = 500000;     /* 500 mL/h */
    c->vtbi_min_milli = 100;        /* 0.1 mL */
    c->vtbi_max_milli = 1000000;    /* 1000 mL */
}

static const char *const st_names[SD_ST__COUNT] = {
    "INITIALIZING", "READY", "WARNING", "SAFE_HOLD",
    "RECOVERY_PENDING", "RECOVERY_VALIDATION", "AWAITING_ACK", "SHUTDOWN"
};

const char *sd_state_name(sd_state_t s)
{
    return ((unsigned)s < SD_ST__COUNT) ? st_names[s] : "UNKNOWN";
}

static const char *const v_names[SD_V__COUNT] = {
    "OK", "REPEAT", "STALE", "RANGE", "SPIKE", "CORRUPT", "FLAG", "DISAGREE", "IO"
};

const char *sd_vresult_name(sd_vresult_t v)
{
    return ((unsigned)v < SD_V__COUNT) ? v_names[v] : "UNKNOWN";
}

static const struct { const char *name; const char *text; } reasons[SD_R__COUNT] = {
    [SD_R_NONE]               = {"NONE", ""},
    [SD_R_OK]                 = {"OK", "All checks passed"},
    [SD_R_NOT_READY]          = {"NOT_READY", "Dosing is only allowed in READY"},
    [SD_R_RATE_LIMIT]         = {"RATE_LIMIT", "Requested rate is outside 0.1-500 mL/h"},
    [SD_R_VTBI_LIMIT]         = {"VTBI_LIMIT", "Requested volume is outside 0.1-1000 mL"},
    [SD_R_NO_FRESH_DATA]      = {"NO_FRESH_DATA", "No fresh, valid sensor sample is available"},
    [SD_R_STALE_DATA]         = {"STALE_DATA", "Sensor data is older than the freshness limit"},
    [SD_R_OUT_OF_RANGE]       = {"OUT_OF_RANGE", "Sensor reading is physically impossible"},
    [SD_R_IMPLAUSIBLE_CHANGE] = {"IMPLAUSIBLE_CHANGE", "Sensor reading changed faster than physically plausible"},
    [SD_R_CORRUPT_DATA]       = {"CORRUPT_DATA", "Sensor sample failed integrity checks (CRC, size, sequence)"},
    [SD_R_SENSOR_FLAG]        = {"SENSOR_FLAG", "Sensor reported a fault (occlusion or air-in-line)"},
    [SD_R_SENSOR_DISAGREE]    = {"SENSOR_DISAGREE", "Redundant sensor channels disagree"},
    [SD_R_SENSOR_IO]          = {"SENSOR_IO", "Sensor could not be read (driver missing or not responding)"},
    [SD_R_SENSOR_DOWN]        = {"SENSOR_DOWN", "Supervisor reported the sensor driver process failed"},
    [SD_R_SENSOR_UP]          = {"SENSOR_UP", "Supervisor restarted the sensor driver; it must now re-earn trust"},
    [SD_R_SENSOR_UNAVAILABLE] = {"SENSOR_UNAVAILABLE", "Restart limit reached; sensor latched unavailable until operator reset"},
    [SD_R_LATCH_CLEARED]      = {"LATCH_CLEARED", "Operator reset the restart latch"},
    [SD_R_VALIDATION_STARTED] = {"VALIDATION_STARTED", "First valid sample after the fault; counting consecutive valid samples"},
    [SD_R_VALIDATION_PASSED]  = {"VALIDATION_PASSED", "Required consecutive valid samples received; operator acknowledgement required"},
    [SD_R_VALIDATION_FAILED]  = {"VALIDATION_FAILED", "Invalid sample during recovery; validation count reset"},
    [SD_R_ACK_ACCEPTED]       = {"ACK_ACCEPTED", "Operator acknowledged recovery"},
    [SD_R_ACK_NOT_EXPECTED]   = {"ACK_NOT_EXPECTED", "Acknowledgement is only accepted in AWAITING_ACK"},
    [SD_R_STARTUP]            = {"STARTUP", "Controller started; READY must be earned (never restored)"},
    [SD_R_SHUTDOWN]           = {"SHUTDOWN", "Controller shutting down"},
    [SD_R_DOSE_STARTED]       = {"DOSE_STARTED", "Dose request accepted"},
    [SD_R_DOSE_STOPPED]       = {"DOSE_STOPPED", "Dosing stopped"},
    [SD_R_DOSE_COMPLETE]      = {"DOSE_COMPLETE", "Requested volume delivered"},
    [SD_R_WARNING_CLEARED]    = {"WARNING_CLEARED", "Anomaly cleared after consecutive clean samples"},
    [SD_R_BAD_REQUEST]        = {"BAD_REQUEST", "Malformed request"},
    [SD_R_LATCHED]            = {"LATCHED", "Sensor is latched unavailable; operator reset required"},
    [SD_R_ALREADY_INFUSING]   = {"ALREADY_INFUSING", "An infusion is running; stop it before starting a new one"},
    [SD_R_NOT_AUTHORIZED]     = {"NOT_AUTHORIZED", "Request refused: the sending process is not authorised for this command"},
};

const char *sd_reason_name(sd_reason_t r)
{
    return ((unsigned)r < SD_R__COUNT && reasons[r].name) ? reasons[r].name : "UNKNOWN";
}

const char *sd_reason_text(sd_reason_t r)
{
    return ((unsigned)r < SD_R__COUNT && reasons[r].text) ? reasons[r].text : "";
}

static const char *const ev_names[SD_EV__COUNT] = {
    [0] = "NONE",
    [SD_EV_STATE_CHANGE] = "STATE_CHANGE",
    [SD_EV_DOSE_ACCEPTED] = "DOSE_ACCEPTED",
    [SD_EV_DOSE_REJECTED] = "DOSE_REJECTED",
    [SD_EV_DOSE_STOPPED] = "DOSE_STOPPED",
    [SD_EV_DOSE_COMPLETE] = "DOSE_COMPLETE",
    [SD_EV_SAMPLE_REJECTED] = "SAMPLE_REJECTED",
    [SD_EV_SENSOR_DOWN] = "SENSOR_DOWN",
    [SD_EV_SENSOR_UP] = "SENSOR_UP",
    [SD_EV_SENSOR_UNAVAILABLE] = "SENSOR_UNAVAILABLE",
    [SD_EV_LATCH_CLEARED] = "LATCH_CLEARED",
    [SD_EV_VALIDATION_PROGRESS] = "VALIDATION_PROGRESS",
    [SD_EV_ACK] = "ACK",
    [SD_EV_ACK_REJECTED] = "ACK_REJECTED",
    [SD_EV_INFO] = "INFO",
};

const char *sd_event_type_name(sd_event_type_t t)
{
    return ((unsigned)t < SD_EV__COUNT && ev_names[t]) ? ev_names[t] : "UNKNOWN";
}
