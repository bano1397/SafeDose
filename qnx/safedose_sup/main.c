/*
 * SafeDose safedose_sup - supervisor.
 * Engineering simulation only. NOT a medical device.
 *
 * Starts flowsensor and safedose_ctl, watches them, and restarts them under a
 * bounded policy (SR-10): at most 3 restarts in 60 s with exponential backoff,
 * then the sensor is latched UNAVAILABLE until an operator reset.
 * Crash detection: waitpid(). Hang detection: devctl(PING) with a kernel
 * timeout every second; a hung driver is killed and handled like a crash.
 * The controller is told about every sensor event by pulse, and it - not the
 * supervisor - decides that therapy may continue ("restart is not recovery").
 */
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <pthread.h>
#include <limits.h>
#include <signal.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <devctl.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include "../common/sd_types.h"
#include "../common/sd_ipc.h"
#include "../common/sd_util.h"
#include "../common/sd_log.h"
#include "../common/sd_policy.h"

extern char **environ;

#define TICK_NS        100000000L
#define PING_EVERY_MS  1000
#define PING_TMO_NS    500000000ULL
#define DEV_WAIT_MS    3000

typedef struct {
    const char  *name;
    char         path[PATH_MAX];
    pid_t        pid;
    int          alive;
    int          pending;        /* restart scheduled */
    uint64_t     restart_at;
    uint64_t     spawned_at;
    uint32_t     restarts;
    sd_rpolicy_t rp;
} child_t;

static child_t g_sensor = { .name = "flowsensor" };
static child_t g_ctl    = { .name = "safedose_ctl" };
static int      g_ctl_coid = -1;
static int      g_ping_fd = -1;
static int      g_sensor_announced;     /* SENSOR_UP sent for the current sensor instance */
static int      g_ctl_needs_sync;       /* tell a restarted controller about sensor state */
static uint32_t g_sensor_failures, g_hangs, g_last_backoff;
static uint64_t g_last_fail_ms;
static char     g_last_action[64] = "starting";
static volatile sig_atomic_t g_stop;
static volatile int      g_ping_enabled;
static volatile int      g_ping_busy;
static volatile uint64_t g_ping_start_ms;
static volatile uint32_t g_ping_gen;      /* increments per sensor instance */

static void on_sig(int s) { (void)s; g_stop = 1; }

static void action(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void action(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_last_action, sizeof g_last_action, fmt, ap);
    va_end(ap);
    SD_LOGW("sup: %s", g_last_action);
}

static int spawn_child(child_t *c)
{
    char *argv[] = { (char *)c->name, NULL };
    pid_t pid;
    int rc = posix_spawn(&pid, c->path, NULL, NULL, argv, environ);
    if (rc != 0) {
        action("spawn %s failed: %s", c->name, strerror(rc));
        return -1;
    }
    c->pid = pid;
    c->alive = 1;
    c->pending = 0;
    c->spawned_at = sd_now_ms();
    return 0;
}

static void ctl_pulse(int code)
{
    for (int attempt = 0; attempt < 2; attempt++) {
        if (g_ctl_coid == -1)
            g_ctl_coid = name_open(SD_CTL_NAME, 0);
        if (g_ctl_coid == -1)
            return;
        if (MsgSendPulse(g_ctl_coid, -1, code, 0) == 0)
            return;
        name_close(g_ctl_coid);
        g_ctl_coid = -1;
    }
}

static void close_ping(void)
{
    if (g_ping_fd >= 0) { close(g_ping_fd); g_ping_fd = -1; }
}

static void sensor_failed(uint64_t now, const char *why)
{
    g_sensor.alive = 0;
    g_sensor_announced = 0;
    g_sensor_failures++;
    g_last_fail_ms = now;
    g_ping_enabled = 0;
    g_ping_gen++;
    ctl_pulse(SD_PULSE_SENSOR_DOWN);
    uint32_t delay = 0;
    if (sd_rp_on_failure(&g_sensor.rp, now, &delay)) {
        g_sensor.pending = 1;
        g_sensor.restart_at = now + delay;
        g_last_backoff = delay;
        action("sensor %s; restart in %u ms", why, (unsigned)delay);
    } else {
        g_sensor.pending = 0;
        int lf = open(SD_LATCH_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0600);   /* persist the latch */
        int ok = lf >= 0 && write(lf, "latched\n", 8) == 8 && fsync(lf) == 0;
        if (lf >= 0) close(lf);
        if (!ok) SD_LOGE("sup: could not persist latch to %s (latch held in memory only)", SD_LATCH_FILE);
        ctl_pulse(SD_PULSE_SENSOR_UNAVAILABLE);
        action("sensor %s; restart limit reached, LATCHED%s", why, ok ? "" : " (not persisted!)");
    }
}

