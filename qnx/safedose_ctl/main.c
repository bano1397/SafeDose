/*
 * SafeDose safedose_ctl - the safety controller.
 * Engineering simulation only. NOT a medical device.
 *
 * Thread "control" (SCHED_FIFO, 10 Hz timer pulse on a private channel):
 *     devctl(GET_SAMPLE) with a kernel TimerTimeout -> validate -> state machine
 *     -> devctl(SET_TARGET) so the simulated line flow follows the pump.
 * Thread "server" (name_attach "safedose_ctl"):
 *     operator / gateway requests (dose start/stop, ack, status, events) and
 *     supervisor pulses (sensor down / up / unavailable / latch cleared).
 * The state machine (sd_state.c) is shared under a priority-inheritance mutex.
 * Every decision is appended to the audit log as one JSON line.
 */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <devctl.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <sys/stat.h>

#include "../common/sd_types.h"
#include "../common/sd_ipc.h"
#include "../common/sd_util.h"
#include "../common/sd_log.h"
#include "../common/sd_state.h"
#include "../common/sd_validate.h"
#include "../common/sd_events.h"

#define TICK_NS          100000000L   /* 10 Hz control loop */
#define SENSOR_TMO_NS    200000000ULL /* SR-8: a sensor reply later than this counts as I/O failure */
#define OVERRUN_MS       150          /* a cycle starting this late counts as an overrun */
#define PRIO_WATCHDOG    21
#define PRIO_CONTROL     20
#define WATCHDOG_MS      300          /* control cycle not finished for this long -> sensor I/O failure */
#define PRIO_SERVER      15

static pthread_mutex_t g_mx;
static sd_ctl_t   g_ctl;
static sd_vctx_t  g_vctx;
static sd_ering_t g_ring;
static int        g_logfd = -1;
static uint64_t   g_started_ms;
static uint32_t   g_cycles, g_overruns;
static int        g_sensor_link;
static int        g_reset_link;          /* set by the server thread on SENSOR_UP */
static sd_vresult_t g_last_v = SD_V_IO;
static sd_sample_t  g_last_s;
static uint64_t   g_cycle_done_ms;       /* end of the last completed control cycle */
static uint32_t   g_watchdog_trips;
static volatile int g_orphaned;
static volatile sig_atomic_t g_stop;

static void on_sig(int s) { (void)s; g_stop = 1; }

/* Called with g_mx held (all sd_ctl_* calls are made under the lock). */
static void emit_cb(void *user, const sd_event_t *ev)
{
    (void)user;
    (void)sd_ering_push(&g_ring, ev);   /* the logger thread writes it to the file, outside this lock */
    if (ev->type == SD_EV_STATE_CHANGE)
        SD_LOGW("ctl: %s -> %s (%s, SR-%u)", sd_state_name((sd_state_t)ev->state_from),
                sd_state_name((sd_state_t)ev->state_to), sd_reason_name((sd_reason_t)ev->reason),
                (unsigned)ev->rule);
}

static int set_prio(int prio)
{
    struct sched_param sp = { .sched_priority = prio };
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
}

/* devctl with a kernel timeout on the send and reply phases. */
static int devctl_tmo(int fd, int cmd, void *data, size_t n, uint64_t tmo_ns)
{
    uint64_t t = tmo_ns;
    TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY, NULL, &t, NULL);
    return devctl(fd, cmd, data, n, NULL);
}

