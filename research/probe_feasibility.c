/* Phase-0 feasibility probe (throwaway). Tests on QNX 8.0:
 * 1) resource manager at /dev/probe0 (read returns text)
 * 2) name_attach channel + MsgSend from a client
 * 3) _NTO_CHF_DISCONNECT pulse when a client process dies */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
static resmgr_connect_funcs_t cf; static resmgr_io_funcs_t iof; static iofunc_attr_t attr;
static int io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb) {
    int st = iofunc_read_verify(ctp, msg, ocb, NULL); if (st != EOK) return st;
    static char s[] = "flow=12.5 status=OK\n"; size_t n = strlen(s);
    if (ocb->offset >= (off_t)n) { _IO_SET_READ_NBYTES(ctp, 0); return _RESMGR_NPARTS(0); }
    size_t k = n - ocb->offset; if (k > _IO_READ_GET_NBYTES(msg)) k = _IO_READ_GET_NBYTES(msg);
    SETIOV(ctp->iov, s + ocb->offset, k); ocb->offset += k; _IO_SET_READ_NBYTES(ctp, k); return _RESMGR_NPARTS(1);
}
static void *rm_thread(void *a) { (void)a;
    dispatch_t *dpp = dispatch_create_channel(-1, DISPATCH_FLAG_NOLOCK);
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &cf, _RESMGR_IO_NFUNCS, &iof); iof.read = io_read;
    iofunc_attr_init(&attr, S_IFCHR | 0444, NULL, NULL); attr.nbytes = 20;
    if (resmgr_attach(dpp, NULL, "/dev/probe0", _FTYPE_ANY, 0, &cf, &iof, &attr) == -1) { perror("resmgr_attach"); exit(1); }
    printf("[rm] /dev/probe0 attached\n"); fflush(stdout);
    dispatch_context_t *ctp = dispatch_context_alloc(dpp);
    for (;;) { ctp = dispatch_block(ctp); dispatch_handler(ctp); }
}
typedef struct { struct _pulse hdr; int value; } probe_msg_t;
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "client")) {
        int coid = name_open("probe_ctl", 0); if (coid == -1) { perror("name_open"); return 1; }
        probe_msg_t m = {0}; m.hdr.type = _IO_MAX + 1; m.value = 42; int reply = 0;
        if (MsgSend(coid, &m, sizeof m, &reply, sizeof reply) == -1) { perror("MsgSend"); return 1; }
        printf("[client] reply=%d; now exiting without name_close\n", reply); return 0;
    }
    pthread_t t; pthread_create(&t, NULL, rm_thread, NULL);
    name_attach_t *att = name_attach(NULL, "probe_ctl", 0); if (!att) { perror("name_attach"); return 1; }
    printf("[srv] name_attach probe_ctl chid=%d\n", att->chid); fflush(stdout);
    for (int events = 0; events < 6; ) {
        probe_msg_t m; int rcvid = MsgReceive(att->chid, &m, sizeof m, NULL);
        if (rcvid == 0) { printf("[srv] pulse code=%d (%s)\n", m.hdr.code,
                 m.hdr.code == _PULSE_CODE_DISCONNECT ? "DISCONNECT: client died/closed" : "other");
                 if (m.hdr.code == _PULSE_CODE_DISCONNECT) ConnectDetach(m.hdr.scoid); events++; fflush(stdout); continue; }
        if (m.hdr.type == _IO_CONNECT) { MsgReply(rcvid, EOK, NULL, 0); continue; }
        printf("[srv] msg type=0x%x value=%d\n", m.hdr.type, m.value); fflush(stdout);
        int r = m.value + 1; MsgReply(rcvid, EOK, &r, sizeof r); events++;
    }
    return 0;
}
