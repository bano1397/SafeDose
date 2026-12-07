/*
 * SafeDose safedose_gw - network gateway for the dashboard.
 * Engineering simulation only. NOT a medical device.
 *
 * TCP, newline-delimited JSON. The gateway has NO control authority of its own:
 * every command becomes a QNX message to safedose_ctl / safedose_sup, which
 * apply the safety rules. Killing the gateway changes nothing on the safety side.
 *
 *   Mutual challenge-response (protocol 2); the token itself never crosses the network:
 *   gw     -> {"type":"challenge","proto":2,"nonce":"<Ng, 32 hex>"}
 *   client -> {"auth":HMAC-SHA256(token,"client:"+Ng),"nonce":"<Nc, 32 hex>"}   within 5 s
 *   gw     -> {"type":"hello",...,"proof":HMAC-SHA256(token,"server:"+Nc)}  (client checks it:
 *             a fake gateway without the token cannot produce it)
 *   client -> {"cmd":"status"|"dose_start","rate":50,"vtbi":5|"dose_stop"|"ack"
 *             |"fault","name":"stale"|"kill_sensor"|"kill_ctl"|"reset_latch"|"events","since":N}
 *   gw     -> {"type":"status",...} every 200 ms, {"type":"event",...} as they happen,
 *             {"type":"reply","cmd":...,"result":...,"reason":...}
 * Unknown commands, over-long lines (> 512 bytes) and bad auth close the connection.
 */
#include <errno.h>
#include <stdarg.h>
#include <math.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "../common/sd_types.h"
#include "../common/sd_ipc.h"
#include "../common/sd_util.h"
#include "../common/sd_log.h"
#include "../common/sd_events.h"
#include "../common/sd_sha256.h"

#define MAX_CLIENTS   4
#define LINE_MAX_GW   512
#define AUTH_TMO_MS   5000
#define PUSH_MS       200
#define IPC_TMO_NS    500000000ULL

typedef struct {
    int      fd;
    int      authed;
    uint64_t opened_ms;
    char     nonce[33];       /* this connection's server challenge */
    char     buf[LINE_MAX_GW + 1];
    size_t   len;
} client_t;

static client_t g_cl[MAX_CLIENTS];
static char     g_token[65];
static volatile sig_atomic_t g_stop;
static uint32_t g_last_event;     /* newest event id pushed to clients */

static void on_sig(int s) { (void)s; g_stop = 1; }

static int ipc(const char *name, uint16_t type, int32_t a, int32_t b, uint32_t since, void *reply, size_t rlen)
{
    int coid = name_open(name, 0);
    if (coid == -1)
        return -1;
    sd_req_t req = { .type = type, .version = SD_PROTO_VERSION, .a = a, .b = b, .since = since };
    uint64_t t = IPC_TMO_NS;
    TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY, NULL, &t, NULL);
    long rc = MsgSend(coid, &req, sizeof req, reply, rlen);
    name_close(coid);
    return rc == -1 ? -1 : 0;
}

static void drop(client_t *c)
{
    if (c->fd >= 0) close(c->fd);
    memset(c, 0, sizeof *c);
    c->fd = -1;
}

static void send_line(client_t *c, const char *s, size_t n)
{
    if (c->fd < 0) return;
    while (n) {
        ssize_t w = send(c->fd, s, n, 0);
        if (w <= 0) { drop(c); return; }
        s += w; n -= (size_t)w;
    }
}

static void broadcast(const char *s, size_t n)
{
    for (int i = 0; i < MAX_CLIENTS; i++)
        if (g_cl[i].fd >= 0 && g_cl[i].authed)
            send_line(&g_cl[i], s, n);
}

static int make_token(void)
{
    unsigned char raw[32];
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0 || read(fd, raw, sizeof raw) != (ssize_t)sizeof raw) { if (fd >= 0) close(fd); return -1; }
    close(fd);
    for (int i = 0; i < 32; i++)
        snprintf(g_token + 2 * i, 3, "%02x", raw[i]);
    unlink(SD_TOKEN_FILE);
    fd = open(SD_TOKEN_FILE, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return -1;
    int ok = write(fd, g_token, 64) == 64;
    close(fd);
    return ok ? 0 : -1;
}

static int random_hex(char *out, size_t nbytes)
{
    unsigned char raw[32];
    if (nbytes > sizeof raw) return -1;
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0 || read(fd, raw, nbytes) != (ssize_t)nbytes) { if (fd >= 0) close(fd); return -1; }
    close(fd);
    sd_hex(raw, nbytes, out);
    return 0;
}

