/*
 * SafeDose flowsensor - simulated redundant flow sensor as a QNX resource manager.
 * Engineering simulation only. NOT a medical device.
 *
 *   /dev/flow0  read()   -> one text line with the latest sample
 *               write()  -> "fault <name>" | "clear" | "target <mL/h>"
 *               devctl() -> DCMD_SD_GET_SAMPLE / SET_FAULT / PING / SET_TARGET
 *
 * A 10 Hz timer pulse generates a new sample. Fault modes corrupt the sample
 * the way a failing sensor or driver would; SD_FAULT_HANG stops replying.
 */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <sys/stat.h>

#include "../common/sd_types.h"
#include "../common/sd_crc16.h"
#include "../common/sd_ipc.h"
#include "../common/sd_util.h"
#include "../common/sd_log.h"

#define TICK_NS        100000000L   /* 10 Hz */
#define RAMP_MILLI     10000        /* line flow follows pump target by 10 mL/h per sample */
#define WRITE_MAX      128

static volatile sig_atomic_t g_stop;
static sd_fault_t g_fault = SD_FAULT_NONE;
static int32_t g_target_milli;
static uint64_t g_target_ms;      /* when the controller last refreshed the pump target */
#define TARGET_LEASE_MS 300           /* no refresh for this long -> pump target falls to 0 (controller dead or stalled) */
static int32_t g_line_milli;
static sd_sample_t g_sample;
static uint32_t g_seq;
static uint32_t g_noise = 12345u;
static uint32_t g_spike_toggle;
static uint32_t g_held;            /* requests deliberately left unanswered while hung */

static void on_sig(int s) { (void)s; g_stop = 1; }

static int32_t noise_milli(void)
{
    g_noise = g_noise * 1103515245u + 12345u;
    return (int32_t)((g_noise >> 16) % 401u) - 200;      /* +-0.2 mL/h */
}

static void make_sample(void)
{
    /* lease first: it must hold in every fault mode, including a frozen sensor (review finding) */
    if (g_target_milli && sd_now_ms() - g_target_ms > TARGET_LEASE_MS)
        g_target_milli = 0;
    if (g_fault == SD_FAULT_STALE)
        return;                                           /* frozen: same seq, aging timestamp */

    if (g_line_milli < g_target_milli)
        g_line_milli = (g_target_milli - g_line_milli > RAMP_MILLI) ? g_line_milli + RAMP_MILLI : g_target_milli;
    else if (g_line_milli > g_target_milli)
        g_line_milli = (g_line_milli - g_target_milli > RAMP_MILLI) ? g_line_milli - RAMP_MILLI : g_target_milli;

    sd_sample_t s;
    memset(&s, 0, sizeof s);
    s.seq = ++g_seq;
    s.t_ms = sd_now_ms();
    int32_t a = g_line_milli + (g_line_milli ? noise_milli() : 0);
    if (a < 0) a = 0;
    s.flow_milli = a;
    s.flow2_milli = a + (g_line_milli ? noise_milli() / 2 : 0);
    if (s.flow2_milli < 0) s.flow2_milli = 0;

    switch (g_fault) {
    case SD_FAULT_RANGE:    s.flow_milli = 1500000; s.flow2_milli = 1500000; break;
    case SD_FAULT_SPIKE:    g_spike_toggle ^= 1u;
                            if (g_spike_toggle) { s.flow_milli += 120000; s.flow2_milli += 120000; }
                            break;
    case SD_FAULT_FLAG:     s.flags |= SD_FLAG_OCCLUSION; break;
    case SD_FAULT_DISAGREE: s.flow2_milli = (int32_t)((int64_t)s.flow_milli * 14 / 10) + 10000; break;
    default: break;
    }
    sd_sample_seal(&s);
    if (g_fault == SD_FAULT_CORRUPT)
        s.crc ^= 0xFFFFu;
    g_sample = s;
}

static int set_fault(int32_t f)
{
    if (f < 0 || f >= SD_FAULT__COUNT)
        return EINVAL;
    if ((sd_fault_t)f != g_fault)
        SD_LOGW("flowsensor: fault %s -> %s", sd_fault_name(g_fault), sd_fault_name((sd_fault_t)f));
    g_fault = (sd_fault_t)f;
    return EOK;
}

