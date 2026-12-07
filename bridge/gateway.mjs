// SafeDose bridge: TCP client for the QNX gateway (safedose_gw).
// Mutual HMAC-SHA256 challenge-response (protocol 2): the token never crosses the
// network, and a fake gateway that does not know the token cannot prove itself.
// Relays every message only after both sides are proven. Reconnects with backoff.
import net from 'node:net';
import crypto from 'node:crypto';
import { EventEmitter } from 'node:events';
import { LineSplitter } from './lib.mjs';

const REPLY_TIMEOUT_MS = 3000;

export class GatewayClient extends EventEmitter {
  /**
   * @param {{host:string, port:number, getToken:() => Promise<string>, minBackoffMs?:number, maxBackoffMs?:number}} opts
   */
  constructor(opts) {
    super();
    this.host = opts.host;
    this.port = opts.port;
    this.getToken = opts.getToken;
    this.minBackoff = opts.minBackoffMs ?? 500;
    this.maxBackoff = opts.maxBackoffMs ?? 8000;
    this.backoff = this.minBackoff;
    this.sock = null;
    this.authed = false;
    this.stopped = false;
    this.pending = [];          // [{cmd, resolve, timer}]
    this.timer = null;
    this.link = { state: 'connecting', since: Date.now(), detail: '', attempts: 0 };
  }

  setLink(state, detail = '') {
    if (this.link.state === state && this.link.detail === detail) return;
    this.link = { state, since: Date.now(), detail, attempts: this.link.attempts };
    this.emit('link', { ...this.link });
  }

  start() { this.stopped = false; this.connect(); }

  stop() {
    this.stopped = true;
    clearTimeout(this.timer);
    if (this.sock) this.sock.destroy();
    this.failPending('BRIDGE_STOPPED');
  }

  failPending(reason) {
    for (const p of this.pending.splice(0)) {
      clearTimeout(p.timer);
      p.resolve({ type: 'reply', cmd: p.cmd, result: 'REJECTED', reason, source: 'bridge' });
    }
  }

  scheduleReconnect(detail) {
    this.authed = false;
    this.sock = null;
    this.failPending('GATEWAY_LINK_DOWN');
    if (this.stopped) return;
    this.setLink('down', detail);
    const wait = this.backoff;
    this.backoff = Math.min(this.backoff * 2, this.maxBackoff);
    clearTimeout(this.timer);
    this.timer = setTimeout(() => this.connect(), wait);
  }

  async connect() {
    if (this.stopped) return;
    this.link.attempts++;
    this.setLink('connecting', `attempt ${this.link.attempts}`);
    let token;
    try {
      token = String(await this.getToken()).trim();
    } catch {
      token = '';
    }
    if (this.stopped) return;
    if (!/^[0-9a-f]{64}$/.test(token)) { this.scheduleReconnect('no valid token available'); return; }

    const sock = net.createConnection({ host: this.host, port: this.port });
    this.sock = sock;
    sock.setEncoding('utf8');
    sock.setNoDelay(true);
    const split = new LineSplitter();
    let closedReason = 'connection closed';
    const hmac = (label, nonce) => crypto.createHmac('sha256', token).update(`${label}:${nonce}`).digest('hex');
    const cnonce = crypto.randomBytes(16).toString('hex');
    let sentAuth = false;
    const refuse = (why) => { clearTimeout(hsTimer); closedReason = why; this.emit('auth_failure', why); sock.destroy(); };
    // a peer that accepts TCP but never completes the handshake must not hold the link (review fix)
    const hsTimer = setTimeout(() => { if (!this.authed) refuse('handshake timeout'); }, 5000);
    sock.on('data', (chunk) => {
      for (const line of split.push(chunk)) {
        let msg;
        try { msg = JSON.parse(line); } catch { continue; }
        if (!msg || typeof msg !== 'object') continue;
        if (!this.authed) {
          // Nothing from an unproven peer is relayed to the browser.
          if (msg.type === 'challenge' && !sentAuth && /^[0-9a-f]{32}$/.test(String(msg.nonce))) {
            sentAuth = true;
            sock.write(JSON.stringify({ auth: hmac('client', msg.nonce), nonce: cnonce }) + '\n');
            continue;
          }
          if (msg.type === 'hello' && sentAuth) {
            const want = Buffer.from(hmac('server', cnonce));
            const got = Buffer.from(String(msg.proof || ''));
            if (got.length !== want.length || !crypto.timingSafeEqual(got, want)) {
              refuse('gateway failed to prove it knows the token (possible impostor)');
              return;
            }
          } else {
            refuse('unexpected message before authentication');
            return;
          }
        }
        if (msg.type === 'hello') {
          clearTimeout(hsTimer);
          this.authed = true;
          this.backoff = this.minBackoff;
          this.setLink('up', 'authenticated');
        }
        if (msg.type === 'reply') {
          const i = this.pending.findIndex((p) => p.cmd === msg.cmd);
          const p = i >= 0 ? this.pending.splice(i, 1)[0] : (msg.cmd === 'unknown' ? this.pending.shift() : null);
          if (p) { clearTimeout(p.timer); p.resolve(msg); }
        }
        if (msg.type === 'status' && this.pending.length && this.pending[0].cmd === 'status') {
          const p = this.pending.shift();
          clearTimeout(p.timer);
          p.resolve({ type: 'reply', cmd: 'status', result: 'ACCEPTED', reason: 'OK', status: msg });
        }
        this.emit('message', msg);
      }
    });
    sock.on('error', (e) => { closedReason = e.code || 'socket error'; });
    sock.on('close', () => {
      if (this.sock !== sock) return;
      this.scheduleReconnect(this.authed ? closedReason : `${closedReason} before authentication`);
    });
  }

  /** Send a validated command; resolves with the gateway reply (never rejects). */
  send(msg) {
    return new Promise((resolve) => {
      if (!this.sock || !this.authed) {
        resolve({ type: 'reply', cmd: msg.cmd, result: 'REJECTED', reason: 'GATEWAY_LINK_DOWN', source: 'bridge' });
        return;
      }
      const p = { cmd: msg.cmd, resolve };
      p.timer = setTimeout(() => {
        const i = this.pending.indexOf(p);
        if (i >= 0) this.pending.splice(i, 1);
        resolve({ type: 'reply', cmd: msg.cmd, result: 'REJECTED', reason: 'GATEWAY_TIMEOUT', source: 'bridge' });
      }, REPLY_TIMEOUT_MS);
      this.pending.push(p);
      this.sock.write(JSON.stringify(msg) + '\n');
    });
  }
}