static void hmac_hex(const char *label, const char *nonce, char out[65])
{
    char msg[64];
    int n = snprintf(msg, sizeof msg, "%s:%s", label, nonce);
    uint8_t d[32];
    sd_hmac_sha256(g_token, 64, msg, (size_t)n, d);
    sd_hex(d, 32, out);
}

/* constant-time comparison of two 64-char hex strings */
static int eq64(const char *a, const char *b)
{
    if (strlen(a) != 64) return 0;
    unsigned char d = 0;
    for (size_t i = 0; i < 64; i++) d |= (unsigned char)(a[i] ^ b[i]);
    return d == 0;
}

static int is_hex(const char *s, size_t n)
{
    if (strlen(s) != n) return 0;
    for (size_t i = 0; i < n; i++)
        if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return 0;
    return 1;
}

/* Minimal JSON field readers for the fixed, flat request format. */
static int json_str(const char *line, const char *key, char *out, size_t outlen)
{
    char pat[32];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(line, pat);
    if (!p) return -1;
    p += strlen(pat);
    while (*p == ' ') p++;
    if (*p++ != ':') return -1;
    while (*p == ' ') p++;
    if (*p++ != '"') return -1;
    size_t n = 0;
    while (*p && *p != '"') {
        if (*p == '\\' || (unsigned char)*p < 0x20 || n + 1 >= outlen) return -1;
        out[n++] = *p++;
    }
    if (*p != '"') return -1;
    out[n] = '\0';
    return 0;
}

static int json_num(const char *line, const char *key, double *out)
{
    char pat[32];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(line, pat);
    if (!p) return -1;
    p += strlen(pat);
    while (*p == ' ') p++;
    if (*p++ != ':') return -1;
    char *end;
    errno = 0;
    double v = strtod(p, &end);
    if (end == p || errno || !isfinite(v)) return -1;
    *out = v;
    return 0;
}

static void reply(client_t *c, const char *cmd, int ok, const char *reason)
{
    char out[256], esc[96];
    sd_json_escape(cmd, esc, sizeof esc);
    int n = snprintf(out, sizeof out, "{\"type\":\"reply\",\"cmd\":\"%s\",\"result\":\"%s\",\"reason\":\"%s\"}\n",
                     esc, ok ? "ACCEPTED" : "REJECTED", reason);
    send_line(c, out, (size_t)n);
}