static int set_target(int32_t t)
{
    if (t < 0 || t > 999900)
        return EINVAL;
    g_target_milli = t;
    g_target_ms = sd_now_ms();
    return EOK;
}

static pid_t g_ppid;
static int tick_pulse(message_context_t *ctp, int code, unsigned flags, void *handle)
{
    (void)ctp; (void)code; (void)flags; (void)handle;
    /* supervisor died: leave so a new one can start cleanly. On QNX getppid() does not change
       when the parent dies (found in FI-20), so probe the original parent directly. */
    if (g_ppid > 1 && kill(g_ppid, 0) == -1 && errno == ESRCH) {
        SD_LOGE("flowsensor: parent gone (orphaned), exiting");
        g_stop = 1;
    }
    make_sample();
    return 0;
}

static int io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb)
{
    static char line[192];
    int st = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (st != EOK)
        return st;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;
    if (g_fault == SD_FAULT_HANG) { g_held++; return _RESMGR_NOREPLY; }

    int len = snprintf(line, sizeof line,
        "seq=%u t_ms=%llu flow_a=%d.%03d flow_b=%d.%03d flags=0x%x fault=%s target=%d.%03d\n",
        (unsigned)g_sample.seq, (unsigned long long)g_sample.t_ms,
        (int)(g_sample.flow_milli / 1000), (int)abs(g_sample.flow_milli % 1000),
        (int)(g_sample.flow2_milli / 1000), (int)abs(g_sample.flow2_milli % 1000),
        (unsigned)g_sample.flags, sd_fault_name(g_fault),
        (int)(g_target_milli / 1000), (int)(g_target_milli % 1000));
    if (len < 0) len = 0;
    if (len >= (int)sizeof line) len = (int)sizeof line - 1;

    off_t off = ocb->offset;
    size_t n = 0;
    if (off < len) {
        n = (size_t)(len - off);
        size_t want = _IO_READ_GET_NBYTES(msg);
        if (n > want) n = want;
    }
    ocb->offset += (off_t)n;
    _IO_SET_READ_NBYTES(ctp, n);
    if (n == 0)
        return _RESMGR_NPARTS(0);
    SETIOV(ctp->iov, line + off, n);
    return _RESMGR_NPARTS(1);
}

static int io_write(resmgr_context_t *ctp, io_write_t *msg, RESMGR_OCB_T *ocb)
{
    int st = iofunc_write_verify(ctp, msg, ocb, NULL);
    if (st != EOK)
        return st;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;
    size_t n = _IO_WRITE_GET_NBYTES(msg);
    if (n > WRITE_MAX)
        return E2BIG;
    char buf[WRITE_MAX + 1];
    if (n && resmgr_msgget(ctp, buf, n, sizeof(msg->i)) != (ssize_t)n)
        return EIO;
    buf[n] = '\0';
    while (n && (buf[n - 1] == '\n' || buf[n - 1] == '\r' || buf[n - 1] == ' '))
        buf[--n] = '\0';

    int rc = EINVAL;
    if (strncmp(buf, "fault ", 6) == 0) {
        sd_fault_t f;
        if (sd_fault_parse(buf + 6, &f) == 0)
            rc = set_fault(f);
    } else if (strcmp(buf, "clear") == 0) {
        rc = set_fault(SD_FAULT_NONE);
    } else if (strncmp(buf, "target ", 7) == 0) {
        char *end = NULL;
        errno = 0;
        double v = strtod(buf + 7, &end);
        if (errno == 0 && end && *end == '\0' && end != buf + 7 && v >= 0.0 && v <= 999.9)
            rc = set_target((int32_t)(v * 1000.0 + 0.5));
    }
    if (rc != EOK)
        return rc;
    _IO_SET_WRITE_NBYTES(ctp, _IO_WRITE_GET_NBYTES(msg));
    return EOK;
}

