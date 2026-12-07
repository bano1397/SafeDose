// SafeDose bridge: HTTP/SSE server between the browser dashboard and the QNX gateway.
// Engineering simulation on QNX 8.0 (QEMU). Not a medical device.
//
// Listens on 127.0.0.1 only. The gateway token stays in this process: it is never
// logged and never sent to the browser.
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { execFile } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { GatewayClient } from './gateway.mjs';
import {
  validateCommand, originAllowed, hostAllowed, recordingNameOk, recordingName,
  eventsToText, ADVISORY_LABEL, MAX_BODY,
} from './lib.mjs';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '..');
const MAX_EVENTS = 500;

const MIME = {
  '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8',
  '.svg': 'image/svg+xml', '.json': 'application/json', '.png': 'image/png', '.ico': 'image/x-icon',
  '.woff2': 'font/woff2', '.txt': 'text/plain; charset=utf-8',
};

function tokenFromQnx() {
  return new Promise((resolve) => {
    execFile(path.join(ROOT, 'scripts', 'qssh.sh'), ['cat /data/safedose/token'], { timeout: 15000 }, (err, stdout) => {
      resolve(err ? '' : String(stdout).trim());
    });
  });
}

/**
 * @param {object} o
 * @param {number} [o.port] 8787 by default; 0 for an ephemeral port (tests)
 * @param {string} [o.gwHost] @param {number} [o.gwPort]
 * @param {() => Promise<string>} [o.getToken]
 * @param {string|null} [o.recordDir] null disables recording
 * @param {string} [o.distDir] @param {string} [o.ollamaUrl]
 * @param {boolean} [o.quiet]
 */