static void *control_thread(void *arg)
{
    (void)arg;
    set_prio(PRIO_CONTROL);
    int chid = ChannelCreate(_NTO_CHF_PRIVATE);
    int coid = ConnectAttach(0, 0, chid, _NTO_SIDE_CHANNEL, 0);
    struct sigevent ev;
    SIGEV_PULSE_INIT(&ev, coid, PRIO_CONTROL, SD_PULSE_TICK, 0);
    timer_t tid;
    timer_create(CLOCK_MONOTONIC, &ev, &tid);
    struct itimerspec its = { .it_value = { 0, TICK_NS }, .it_interval = { 0, TICK_NS } };
    timer_settime(tid, 0, &its, NULL);

    int fd = -1;
    uint64_t prev_start = 0;
    struct _pulse p;

    while (!g_stop) {
        if (MsgReceivePulse(chid, &p, sizeof p, NULL) == -1) {
            if (errno == EINTR) continue;
            break;
        }
        uint64_t start = sd_now_ms();
        if (prev_start && start - prev_start > OVERRUN_MS)
            g_overruns++;
        prev_start = start;
        g_cycles++;

        pthread_mutex_lock(&g_mx);
        int reset = g_reset_link;
        g_reset_link = 0;
        pthread_mutex_unlock(&g_mx);
        if (reset && fd >= 0) { close(fd); fd = -1; }

        if (fd < 0) {
            fd = open(SD_DEV_PATH, O_RDWR);
            if (fd >= 0) {
                pthread_mutex_lock(&g_mx);
                sd_vctx_reset(&g_vctx);       /* a restarted driver starts its seq again */
                pthread_mutex_unlock(&g_mx);
            }
        }

        sd_sample_t s;
        memset(&s, 0, sizeof s);
        int rc = (fd >= 0) ? devctl_tmo(fd, DCMD_SD_GET_SAMPLE, &s, sizeof s, SENSOR_TMO_NS) : ENOENT;
        uint64_t now = sd_now_ms();

        pthread_mutex_lock(&g_mx);
        sd_vresult_t v;
        if (rc == EOK) {
            v = sd_validate(&g_ctl.cfg, &g_vctx, &s, sizeof s, now);
            g_sensor_link = 1;
            g_last_s = s;
        } else {
            v = SD_V_IO;
            g_sensor_link = 0;
        }
        g_last_v = v;
        sd_ctl_on_sample(&g_ctl, v, rc == EOK ? &s : NULL, now);
        int32_t target = sd_ctl_pump_rate(&g_ctl);
        g_cycle_done_ms = sd_now_ms();
        pthread_mutex_unlock(&g_mx);

        if (rc != EOK && fd >= 0) {
            /* EBADF/ESRCH/ETIMEDOUT etc.: drop the connection, reopen next cycle */
            close(fd);
            fd = -1;
        }
        if (fd >= 0) {   /* every cycle: the sensor drops the pump target if refreshes stop (lease) */
            (void)devctl_tmo(fd, DCMD_SD_SET_TARGET, &target, sizeof target, SENSOR_TMO_NS);
        }
    }
    timer_delete(tid);
    if (fd >= 0) close(fd);
    return NULL;
}

/*
 * Watchdog thread. A hung resource manager can keep the control thread
 * REPLY-blocked even past its TimerTimeout: the driver's channel is created
 * with _NTO_CHF_UNBLOCK, and a hung driver never answers the unblock pulse.
 * So the control thread cannot be trusted to notice its own stall. This
 * higher-priority thread checks that control cycles keep completing and, if
 * not, feeds the state machine an I/O failure itself (SR-8), which stops the pump.
 */
static void *watchdog_thread(void *arg)
{
    (void)arg;
    set_prio(PRIO_WATCHDOG);
    struct timespec ts = { 0, TICK_NS };
    int tripped = 0;
    pid_t ppid0 = getppid();
    while (!g_stop) {
        nanosleep(&ts, NULL);
        uint64_t now = sd_now_ms();
        if (ppid0 > 1 && kill(ppid0, 0) == -1 && errno == ESRCH) {   /* getppid() is not updated on QNX */
            /* Supervisor died (review finding): an unsupervised controller must not keep
               dosing, and it would ignore a new supervisor's pulses. Stop the pump and exit. */
            pthread_mutex_lock(&g_mx);
            sd_ctl_on_sensor_unavailable(&g_ctl, now);
            pthread_mutex_unlock(&g_mx);
            SD_LOGE("ctl: supervisor gone (orphaned); pump stopped, exiting");
            g_orphaned = 1;
            kill(getpid(), SIGTERM);
            return NULL;
        }
        pthread_mutex_lock(&g_mx);
        now = sd_now_ms();   /* read under the lock: the control thread may have just set g_cycle_done_ms */
        if (g_cycle_done_ms && now > g_cycle_done_ms && now - g_cycle_done_ms > WATCHDOG_MS) {
            if (!tripped) {
                g_watchdog_trips++;
                SD_LOGE("ctl: watchdog: control cycle stalled (sensor call blocked)");
            }
            tripped = 1;
            g_sensor_link = 0;
            g_last_v = SD_V_IO;
            sd_ctl_on_sample(&g_ctl, SD_V_IO, NULL, now);
        } else {
            tripped = 0;
        }
        pthread_mutex_unlock(&g_mx);
    }
    return NULL;
}