static int io_devctl(resmgr_context_t *ctp, io_devctl_t *msg, RESMGR_OCB_T *ocb)
{
    int st = iofunc_devctl_default(ctp, msg, ocb);
    if (st != (int)_RESMGR_DEFAULT)
        return st;
    void *data = _DEVCTL_DATA(msg->i);
    unsigned nbytes = msg->i.nbytes;
    unsigned cmd = (unsigned)msg->i.dcmd;
    const unsigned c_get = (unsigned)DCMD_SD_GET_SAMPLE, c_ping = (unsigned)DCMD_SD_PING;
    int32_t v;

    if (g_fault == SD_FAULT_HANG && (cmd == c_get || cmd == c_ping)) {
        g_held++;
        return _RESMGR_NOREPLY;
    }
    switch (cmd) {
    case DCMD_SD_GET_SAMPLE:
        memset(&msg->o, 0, sizeof msg->o);
        memcpy(data, &g_sample, sizeof g_sample);
        msg->o.nbytes = sizeof g_sample;
        return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o + sizeof g_sample);
    case DCMD_SD_PING:
        memset(&msg->o, 0, sizeof msg->o);
        return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o);
    case DCMD_SD_SET_FAULT:
    case DCMD_SD_SET_TARGET:
        if (nbytes < sizeof v)
            return EINVAL;
        memcpy(&v, data, sizeof v);
        st = (cmd == (unsigned)DCMD_SD_SET_FAULT) ? set_fault(v) : set_target(v);
        if (st != EOK)
            return st;
        memset(&msg->o, 0, sizeof msg->o);
        return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o);
    default:
        return ENOSYS;
    }
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    sd_log_init("flowsensor");
    g_ppid = getppid();

    struct stat sb;
    if (stat(SD_DEV_PATH, &sb) == 0) {
        SD_LOGE("flowsensor: %s already exists (another instance running?)", SD_DEV_PATH);
        return 2;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_sig;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    dispatch_t *dpp = dispatch_create();
    if (!dpp) { SD_LOGE("flowsensor: dispatch_create: %s", strerror(errno)); return 1; }

    resmgr_attr_t rattr;
    memset(&rattr, 0, sizeof rattr);
    rattr.nparts_max = 1;
    rattr.msg_max_size = 2048;

    static resmgr_connect_funcs_t cfuncs;
    static resmgr_io_funcs_t iofuncs;
    static iofunc_attr_t attr;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &cfuncs, _RESMGR_IO_NFUNCS, &iofuncs);
    iofuncs.read = io_read;
    iofuncs.write = io_write;
    iofuncs.devctl = io_devctl;
    iofunc_attr_init(&attr, S_IFCHR | 0600, NULL, NULL);   /* review fix: root-only device */

    if (resmgr_attach(dpp, &rattr, SD_DEV_PATH, _FTYPE_ANY, 0, &cfuncs, &iofuncs, &attr) == -1) {
        SD_LOGE("flowsensor: resmgr_attach %s: %s", SD_DEV_PATH, strerror(errno));
        return 1;
    }

    int code = pulse_attach(dpp, MSG_FLAG_ALLOC_PULSE, 0, tick_pulse, NULL);
    int coid = message_connect(dpp, MSG_FLAG_SIDE_CHANNEL);
    if (code == -1 || coid == -1) { SD_LOGE("flowsensor: pulse setup: %s", strerror(errno)); return 1; }

    struct sigevent ev;
    SIGEV_PULSE_INIT(&ev, coid, SIGEV_PULSE_PRIO_INHERIT, code, 0);
    timer_t tid;
    if (timer_create(CLOCK_MONOTONIC, &ev, &tid) == -1) { SD_LOGE("flowsensor: timer_create: %s", strerror(errno)); return 1; }
    struct itimerspec its = { .it_value = { 0, TICK_NS }, .it_interval = { 0, TICK_NS } };
    timer_settime(tid, 0, &its, NULL);

    make_sample();
    dispatch_context_t *ctp = dispatch_context_alloc(dpp);
    SD_LOGI("flowsensor: %s ready (pid %d)", SD_DEV_PATH, (int)getpid());
    while (!g_stop) {
        dispatch_context_t *c = dispatch_block(ctp);
        if (!c) {
            if (errno == EINTR) continue;
            SD_LOGE("flowsensor: dispatch_block: %s", strerror(errno));
            break;
        }
        ctp = c;
        dispatch_handler(ctp);
    }
    SD_LOGI("flowsensor: stopping (held=%u)", (unsigned)g_held);
    timer_delete(tid);
    return 0;
}