/* snprintf that never advances past the buffer (review fix) */
static int sd_clampf(char *dst, size_t len, int used, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
static int sd_clampf(char *dst, size_t len, int used, const char *fmt, ...)
{
    if (used < 0 || (size_t)used >= len) return 0;
    va_list ap; va_start(ap, fmt);
    int w = vsnprintf(dst, len - (size_t)used, fmt, ap);
    va_end(ap);
    if (w < 0) return 0;
    return ((size_t)w >= len - (size_t)used) ? (int)(len - (size_t)used) : w;
}

static int status_json(char *out, size_t len)
{
    sd_status_t s;
    sd_sup_status_t u;
    int have_s = ipc(SD_CTL_NAME, SD_MSG_GET_STATUS, 0, 0, 0, &s, sizeof s) == 0;
    int have_u = ipc(SD_SUP_NAME, SD_MSG_SUP_GET_STATUS, 0, 0, 0, &u, sizeof u) == 0;
    int n = snprintf(out, len, "{\"type\":\"status\",\"gw_ms\":%llu,\"ctl_alive\":%s",
                     (unsigned long long)sd_now_ms(), have_s ? "true" : "false");
    if (have_s) {
        n += sd_clampf(out + n, len, n,
            ",\"state\":\"%s\",\"sensor_link\":%u,\"sensor_down\":%u,\"latched\":%u,\"infusing\":%u,"
            "\"last_vresult\":\"%s\",\"last_reason\":\"%s\",\"last_reason_text\":\"%s\",\"last_rule\":%u,"
            "\"valid_run\":%u,\"validation_target\":%u,\"seq\":%u,\"flow_a_milli\":%d,\"flow_b_milli\":%d,"
            "\"flags\":%u,\"pump_rate_milli\":%d,\"rate_milli\":%d,\"vtbi_milli\":%d,\"delivered_ul\":%lld,"
            "\"now_ms\":%llu,\"last_valid_ms\":%llu,\"started_ms\":%llu,\"samples_total\":%u,"
            "\"doses_accepted\":%u,\"doses_rejected\":%u,\"last_event_id\":%u,\"cycles\":%u,\"overruns\":%u,"
            "\"watchdog_trips\":%u,\"log_lost\":%u,\"log_errors\":%u,\"ctl_pid\":%d,\"rejected\":{",
            sd_state_name((sd_state_t)s.state), s.sensor_link, s.sensor_down, s.latched, s.infusing,
            sd_vresult_name((sd_vresult_t)s.last_vresult), sd_reason_name((sd_reason_t)s.last_reason),
            sd_reason_text((sd_reason_t)s.last_reason), s.last_rule, s.valid_run, s.validation_target,
            s.last_seq, s.last_flow_milli, s.last_flow2_milli, s.last_flags, s.pump_rate_milli,
            s.rate_milli, s.vtbi_milli, (long long)(s.delivered_nl / 1000),
            (unsigned long long)s.now_ms, (unsigned long long)s.last_valid_ms,
            (unsigned long long)s.started_ms, s.samples_total, s.doses_accepted, s.doses_rejected,
            s.last_event_id, s.cycles, s.overruns, s.watchdog_trips, s.log_lost, s.log_errors, s.pid);
        for (int i = 0; i < SD_V__COUNT; i++)
            n += sd_clampf(out + n, len, n, "%s\"%s\":%u", i ? "," : "",
                          sd_vresult_name((sd_vresult_t)i), s.samples_rejected[i]);
        n += sd_clampf(out + n, len, n, "}");
    }
    n += sd_clampf(out + n, len, n, ",\"sup_alive\":%s", have_u ? "true" : "false");
    if (have_u) {
        char act[sizeof u.last_action * 6 + 1];
        u.last_action[sizeof u.last_action - 1] = '\0';
        sd_json_escape(u.last_action, act, sizeof act);
        n += sd_clampf(out + n, len, n,
            ",\"sup\":{\"sensor_pid\":%d,\"ctl_pid\":%d,\"sensor_alive\":%u,\"ctl_alive\":%u,\"latched\":%u,"
            "\"restart_pending\":%u,\"sensor_restarts\":%u,\"ctl_restarts\":%u,\"sensor_failures\":%u,"
            "\"failures_in_window\":%u,\"max_restarts\":%u,\"window_ms\":%u,\"last_backoff_ms\":%u,"
            "\"hang_detections\":%u,\"last_action\":\"%s\"}",
            u.sensor_pid, u.ctl_pid, u.sensor_alive, u.ctl_alive, u.latched, u.restart_pending,
            u.sensor_restarts, u.ctl_restarts, u.sensor_failures, u.failures_in_window, u.max_restarts,
            u.window_ms, u.last_backoff_ms, u.hang_detections, act);
    }
    n += sd_clampf(out + n, len, n, "}\n");
    return (n > 0 && (size_t)n < len) ? n : -1;
}

/* Push events newer than since to one client (c) or to all (c == NULL). */
static void push_events(client_t *c, uint32_t since, int update_global)
{
    static sd_events_reply_t er;
    for (int guard = 0; guard < 64; guard++) {
        if (ipc(SD_CTL_NAME, SD_MSG_GET_EVENTS, 0, 0, since, &er, sizeof er) != 0)
            return;
        if (er.last_id < since)          /* controller restarted: its ids start again */
            since = 0;
        char line[720];
        for (uint32_t i = 0; i < er.count && i < SD_EVENTS_MAX; i++) {
            char ej[640];
            if (sd_event_json(&er.ev[i], ej, sizeof ej) < 0) continue;
            int n = snprintf(line, sizeof line, "{\"type\":\"event\",\"event\":%s}\n", ej);
            if (n <= 0 || (size_t)n >= sizeof line) continue;
            if (c) send_line(c, line, (size_t)n); else broadcast(line, (size_t)n);
            since = er.ev[i].id;
        }
        if (er.count < SD_EVENTS_MAX) break;
    }
    if (update_global) g_last_event = since;
}

static void handle_line(client_t *c, char *line)
{
    char cmd[32], name[32];
    if (!c->authed) {
        char mac[80], cn[48], want[65];
        hmac_hex("client", c->nonce, want);
        if (json_str(line, "auth", mac, sizeof mac) == 0 && json_str(line, "nonce", cn, sizeof cn) == 0
            && is_hex(cn, 32) && eq64(mac, want)) {
            c->authed = 1;
            char proof[65], hello[256];
            hmac_hex("server", cn, proof);
            int hn = snprintf(hello, sizeof hello, "{\"type\":\"hello\",\"proto\":2,\"sim\":true,\"proof\":\"%s\","
                              "\"note\":\"engineering simulation, not a medical device\"}\n", proof);
            send_line(c, hello, (size_t)hn);
            push_events(c, 0, 0);          /* full history currently held by the controller */
        } else {
            SD_LOGW("gw: authentication failed, closing connection");
            drop(c);
        }
        return;
    }
    if (json_str(line, "cmd", cmd, sizeof cmd) != 0) { drop(c); return; }

    sd_reply_t r;
    double a = 0, b = 0;
    if (!strcmp(cmd, "status")) {
        char out[2048];
        int n = status_json(out, sizeof out);
        if (n > 0) send_line(c, out, (size_t)n);
    } else if (!strcmp(cmd, "dose_start")) {
        if (json_num(line, "rate", &a) || json_num(line, "vtbi", &b) || a < 0 || a > 100000 || b < 0 || b > 100000) {
            reply(c, cmd, 0, "BAD_REQUEST"); return;
        }
        if (ipc(SD_CTL_NAME, SD_MSG_DOSE_START, (int32_t)(a * 1000 + 0.5), (int32_t)(b * 1000 + 0.5), 0, &r, sizeof r))
            { reply(c, cmd, 0, "CONTROLLER_UNAVAILABLE"); return; }
        reply(c, cmd, r.result == 0, sd_reason_name((sd_reason_t)r.reason));
    } else if (!strcmp(cmd, "dose_stop") || !strcmp(cmd, "ack")) {
        uint16_t t = !strcmp(cmd, "ack") ? SD_MSG_OP_ACK : SD_MSG_DOSE_STOP;
        if (ipc(SD_CTL_NAME, t, 0, 0, 0, &r, sizeof r)) { reply(c, cmd, 0, "CONTROLLER_UNAVAILABLE"); return; }
        reply(c, cmd, r.result == 0, sd_reason_name((sd_reason_t)r.reason));
    } else if (!strcmp(cmd, "kill_sensor") || !strcmp(cmd, "kill_ctl") || !strcmp(cmd, "reset_latch")) {
        uint16_t t = !strcmp(cmd, "kill_sensor") ? SD_MSG_SUP_KILL_SENSOR
                   : !strcmp(cmd, "kill_ctl") ? SD_MSG_SUP_KILL_CTL : SD_MSG_SUP_RESET_LATCH;
        if (ipc(SD_SUP_NAME, t, 0, 0, 0, &r, sizeof r)) { reply(c, cmd, 0, "SUPERVISOR_UNAVAILABLE"); return; }
        reply(c, cmd, r.result == 0, sd_reason_name((sd_reason_t)r.reason));
    } else if (!strcmp(cmd, "fault")) {
        sd_fault_t f;
        if (json_str(line, "name", name, sizeof name) || sd_fault_parse(name, &f)) { reply(c, cmd, 0, "BAD_REQUEST"); return; }
        int fd = open(SD_DEV_PATH, O_WRONLY);
        int32_t v = (int32_t)f;
        int rc = -1;
        if (fd >= 0) {
            uint64_t t = IPC_TMO_NS;
            TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY, NULL, &t, NULL);
            rc = devctl(fd, DCMD_SD_SET_FAULT, &v, sizeof v, NULL);
            close(fd);
        }
        reply(c, cmd, rc == EOK, rc == EOK ? "OK" : "SENSOR_UNAVAILABLE");
    } else {
        SD_LOGW("gw: unknown command rejected");
        reply(c, "unknown", 0, "BAD_REQUEST");
        drop(c);
    }
}