export async function createBridge(o = {}) {
  const port = o.port ?? 8787;
  const recordDir = o.recordDir === undefined ? path.join(ROOT, 'artifacts', 'recordings') : o.recordDir;
  const distDir = o.distDir ?? path.join(ROOT, 'dashboard', 'dist');
  const ollamaUrl = o.ollamaUrl ?? 'http://127.0.0.1:11434';
  const log = o.quiet ? () => {} : (...a) => console.log(new Date().toISOString(), ...a);

  let latestStatus = null;
  let latestStatusRx = 0;
  let hello = null;
  const events = [];            // newest last, max MAX_EVENTS
  const seen = new Set();       // `${id}:${t_ms}` to drop history replays on reconnect
  const clients = new Set();

  // ---- recording ----
  let recStream = null;
  let recName = null;
  if (recordDir) {
    fs.mkdirSync(recordDir, { recursive: true });
    for (let i = 0; i < 1000; i++) {
      const n = recordingName(new Date(), i);
      const p = path.join(recordDir, n);
      if (!fs.existsSync(p)) { recName = n; recStream = fs.createWriteStream(p, { flags: 'a' }); break; }
    }
    log(`recording to artifacts/recordings/${recName}`);
  }
  const record = (msg) => { if (recStream) recStream.write(JSON.stringify({ rx_ms: Date.now(), msg }) + '\n'); };

  const broadcast = (msg) => {
    const data = `data: ${JSON.stringify(msg)}\n\n`;
    for (const res of clients) res.write(data);
  };

  // ---- gateway ----
  const gw = new GatewayClient({
    host: o.gwHost ?? '127.0.0.1', port: o.gwPort ?? 17100,
    getToken: o.getToken ?? (async () => process.env.SD_GW_TOKEN || tokenFromQnx()),
    minBackoffMs: o.minBackoffMs, maxBackoffMs: o.maxBackoffMs,
  });
  gw.on('link', (link) => {
    log(`gateway link ${link.state}${link.detail ? ' (' + link.detail + ')' : ''}`);
    const msg = { type: 'link', ...link };
    record(msg);
    broadcast(msg);
  });
  gw.on('message', (msg) => {
    record(msg);
    if (msg.type === 'status') { latestStatus = msg; latestStatusRx = Date.now(); }
    else if (msg.type === 'hello') hello = msg;
    else if (msg.type === 'event' && msg.event && typeof msg.event.id === 'number') {
      const key = `${msg.event.id}:${msg.event.t_ms}`;
      if (seen.has(key)) return;            // history replay after reconnect
      seen.add(key);
      events.push(msg.event);
      while (events.length > MAX_EVENTS) { const e = events.shift(); seen.delete(`${e.id}:${e.t_ms}`); }
    }
    broadcast(msg);
  });

  // ---- HTTP helpers ----
  const sendJson = (res, code, obj) => {
    const body = JSON.stringify(obj);
    res.writeHead(code, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff' });
    res.end(body);
  };

  const readBody = (req) => new Promise((resolve) => {
    let size = 0; const chunks = []; let over = false;
    const declared = Number(req.headers['content-length'] || 0);
    if (declared > MAX_BODY) { resolve({ tooLarge: true }); req.resume(); return; }
    req.on('data', (c) => {
      size += c.length;
      if (size > MAX_BODY) { over = true; chunks.length = 0; return; }
      if (!over) chunks.push(c);
    });
    req.on('end', () => {
      if (over) { resolve({ tooLarge: true }); return; }
      try { resolve({ json: JSON.parse(Buffer.concat(chunks).toString('utf8')) }); }
      catch { resolve({ bad: true }); }
    });
    req.on('error', () => resolve({ bad: true }));
  });

  /** CSRF / content checks shared by every POST. Returns true if the request was refused. */
  const refusePost = (req, res) => {
    if (!originAllowed(req.headers.origin, server.address().port)) { sendJson(res, 403, { error: 'origin not allowed' }); return true; }
    const ct = String(req.headers['content-type'] || '').split(';')[0].trim().toLowerCase();
    if (ct !== 'application/json') { sendJson(res, 415, { error: 'Content-Type must be application/json' }); return true; }
    return false;
  };

  const stateSnapshot = () => ({
    link: gw.link,
    hello,
    status: latestStatus,
    status_age_ms: latestStatus ? Date.now() - latestStatusRx : null,
    events,
    recording: recName,
  });

  // ---- analyst (local Ollama only; no path to /api/cmd) ----
  let analystBusy = false;
  async function pickModel() {
    try {
      const r = await fetch(`${ollamaUrl}/api/tags`, { signal: AbortSignal.timeout(1500) });
      if (!r.ok) return null;
      const j = await r.json();
      const models = Array.isArray(j.models) ? j.models : [];
      const ok = models.filter((m) => {
        const caps = Array.isArray(m.capabilities) ? m.capabilities : null;
        if (caps) return caps.includes('completion');
        return !/embed/i.test(m.name || '');
      });
      return ok.length ? ok[0].name : null;
    } catch { return null; }
  }

  async function analyse(fromId, toId) {
    const model = await pickModel();
    if (!model) return { available: false, label: ADVISORY_LABEL, reason: 'Local Ollama is not running or has no text model installed.' };
    const sel = events.filter((e) => e.id >= fromId && e.id <= toId).slice(-200);
    if (!sel.length) return { available: true, model, label: ADVISORY_LABEL, error: 'No recorded events in that id range.' };
    const prompt = [
      'You are reviewing the audit log of SafeDose, an engineering simulation of an infusion safety controller running on QNX 8.0.',
      'It is NOT a medical device. Write a short plain-English incident summary (at most 8 sentences):',
      'what happened, in which order, which safety rule (SR number) reacted, and the final state.',
      'Only use facts present in the log. Do not invent numbers. Do not give medical advice.',
      '', 'Events:', eventsToText(sel),
    ].join('\n');
    try {
      const r = await fetch(`${ollamaUrl}/api/generate`, {
        method: 'POST', headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ model, prompt, stream: false, options: { temperature: 0.2 } }),
        signal: AbortSignal.timeout(180000),
      });
      if (!r.ok) return { available: true, model, label: ADVISORY_LABEL, error: `Ollama returned HTTP ${r.status}` };
      const j = await r.json();
      return { available: true, model, label: ADVISORY_LABEL, events_used: sel.length, from_id: sel[0].id, to_id: sel[sel.length - 1].id, summary: String(j.response || '').trim() };
    } catch (e) {
      return { available: true, model, label: ADVISORY_LABEL, error: `Analyst request failed: ${e.name}` };
    }
  }

  // ---- static dashboard ----
  const serveStatic = (req, res, pathname) => {
    if (!fs.existsSync(path.join(distDir, 'index.html'))) {
      res.writeHead(404, { 'Content-Type': 'text/plain' });
      res.end('Dashboard not built. Run: cd dashboard && npm run build (or use the Vite dev server on 127.0.0.1:5173).');
      return;
    }
    let rel;
    try { rel = decodeURIComponent(pathname); } catch { res.writeHead(400); res.end(); return; }
    let file = path.resolve(distDir, '.' + rel);
    if (!file.startsWith(path.resolve(distDir) + path.sep) && file !== path.resolve(distDir)) { res.writeHead(403); res.end(); return; }
    if (!fs.existsSync(file) || fs.statSync(file).isDirectory()) file = path.join(distDir, 'index.html');
    res.writeHead(200, {
      'Content-Type': MIME[path.extname(file)] || 'application/octet-stream',
      'X-Content-Type-Options': 'nosniff', 'X-Frame-Options': 'DENY',
      'Content-Security-Policy': "default-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self'",
    });
    fs.createReadStream(file).pipe(res);
  };

  // ---- router ----
  const server = http.createServer(async (req, res) => {
    const url = new URL(req.url || '/', 'http://127.0.0.1');
    const p = url.pathname;
    if (!hostAllowed(req.headers.host, server.address().port)) { sendJson(res, 421, { error: 'host not allowed' }); return; }

    if (!p.startsWith('/api/')) {
      if (req.method !== 'GET' && req.method !== 'HEAD') { res.writeHead(405); res.end(); return; }
      serveStatic(req, res, p);
      return;
    }

    if (req.method === 'GET' && p === '/api/stream') {
      res.writeHead(200, { 'Content-Type': 'text/event-stream', 'Cache-Control': 'no-store', Connection: 'keep-alive', 'X-Accel-Buffering': 'no' });
      res.write(`retry: 2000\n\n`);
      res.write(`data: ${JSON.stringify({ type: 'snapshot', ...stateSnapshot() })}\n\n`);
      clients.add(res);
      const hb = setInterval(() => res.write(': hb\n\n'), 15000);
      req.on('close', () => { clearInterval(hb); clients.delete(res); });
      return;
    }
    if (req.method === 'GET' && p === '/api/state') { sendJson(res, 200, stateSnapshot()); return; }
    if (req.method === 'GET' && p === '/api/events') {
      const since = Number(url.searchParams.get('since') ?? 0);
      if (!Number.isInteger(since) || since < 0) { sendJson(res, 400, { error: 'since must be a non-negative integer' }); return; }
      sendJson(res, 200, { events: events.filter((e) => e.id > since) });
      return;
    }
    if (req.method === 'GET' && p === '/api/recordings') {
      if (!recordDir) { sendJson(res, 200, { recordings: [] }); return; }
      const list = fs.readdirSync(recordDir).filter(recordingNameOk).sort().reverse()
        .map((name) => ({ name, bytes: fs.statSync(path.join(recordDir, name)).size, active: name === recName }));
      sendJson(res, 200, { recordings: list });
      return;
    }
    if (req.method === 'GET' && p.startsWith('/api/recordings/')) {
      const name = p.slice('/api/recordings/'.length);
      if (!recordDir || !recordingNameOk(name)) { sendJson(res, 400, { error: 'invalid recording name' }); return; }
      const file = path.join(recordDir, name);
      if (!fs.existsSync(file)) { sendJson(res, 404, { error: 'not found' }); return; }
      res.writeHead(200, { 'Content-Type': 'application/x-ndjson', 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff' });
      fs.createReadStream(file).pipe(res);
      return;
    }
    if (req.method === 'GET' && p === '/api/analyst') {
      const model = await pickModel();
      sendJson(res, 200, { available: !!model, model, label: ADVISORY_LABEL });
      return;
    }
    if (req.method === 'POST' && (p === '/api/cmd' || p === '/api/analyst')) {
      if (refusePost(req, res)) { req.resume(); return; }
      const body = await readBody(req);
      if (body.tooLarge) { sendJson(res, 413, { error: 'body larger than 1 KB' }); return; }
      if (body.bad) { sendJson(res, 400, { error: 'invalid JSON' }); return; }
      if (p === '/api/analyst') {
        const { from_id: f, to_id: t } = body.json || {};
        if (!Number.isInteger(f) || !Number.isInteger(t) || f < 0 || t < f) { sendJson(res, 400, { error: 'from_id and to_id must be integers with from_id <= to_id' }); return; }
        if (analystBusy) { sendJson(res, 429, { error: 'analyst is already running; one request at a time' }); return; }
        analystBusy = true;
        try { sendJson(res, 200, await analyse(f, t)); } finally { analystBusy = false; }
        return;
      }
      const v = validateCommand(body.json);
      if (v.error) { sendJson(res, 400, { error: v.error }); return; }
      const reply = await gw.send(v.msg);
      record({ type: 'bridge_cmd', cmd: v.msg, reply });
      log(`cmd ${JSON.stringify(v.msg)} -> ${reply.result} ${reply.reason}`);
      sendJson(res, 200, reply);
      return;
    }
    sendJson(res, 404, { error: 'not found' });
  });

  await new Promise((resolve, reject) => {
    server.once('error', reject);
    server.listen(port, '127.0.0.1', resolve);
  });
  gw.start();

  return {
    server, gw,
    port: server.address().port,
    recording: recName,
    close: () => new Promise((resolve) => {
      gw.stop();
      for (const c of clients) c.end();
      if (recStream) recStream.end();
      server.close(() => resolve());
      server.closeAllConnections?.();
    }),
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const b = await createBridge({
    port: Number(process.env.SD_BRIDGE_PORT || 8787),
    gwHost: process.env.SD_GW_HOST || '127.0.0.1',
    gwPort: Number(process.env.SD_GW_PORT || 17100),
  });
  console.log(`SafeDose bridge on http://127.0.0.1:${b.port} (engineering simulation, not a medical device)`);
  const shut = () => { b.close().then(() => process.exit(0)); };
  process.on('SIGINT', shut);
  process.on('SIGTERM', shut);
}