/*
 * Logger thread (lowest priority). Drains the event ring to the append-only
 * audit file outside g_mx, so a slow filesystem cannot delay the control or
 * watchdog threads (review finding 7). Rotates events.log -> events.log.1.
 */
static uint32_t g_logged_id, g_log_lost, g_log_errors;
static void log_drain(void)
{
    static sd_event_t buf[64];
    for (;;) {
        pthread_mutex_lock(&g_mx);
        uint32_t n = sd_ering_since(&g_ring, g_logged_id, buf, 64);
        pthread_mutex_unlock(&g_mx);
        if (n == 0) return;
        if (buf[0].id > g_logged_id + 1)
            g_log_lost += buf[0].id - g_logged_id - 1;
        for (uint32_t i = 0; i < n; i++) {
            char line[640];
            int len = sd_event_json(&buf[i], line, sizeof line - 1);
            if (len > 0 && g_logfd >= 0) {
                line[len++] = '\n';
                if (write(g_logfd, line, (size_t)len) != len) g_log_errors++;
            } else {
                g_log_errors++;
            }
            g_logged_id = buf[i].id;
        }
        struct stat sb;
        if (g_logfd >= 0 && fstat(g_logfd, &sb) == 0 && sb.st_size > SD_LOG_ROTATE_BYTES) {
            close(g_logfd);
            rename(SD_EVENT_LOG ".2", SD_EVENT_LOG ".3");     /* keep three previous files; oldest beyond that is dropped */
            rename(SD_EVENT_LOG ".1", SD_EVENT_LOG ".2");
            rename(SD_EVENT_LOG, SD_EVENT_LOG ".1");
            g_logfd = open(SD_EVENT_LOG, O_WRONLY | O_CREAT | O_APPEND, 0644);
        }
        if (n < 64) return;
    }
}

static void *logger_thread(void *arg)
{
    (void)arg;
    set_prio(10);
    struct timespec ts = { 0, 50000000L };
    while (!g_stop) {
        nanosleep(&ts, NULL);
        log_drain();
    }
    return NULL;
}

static void fill_status(sd_status_t *st)
{
    memset(st, 0, sizeof *st);
    st->state = (uint8_t)g_ctl.state;
    st->sensor_down = (uint8_t)g_ctl.sensor_down;
    st->latched = (uint8_t)g_ctl.latched;
    st->infusing = (uint8_t)g_ctl.infusing;
    st->sensor_link = (uint8_t)g_sensor_link;
    st->last_vresult = (uint8_t)g_last_v;
    st->last_reason = (uint16_t)g_ctl.last_reason;
    st->last_rule = g_ctl.last_rule;
    st->valid_run = g_ctl.valid_run;
    st->validation_target = g_ctl.cfg.validation_samples;
    st->last_seq = g_last_s.seq;
    st->last_flow_milli = g_last_s.flow_milli;
    st->last_flow2_milli = g_last_s.flow2_milli;
    st->last_flags = g_last_s.flags;
    st->pump_rate_milli = sd_ctl_pump_rate(&g_ctl);
    st->rate_milli = g_ctl.rate_milli;
    st->vtbi_milli = g_ctl.vtbi_milli;
    st->delivered_nl = g_ctl.delivered_nl;
    st->now_ms = sd_now_ms();
    st->last_valid_ms = g_ctl.last_valid_ms;
    st->started_ms = g_started_ms;
    st->samples_total = g_ctl.samples_total;
    memcpy(st->samples_rejected, g_ctl.samples_rejected, sizeof st->samples_rejected);
    st->doses_accepted = g_ctl.doses_accepted;
    st->doses_rejected = g_ctl.doses_rejected;
    st->last_event_id = sd_ering_last_id(&g_ring);
    st->cycles = g_cycles;
    st->overruns = g_overruns;
    st->watchdog_trips = g_watchdog_trips;
    st->log_lost = g_log_lost;
    st->log_errors = g_log_errors;
    st->pid = (int32_t)getpid();
}

