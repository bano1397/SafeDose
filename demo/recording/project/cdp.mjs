// Minimal Chrome DevTools Protocol helper: launches headless Chrome at 1920x1080,
// records a real screencast of the page (every painted frame, with timestamps).
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';

const CHROME = '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';

export async function launch(profileDir, port = 9333) {
  fs.mkdirSync(profileDir, { recursive: true });
  const proc = spawn(CHROME, [
    '--headless=new', `--remote-debugging-port=${port}`, `--user-data-dir=${profileDir}`,
    '--window-size=1920,1080', '--hide-scrollbars', '--force-device-scale-factor=1',
    '--no-first-run', '--no-default-browser-check', '--disable-extensions', 'about:blank',
  ], { stdio: 'ignore' });
  let targets;
  for (let i = 0; i < 50; i++) {
    try { targets = await (await fetch(`http://127.0.0.1:${port}/json`)).json(); if (targets.find(t => t.type === 'page')) break; } catch {}
    await new Promise(r => setTimeout(r, 200));
  }
  const page = targets.find(t => t.type === 'page');
  const ws = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise(r => ws.addEventListener('open', r));
  let id = 0; const pending = new Map(); const handlers = [];
  ws.addEventListener('message', ev => {
    const m = JSON.parse(ev.data);
    if (m.id && pending.has(m.id)) { const p = pending.get(m.id); pending.delete(m.id); m.error ? p.rej(new Error(JSON.stringify(m.error))) : p.res(m.result); }
    else if (m.method) handlers.forEach(h => h(m));
  });
  const send = (method, params = {}) => new Promise((res, rej) => { const i = ++id; pending.set(i, { res, rej }); ws.send(JSON.stringify({ id: i, method, params })); });
  await send('Emulation.setDeviceMetricsOverride', { width: 1920, height: 1080, deviceScaleFactor: 1, mobile: false });
  await send('Page.enable'); await send('Runtime.enable');
  const evaluate = async (expr) => { const r = await send('Runtime.evaluate', { expression: expr, awaitPromise: true, returnByValue: true }); if (r.exceptionDetails) throw new Error(r.exceptionDetails.text + ' ' + (r.exceptionDetails.exception?.description || '')); return r.result.value; };
  const navigate = async (url) => { await send('Page.navigate', { url }); await new Promise(r => setTimeout(r, 2500)); };

  // Screencast recorder: frames saved as JPEG with their capture timestamps.
  let rec = null;
  handlers.push(async (m) => {
    if (m.method !== 'Page.screencastFrame') return;
    send('Page.screencastFrameAck', { sessionId: m.params.sessionId }).catch(() => {});
    if (!rec) return;
    const n = String(rec.frames.length).padStart(6, '0');
    const f = path.resolve(rec.dir, `f${n}.jpg`);
    fs.writeFileSync(f, Buffer.from(m.params.data, 'base64'));
    rec.frames.push({ file: f, t: m.params.metadata.timestamp });
  });
  const startRecording = async (dir) => {
    fs.mkdirSync(dir, { recursive: true }); rec = { dir, frames: [], t0: Date.now() / 1000 };
    await send('Page.startScreencast', { format: 'jpeg', quality: 92, maxWidth: 1920, maxHeight: 1080, everyNthFrame: 1 });
  };
  const stopRecording = async () => {
    await send('Page.stopScreencast'); const r = rec; rec = null; r.t1 = Date.now() / 1000;
    // concat list with per-frame durations (real timing preserved; last frame held to the stop time)
    const lines = [];
    for (let i = 0; i < r.frames.length; i++) {
      const d = (i + 1 < r.frames.length ? r.frames[i + 1].t : r.t1) - r.frames[i].t;
      lines.push(`file '${r.frames[i].file}'`, `duration ${Math.max(d, 0.001).toFixed(4)}`);
    }
    lines.push(`file '${r.frames[r.frames.length - 1].file}'`);
    fs.writeFileSync(path.join(r.dir, 'frames.txt'), lines.join('\n'));
    return { frames: r.frames.length, seconds: r.t1 - r.frames[0].t, list: path.join(r.dir, 'frames.txt') };
  };
  const close = () => { try { ws.close(); } catch {} proc.kill(); };
  return { send, evaluate, navigate, startRecording, stopRecording, close };
}