static void ctl_failed(uint64_t now)
{
    g_ctl.alive = 0;
    if (g_ctl_coid != -1) { name_close(g_ctl_coid); g_ctl_coid = -1; }
    uint32_t delay = 0;
    if (sd_rp_on_failure(&g_ctl.rp, now, &delay)) {
        g_ctl.pending = 1;
        g_ctl.restart_at = now + delay;
        action("controller died; restart in %u ms (it restarts in SAFE_HOLD)", (unsigned)delay);
    } else {
        g_ctl.pending = 0;
        action("controller died; restart limit reached, system stays stopped");
    }
}

static void reap(uint64_t now)
{
    int status;
    pid_t pid;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        if (pid == g_sensor.pid && g_sensor.alive)
            { char why[32]; if (WIFSIGNALED(status)) snprintf(why, sizeof why, "crashed (signal %d)", WTERMSIG(status)); else snprintf(why, sizeof why, "exited (status %d)", WEXITSTATUS(status)); sensor_failed(now, why); }
        else if (pid == g_ctl.pid && g_ctl.alive)
            ctl_failed(now);
    }
}

/*
 * PING runs in its own thread: a hung driver can keep the caller REPLY-blocked
 * (its channel has _NTO_CHF_UNBLOCK and it never answers the unblock pulse),
 * so the supervisor's main loop must never make that call itself. The main
 * loop only watches how long the current PING has been outstanding.
 */

static void *ping_thread(void *arg)
{
    (void)arg;
    uint32_t gen = 0;
    while (!g_stop) {
        usleep(PING_EVERY_MS * 1000);
        if (!g_ping_enabled || gen != g_ping_gen) {
            close_ping();
            gen = g_ping_gen;
            if (!g_ping_enabled) continue;
        }
        g_ping_start_ms = sd_now_ms();       /* review fix: open() can block on a hung driver too */
        __atomic_store_n(&g_ping_busy, 1, __ATOMIC_RELEASE);
        if (g_ping_fd < 0)
            g_ping_fd = open(SD_DEV_PATH, O_RDWR);
        if (g_ping_fd < 0) { g_ping_busy = 0; continue; }
        int rc = devctl(g_ping_fd, DCMD_SD_PING, NULL, 0, NULL);
        g_ping_busy = 0;
        if (rc != EOK)
            close_ping();
    }
    return NULL;
}

static void check_hang(uint64_t now)
{
    static uint32_t killed_gen = (uint32_t)-1;
    if (!g_sensor.alive || !g_sensor_announced || !g_ping_busy)
        return;
    if (now > g_ping_start_ms && now - g_ping_start_ms > PING_TMO_NS / 1000000ULL && killed_gen != g_ping_gen) {
        killed_gen = g_ping_gen;
        g_hangs++;
        action("sensor did not answer PING in 500 ms: hung, killing it");
        kill(g_sensor.pid, SIGKILL);       /* reap() turns the death into a failure */
    }
}

static void tick(void)
{
    uint64_t now = sd_now_ms();
    reap(now);

    if (!g_sensor.alive && g_sensor.pending && now >= g_sensor.restart_at && !g_sensor.rp.latched) {
        if (spawn_child(&g_sensor) == 0) {
            g_sensor.restarts++;
            action("sensor restarted (pid %d)", (int)g_sensor.pid);
        }
    }
    /* SENSOR_UP is sent only once the new instance has registered /dev/flow0 */
    if (g_sensor.alive && !g_sensor_announced) {
        struct stat sb;
        if (stat(SD_DEV_PATH, &sb) == 0) {
            g_sensor_announced = 1;
            g_ping_gen++;
            g_ping_enabled = 1;
            ctl_pulse(SD_PULSE_SENSOR_UP);
        } else if (now > g_sensor.spawned_at && now - g_sensor.spawned_at > DEV_WAIT_MS) {
            kill(g_sensor.pid, SIGKILL);
        }
    }

    if (!g_ctl.alive && g_ctl.pending && now >= g_ctl.restart_at) {
        if (spawn_child(&g_ctl) == 0) {
            g_ctl.restarts++;
            g_ctl_needs_sync = 1;
            action("controller restarted (pid %d)", (int)g_ctl.pid);
        }
    }
    if (g_ctl.alive && g_ctl_needs_sync) {
        int coid = name_open(SD_CTL_NAME, 0);
        if (coid != -1) {
            name_close(coid);
            g_ctl_needs_sync = 0;
            if (g_sensor.rp.latched)
                ctl_pulse(SD_PULSE_SENSOR_UNAVAILABLE);
            else if (!g_sensor.alive || !g_sensor_announced)
                ctl_pulse(SD_PULSE_SENSOR_DOWN);
        }
    }
    check_hang(now);
}