static void handle_pulse(const struct _pulse *p, name_attach_t *att)
{
    uint64_t now = sd_now_ms();
    switch (p->code) {
    case _PULSE_CODE_DISCONNECT:
        ConnectDetach(p->scoid);
        return;
    case _PULSE_CODE_UNBLOCK:
    case _PULSE_CODE_THREADDEATH:
        return;
    default:
        break;
    }
    (void)att;
    /* review fix: only the parent supervisor may send safety pulses */
    struct _client_info *ci = NULL;
    if (ConnectClientInfoExt(p->scoid, &ci, 0) == -1 || !ci || ci->pid != getppid()) {
        if (ci) ClientInfoExtFree(&ci);
        SD_LOGW("ctl: ignored pulse %d from a process that is not the supervisor", p->code);
        return;
    }
    ClientInfoExtFree(&ci);
    pthread_mutex_lock(&g_mx);
    switch (p->code) {
    case SD_PULSE_SENSOR_DOWN:        sd_ctl_on_sensor_down(&g_ctl, now); g_reset_link = 1; break;
    case SD_PULSE_SENSOR_UP:          sd_ctl_on_sensor_up(&g_ctl, now);   g_reset_link = 1; break;
    case SD_PULSE_SENSOR_UNAVAILABLE: sd_ctl_on_sensor_unavailable(&g_ctl, now); break;
    case SD_PULSE_LATCH_CLEARED:      sd_ctl_on_latch_cleared(&g_ctl, now); break;
    default: break;
    }
    pthread_mutex_unlock(&g_mx);
}

/* SR-19 (review finding, KNOWN_LIMITATIONS #9): any local process can connect to our name,
   so commands that change therapy are only accepted from root (the gateway and sd_cli run as root).
   Stopping a dose and reading status stay open to everyone: they cannot make the system less safe. */
static int sender_is_root(int scoid)
{
    struct _client_info *ci = NULL;
    int ok = ConnectClientInfoExt(scoid, &ci, 0) != -1 && ci && ci->cred.euid == 0;
    if (ci) ClientInfoExtFree(&ci);
    return ok;
}

