/*
 * SafeDose sd_cli - command-line client for safedose_ctl and safedose_sup.
 *   sd_cli status | events [since] | dose <mL/h> <mL> | stop | ack
 *   sd_cli sup | kill-sensor | kill-ctl | reset-latch
 *   sd_cli fault <name>          (writes to /dev/flow0)
 *   sd_cli wait-state <STATE> <timeout_ms>   (exit 0 when reached, 1 on timeout)
 * Prints key=value lines so test scripts can grep them.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "../common/sd_types.h"
#include "../common/sd_ipc.h"
#include "../common/sd_util.h"
#include "../common/sd_events.h"

static int send_req(const char *name, uint16_t type, int32_t a, int32_t b, uint32_t since,
                    void *reply, size_t rlen)
{
    int coid = name_open(name, 0);
    if (coid == -1) { fprintf(stderr, "error=cannot_connect name=%s errno=%s\n", name, strerror(errno)); return -1; }
    sd_req_t req = { .type = type, .version = SD_PROTO_VERSION, .a = a, .b = b, .since = since };
    uint64_t t = 2000000000ULL;
    TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY, NULL, &t, NULL);
    long rc = MsgSend(coid, &req, sizeof req, reply, rlen);
    int err = errno;
    name_close(coid);
    if (rc == -1) { fprintf(stderr, "error=send_failed errno=%s\n", strerror(err)); return -1; }
    return 0;
}

static void print_status(const sd_status_t *s)
{
    printf("state=%s\nsensor_link=%u\nsensor_down=%u\nlatched=%u\ninfusing=%u\n",
           sd_state_name((sd_state_t)s->state), s->sensor_link, s->sensor_down, s->latched, s->infusing);
    printf("last_vresult=%s\nlast_reason=%s\nlast_rule=%u\nvalid_run=%u/%u\n",
           sd_vresult_name((sd_vresult_t)s->last_vresult), sd_reason_name((sd_reason_t)s->last_reason),
           s->last_rule, s->valid_run, s->validation_target);
    printf("seq=%u\nflow_a_milli=%d\nflow_b_milli=%d\nflags=0x%x\n", s->last_seq,
           s->last_flow_milli, s->last_flow2_milli, s->last_flags);
    printf("pump_rate_milli=%d\nrate_milli=%d\nvtbi_milli=%d\ndelivered_ul=%lld\n", s->pump_rate_milli,
           s->rate_milli, s->vtbi_milli, (long long)(s->delivered_nl / 1000));
    printf("samples_total=%u\ndoses_accepted=%u\ndoses_rejected=%u\nlast_event_id=%u\ncycles=%u\noverruns=%u\nwatchdog_trips=%u\nlog_lost=%u\nlog_errors=%u\npid=%d\n",
           s->samples_total, s->doses_accepted, s->doses_rejected, s->last_event_id, s->cycles,
           s->overruns, s->watchdog_trips, s->log_lost, s->log_errors, s->pid);
    for (int i = 0; i < SD_V__COUNT; i++)
        if (s->samples_rejected[i]) printf("rejected_%s=%u\n", sd_vresult_name((sd_vresult_t)i), s->samples_rejected[i]);
}

static int print_reply(const sd_reply_t *r)
{
    printf("result=%s\nreason=%s\n", r->result == 0 ? "ACCEPTED" : "REJECTED", sd_reason_name((sd_reason_t)r->reason));
    return r->result == 0 ? 0 : 3;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: sd_cli status|events [since]|dose <mL/h> <mL>|stop|ack|sup|kill-sensor|kill-ctl|reset-latch|fault <name>|wait-state <S> <ms>\n");
        return 2;
    }
    const char *cmd = argv[1];
    sd_reply_t r;
    if (!strcmp(cmd, "status")) {
        sd_status_t s;
        if (send_req(SD_CTL_NAME, SD_MSG_GET_STATUS, 0, 0, 0, &s, sizeof s)) return 1;
        print_status(&s);
        return 0;
    }
    if (!strcmp(cmd, "wait-state") && argc == 4) {
        uint64_t end = sd_now_ms() + (uint64_t)atoi(argv[3]);
        do {
            sd_status_t s;
            if (send_req(SD_CTL_NAME, SD_MSG_GET_STATUS, 0, 0, 0, &s, sizeof s) == 0
                && !strcmp(sd_state_name((sd_state_t)s.state), argv[2])) {
                printf("reached=%s\n", argv[2]);
                return 0;
            }
            usleep(100000);
        } while (sd_now_ms() < end);
        printf("timeout_waiting_for=%s\n", argv[2]);
        return 1;
    }
    if (!strcmp(cmd, "events")) {
        static sd_events_reply_t e;
        uint32_t since = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 0;
        for (;;) {
            if (send_req(SD_CTL_NAME, SD_MSG_GET_EVENTS, 0, 0, since, &e, sizeof e)) return 1;
            char line[640];
            for (uint32_t i = 0; i < e.count; i++) {
                if (sd_event_json(&e.ev[i], line, sizeof line) > 0) puts(line);
                since = e.ev[i].id;
            }
            if (e.count < SD_EVENTS_MAX) break;
        }
        return 0;
    }
    if (!strcmp(cmd, "dose") && argc == 4) {
        int32_t rate = (int32_t)(atof(argv[2]) * 1000.0 + 0.5), vtbi = (int32_t)(atof(argv[3]) * 1000.0 + 0.5);
        if (send_req(SD_CTL_NAME, SD_MSG_DOSE_START, rate, vtbi, 0, &r, sizeof r)) return 1;
        return print_reply(&r);
    }
    if (!strcmp(cmd, "stop")) { if (send_req(SD_CTL_NAME, SD_MSG_DOSE_STOP, 0, 0, 0, &r, sizeof r)) return 1; return print_reply(&r); }
    if (!strcmp(cmd, "ack"))  { if (send_req(SD_CTL_NAME, SD_MSG_OP_ACK, 0, 0, 0, &r, sizeof r)) return 1; return print_reply(&r); }
    if (!strcmp(cmd, "sup")) {
        sd_sup_status_t s;
        if (send_req(SD_SUP_NAME, SD_MSG_SUP_GET_STATUS, 0, 0, 0, &s, sizeof s)) return 1;
        printf("sensor_pid=%d\nctl_pid=%d\nsensor_alive=%u\nctl_alive=%u\nlatched=%u\nrestart_pending=%u\n",
               s.sensor_pid, s.ctl_pid, s.sensor_alive, s.ctl_alive, s.latched, s.restart_pending);
        printf("sensor_restarts=%u\nctl_restarts=%u\nsensor_failures=%u\nfailures_in_window=%u/%u\nwindow_ms=%u\nlast_backoff_ms=%u\nhang_detections=%u\nlast_action=%s\n",
               s.sensor_restarts, s.ctl_restarts, s.sensor_failures, s.failures_in_window, s.max_restarts,
               s.window_ms, s.last_backoff_ms, s.hang_detections, s.last_action);
        return 0;
    }
    uint16_t st = 0;
    if (!strcmp(cmd, "kill-sensor")) st = SD_MSG_SUP_KILL_SENSOR;
    else if (!strcmp(cmd, "kill-ctl")) st = SD_MSG_SUP_KILL_CTL;
    else if (!strcmp(cmd, "reset-latch")) st = SD_MSG_SUP_RESET_LATCH;
    if (st) { if (send_req(SD_SUP_NAME, st, 0, 0, 0, &r, sizeof r)) return 1; return print_reply(&r); }
    if (!strcmp(cmd, "pulse") && argc == 3) {     /* test only: send a pulse as a non-supervisor process */
        int coid = name_open(SD_CTL_NAME, 0);
        if (coid == -1) { printf("error=cannot_connect\n"); return 1; }
        int rc = MsgSendPulse(coid, -1, atoi(argv[2]), 0);
        name_close(coid);
        printf("pulse_sent=%d rc=%d\n", atoi(argv[2]), rc);
        return rc == -1;
    }
    if (!strcmp(cmd, "fault") && argc == 3) {
        int fd = open(SD_DEV_PATH, O_WRONLY);
        if (fd < 0) { printf("error=%s\n", strerror(errno)); return 1; }
        char buf[64];
        int n = snprintf(buf, sizeof buf, "fault %s\n", argv[2]);
        if (n < 0 || n >= (int)sizeof buf) { printf("error=name_too_long\n"); close(fd); return 1; }
        uint64_t t = 1000000000ULL;
        TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY, NULL, &t, NULL);
        ssize_t w = write(fd, buf, (size_t)n);
        int err = errno;
        close(fd);
        if (w != n) { printf("error=%s\n", strerror(err)); return 1; }
        printf("fault=%s\n", argv[2]);
        return 0;
    }
    fprintf(stderr, "unknown command\n");
    return 2;
}