static void fill_status(sd_sup_status_t *st)
{
    uint64_t now = sd_now_ms();
    memset(st, 0, sizeof *st);
    st->sensor_pid = g_sensor.alive ? g_sensor.pid : 0;
    st->ctl_pid = g_ctl.alive ? g_ctl.pid : 0;
    st->sensor_restarts = g_sensor.restarts;
    st->ctl_restarts = g_ctl.restarts;
    st->sensor_failures = g_sensor_failures;
    st->failures_in_window = sd_rp_failures_in_window(&g_sensor.rp, now);
    st->max_restarts = g_sensor.rp.max_restarts;
    st->window_ms = g_sensor.rp.window_ms;
    st->last_backoff_ms = g_last_backoff;
    st->latched = (uint8_t)g_sensor.rp.latched;
    st->sensor_alive = (uint8_t)g_sensor.alive;
    st->ctl_alive = (uint8_t)g_ctl.alive;
    st->restart_pending = (uint8_t)g_sensor.pending;
    st->hang_detections = g_hangs;
    st->last_fail_ms = g_last_fail_ms;
    st->now_ms = now;
    memcpy(st->last_action, g_last_action, sizeof st->last_action);
    st->last_action[sizeof st->last_action - 1] = '\0';
}

/* SR-19: only root may kill processes or reset the latch; status is open to everyone. */
static int sender_is_root(int scoid)
{
    struct _client_info *ci = NULL;
    int ok = ConnectClientInfoExt(scoid, &ci, 0) != -1 && ci && ci->cred.euid == 0;
    if (ci) ClientInfoExtFree(&ci);
    return ok;
}

static void handle_msg(int rcvid, const sd_req_t *req)
{
    sd_reply_t r = { 0, SD_R_OK };
    switch (req->type) {
    case SD_MSG_SUP_GET_STATUS: {
        static sd_sup_status_t st;
        fill_status(&st);
        MsgReply(rcvid, EOK, &st, sizeof st);
        return;
    }
    case SD_MSG_SUP_KILL_SENSOR:
        if (g_sensor.alive) { action("simulation: killing sensor driver"); kill(g_sensor.pid, SIGKILL); }
        else r.reason = SD_R_SENSOR_DOWN;
        break;
    case SD_MSG_SUP_KILL_CTL:
        if (g_ctl.alive) { action("simulation: killing controller"); kill(g_ctl.pid, SIGKILL); }
        else r.reason = SD_R_BAD_REQUEST;
        break;
    case SD_MSG_SUP_RESET_LATCH:
        if (g_sensor.rp.latched) {
            sd_rp_reset(&g_sensor.rp);
            unlink(SD_LATCH_FILE);
            g_sensor.pending = 1;
            g_sensor.restart_at = sd_now_ms();
            ctl_pulse(SD_PULSE_LATCH_CLEARED);
            action("operator reset of restart latch; restarting sensor");
        } else {
            r.reason = SD_R_BAD_REQUEST;
        }
        break;
    default:
        MsgError(rcvid, EINVAL);
        return;
    }
    r.result = (r.reason == SD_R_OK) ? 0 : (int32_t)r.reason;
    MsgReply(rcvid, EOK, &r, sizeof r);
}