static void *server_thread(void *arg)
{
    name_attach_t *att = arg;
    set_prio(PRIO_SERVER);
    union {
        uint16_t type;
        struct _pulse pulse;
        sd_req_t req;
        char raw[256];
    } m;
    static sd_status_t st;
    static sd_events_reply_t er;

    while (!g_stop) {
        struct _msg_info info;
        int rcvid = MsgReceive(att->chid, &m, sizeof m, &info);
        if (rcvid == -1) {
            if (errno == EINTR) continue;
            break;
        }
        if (rcvid == 0) { handle_pulse(&m.pulse, att); continue; }

        if (m.type == _IO_CONNECT) { MsgReply(rcvid, EOK, NULL, 0); continue; }
        if (m.type < SD_MSG_DOSE_START || m.type >= SD_MSG__END
            || info.msglen < (ssize_t)sizeof(sd_req_t) || m.req.version != SD_PROTO_VERSION) {
            MsgError(rcvid, m.type > _IO_MAX ? EINVAL : ENOSYS);
            continue;
        }
        uint64_t now = sd_now_ms();
        sd_reply_t r = { 0, SD_R_OK };
        if ((m.req.type == SD_MSG_DOSE_START || m.req.type == SD_MSG_OP_ACK) && !sender_is_root(info.scoid)) {
            SD_LOGW("ctl: refused request %d from non-root pid %d (SR-19)", m.req.type, (int)info.pid);
            r.reason = SD_R_NOT_AUTHORIZED;
            r.result = (int32_t)r.reason;
            MsgReply(rcvid, EOK, &r, sizeof r);
            continue;
        }
        pthread_mutex_lock(&g_mx);
        switch (m.req.type) {
        case SD_MSG_DOSE_START: r.reason = sd_ctl_dose_start(&g_ctl, m.req.a, m.req.b, now); break;
        case SD_MSG_DOSE_STOP:  r.reason = sd_ctl_dose_stop(&g_ctl, now); break;
        case SD_MSG_OP_ACK:     r.reason = sd_ctl_ack(&g_ctl, now); break;
        case SD_MSG_GET_STATUS:
            fill_status(&st);
            pthread_mutex_unlock(&g_mx);
            MsgReply(rcvid, EOK, &st, sizeof st);
            continue;
        case SD_MSG_GET_EVENTS:
            memset(&er, 0, sizeof er);
            er.count = sd_ering_since(&g_ring, m.req.since, er.ev, SD_EVENTS_MAX);
            er.last_id = sd_ering_last_id(&g_ring);
            pthread_mutex_unlock(&g_mx);
            MsgReply(rcvid, EOK, &er, sizeof er);
            continue;
        default:
            r.reason = SD_R_BAD_REQUEST;
            break;
        }
        pthread_mutex_unlock(&g_mx);
        r.result = (r.reason == SD_R_OK) ? 0 : (int32_t)r.reason;
        MsgReply(rcvid, EOK, &r, sizeof r);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    sd_log_init("safedose_ctl");

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_sig;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    pthread_mutexattr_t ma;
    pthread_mutexattr_init(&ma);
    pthread_mutexattr_setprotocol(&ma, PTHREAD_PRIO_INHERIT);
    pthread_mutex_init(&g_mx, &ma);

    mkdir(SD_RUN_DIR, 0755);
    g_logfd = open(SD_EVENT_LOG, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (g_logfd < 0)
        SD_LOGE("ctl: cannot open %s: %s (audit log in memory only)", SD_EVENT_LOG, strerror(errno));

    name_attach_t *att = name_attach(NULL, SD_CTL_NAME, 0);
    if (!att) { SD_LOGE("ctl: name_attach %s: %s", SD_CTL_NAME, strerror(errno)); return 1; }

    sd_config_t cfg;
    sd_config_default(&cfg);
    g_started_ms = sd_now_ms();
    sd_ering_init(&g_ring, 1);
    sd_vctx_reset(&g_vctx);

    pthread_mutex_lock(&g_mx);
    sd_ctl_init(&g_ctl, &cfg, emit_cb, NULL);
    sd_ctl_start(&g_ctl, g_started_ms);        /* SR-12: always start in SAFE_HOLD */
    pthread_mutex_unlock(&g_mx);

    /* workers inherit a mask that blocks SIGTERM/SIGINT, so main's pause() gets them */
    sigset_t ss, old;
    sigemptyset(&ss);
    sigaddset(&ss, SIGTERM);
    sigaddset(&ss, SIGINT);
    pthread_sigmask(SIG_BLOCK, &ss, &old);
    pthread_t th_ctl, th_srv, th_wd, th_log;
    pthread_create(&th_srv, NULL, server_thread, att);
    pthread_create(&th_ctl, NULL, control_thread, NULL);
    pthread_create(&th_wd, NULL, watchdog_thread, NULL);
    pthread_create(&th_log, NULL, logger_thread, NULL);
    pthread_sigmask(SIG_SETMASK, &old, NULL);
    SD_LOGI("ctl: running (pid %d)", (int)getpid());

    while (!g_stop)
        pause();

    pthread_mutex_lock(&g_mx);
    sd_ctl_shutdown(&g_ctl, sd_now_ms());
    pthread_mutex_unlock(&g_mx);
    pthread_join(th_log, NULL);                /* logger exits on g_stop; then flush once (review fix: no race) */
    log_drain();                               /* flush the SHUTDOWN event */
    SD_LOGI("ctl: shutdown, pump stopped");
    name_detach(att, 0);
    if (g_logfd >= 0) close(g_logfd);
    return 0;
}