static void on_readable(client_t *c)
{
    ssize_t r = recv(c->fd, c->buf + c->len, LINE_MAX_GW - c->len, 0);
    if (r <= 0) { drop(c); return; }
    c->len += (size_t)r;
    for (;;) {
        char *nl = memchr(c->buf, '\n', c->len);
        if (!nl) {
            if (c->len >= LINE_MAX_GW) { SD_LOGW("gw: line too long, closing"); drop(c); }
            return;
        }
        *nl = '\0';
        size_t used = (size_t)(nl - c->buf) + 1;
        char line[LINE_MAX_GW + 1];
        memcpy(line, c->buf, used);
        memmove(c->buf, c->buf + used, c->len - used);
        c->len -= used;
        handle_line(c, line);
        if (c->fd < 0) return;
    }
}

int main(int argc, char **argv)
{
    int port = SD_GW_PORT;
    const char *bind_ip = "127.0.0.1";   /* reached only through the SSH tunnel (review fix) */
    for (int i = 1; i + 1 < argc; i++) {
        if (!strcmp(argv[i], "-p")) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-b")) bind_ip = argv[++i];
    }
    sd_log_init("safedose_gw");
    signal(SIGPIPE, SIG_IGN);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_sig;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    mkdir(SD_RUN_DIR, 0755);
    if (make_token() != 0) { SD_LOGE("gw: cannot create token file %s", SD_TOKEN_FILE); return 1; }

    int ls = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, bind_ip, &addr.sin_addr) != 1) { SD_LOGE("gw: bad bind address"); return 1; }
    if (bind(ls, (struct sockaddr *)&addr, sizeof addr) || listen(ls, 4)) {
        SD_LOGE("gw: bind/listen %s:%d: %s", bind_ip, port, strerror(errno));
        return 1;
    }
    for (int i = 0; i < MAX_CLIENTS; i++) { memset(&g_cl[i], 0, sizeof g_cl[i]); g_cl[i].fd = -1; }
    SD_LOGI("gw: listening on %s:%d (token in %s)", bind_ip, port, SD_TOKEN_FILE);

    uint64_t last_push = 0;
    while (!g_stop) {
        fd_set rf;
        FD_ZERO(&rf);
        FD_SET(ls, &rf);
        int maxfd = ls;
        for (int i = 0; i < MAX_CLIENTS; i++)
            if (g_cl[i].fd >= 0) { FD_SET(g_cl[i].fd, &rf); if (g_cl[i].fd > maxfd) maxfd = g_cl[i].fd; }
        struct timeval tv = { 0, 50000 };
        int n = select(maxfd + 1, &rf, NULL, NULL, &tv);
        if (n < 0 && errno != EINTR) break;
        uint64_t now = sd_now_ms();

        if (n > 0 && FD_ISSET(ls, &rf)) {
            int fd = accept(ls, NULL, NULL);
            if (fd >= 0) {
                int slot = -1;
                for (int i = 0; i < MAX_CLIENTS; i++) if (g_cl[i].fd < 0) { slot = i; break; }
                if (slot < 0) {        /* full: evict the oldest unauthenticated client (review fix) */
                    for (int i = 0; i < MAX_CLIENTS; i++)
                        if (!g_cl[i].authed && (slot < 0 || g_cl[i].opened_ms < g_cl[slot].opened_ms)) slot = i;
                    if (slot >= 0) drop(&g_cl[slot]);
                }
                if (slot < 0) { close(fd); }
                else {
                    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
                    struct timeval st = { 1, 0 };
                    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &st, sizeof st);
                    g_cl[slot].fd = fd;
                    g_cl[slot].opened_ms = now;
                    if (random_hex(g_cl[slot].nonce, 16) != 0) { drop(&g_cl[slot]); }
                    else {
                        char ch[96];
                        int cn = snprintf(ch, sizeof ch, "{\"type\":\"challenge\",\"proto\":2,\"nonce\":\"%s\"}\n", g_cl[slot].nonce);
                        send_line(&g_cl[slot], ch, (size_t)cn);
                    }
                }
            }
        }
        for (int i = 0; i < MAX_CLIENTS; i++) {
            client_t *c = &g_cl[i];
            if (c->fd < 0) continue;
            if (n > 0 && FD_ISSET(c->fd, &rf)) on_readable(c);
            if (c->fd >= 0 && !c->authed && now - c->opened_ms > AUTH_TMO_MS) drop(c);
        }
        if (now - last_push >= PUSH_MS) {
            last_push = now;
            int any = 0;
            for (int i = 0; i < MAX_CLIENTS; i++) if (g_cl[i].fd >= 0 && g_cl[i].authed) any = 1;
            if (any) {
                char out[2048];
                int len = status_json(out, sizeof out);
                if (len > 0) broadcast(out, (size_t)len);
                push_events(NULL, g_last_event, 1);
            }
        }
    }
    for (int i = 0; i < MAX_CLIENTS; i++) drop(&g_cl[i]);
    close(ls);
    unlink(SD_TOKEN_FILE);
    return 0;
}