int main(int argc, char **argv)
{
    (void)argc;
    sd_log_init("safedose_sup");

    char self[PATH_MAX];
    if (!realpath(argv[0], self)) { SD_LOGE("sup: realpath: %s", strerror(errno)); return 1; }
    char *dir = dirname(self);
    snprintf(g_sensor.path, sizeof g_sensor.path, "%s/flowsensor", dir);
    snprintf(g_ctl.path, sizeof g_ctl.path, "%s/safedose_ctl", dir);
    sd_rp_init(&g_sensor.rp, 3, 60000, 500, 8000);
    sd_rp_init(&g_ctl.rp, 3, 60000, 500, 8000);

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_sig;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    name_attach_t *att = name_attach(NULL, SD_SUP_NAME, 0);
    if (!att) { SD_LOGE("sup: name_attach: %s", strerror(errno)); return 1; }

    int coid = ConnectAttach(0, 0, att->chid, _NTO_SIDE_CHANNEL, 0);
    struct sigevent ev;
    SIGEV_PULSE_INIT(&ev, coid, SIGEV_PULSE_PRIO_INHERIT, SD_PULSE_TICK, 0);
    timer_t tid;
    timer_create(CLOCK_MONOTONIC, &ev, &tid);
    struct itimerspec its = { .it_value = { 0, TICK_NS }, .it_interval = { 0, TICK_NS } };
    timer_settime(tid, 0, &its, NULL);

    pthread_t th_ping;
    pthread_create(&th_ping, NULL, ping_thread, NULL);

    struct stat sb;
    if (stat(SD_LATCH_FILE, &sb) == 0) {
        /* SR-10: a latch from before a supervisor restart stays in force until operator reset */
        g_sensor.rp.latched = 1;
        if (spawn_child(&g_ctl) != 0) return 1;
        g_ctl_needs_sync = 1;
        action("restored SENSOR_UNAVAILABLE latch from %s; sensor not started", SD_LATCH_FILE);
    } else {
        if (spawn_child(&g_sensor) != 0) return 1;
        uint64_t t0 = sd_now_ms();
        while (stat(SD_DEV_PATH, &sb) != 0 && sd_now_ms() - t0 < DEV_WAIT_MS)
            usleep(20000);
        if (spawn_child(&g_ctl) != 0) { kill(g_sensor.pid, SIGTERM); return 1; }
        action("started sensor pid %d, controller pid %d", (int)g_sensor.pid, (int)g_ctl.pid);
    }

    union { uint16_t type; struct _pulse pulse; sd_req_t req; char raw[256]; } m;
    while (!g_stop) {
        struct _msg_info info;
        int rcvid = MsgReceive(att->chid, &m, sizeof m, &info);
        if (rcvid == -1) {
            if (errno == EINTR) continue;
            break;
        }
        if (rcvid == 0) {
            if (m.pulse.code == SD_PULSE_TICK) tick();
            else if (m.pulse.code == _PULSE_CODE_DISCONNECT) ConnectDetach(m.pulse.scoid);
            continue;
        }
        if (m.type == _IO_CONNECT) { MsgReply(rcvid, EOK, NULL, 0); continue; }
        if (info.msglen < (ssize_t)sizeof(sd_req_t) || m.req.version != SD_PROTO_VERSION
            || m.req.type < SD_MSG_SUP_KILL_SENSOR || m.req.type > SD_MSG_SUP_KILL_CTL
            || m.req.type == SD_MSG_GET_EVENTS) {
            MsgError(rcvid, m.type > _IO_MAX ? EINVAL : ENOSYS);
            continue;
        }
        if (m.req.type != SD_MSG_SUP_GET_STATUS && !sender_is_root(info.scoid)) {
            sd_reply_t r = { (int32_t)SD_R_NOT_AUTHORIZED, SD_R_NOT_AUTHORIZED };
            SD_LOGW("sup: refused request %d from non-root pid %d (SR-19)", m.req.type, (int)info.pid);
            MsgReply(rcvid, EOK, &r, sizeof r);
            continue;
        }
        handle_msg(rcvid, &m.req);
    }

    SD_LOGI("sup: stopping children");
    if (g_ctl.alive) kill(g_ctl.pid, SIGTERM);
    if (g_sensor.alive) kill(g_sensor.pid, SIGTERM);
    for (int i = 0; i < 20 && (g_ctl.alive || g_sensor.alive); i++) {
        int status;
        pid_t pid = waitpid(-1, &status, WNOHANG);
        if (pid == g_ctl.pid) g_ctl.alive = 0;
        else if (pid == g_sensor.pid) g_sensor.alive = 0;
        else usleep(50000);
    }
    timer_delete(tid);
    name_detach(att, 0);
    return 0;
}
