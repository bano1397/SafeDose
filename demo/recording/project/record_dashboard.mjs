// Records scenes 3-8 as ONE continuous take of the live dashboard (real QNX-backed stack).
// Actions are real clicks on the dashboard's own buttons, paced to the script clock.
// A teal outline is drawn around the element being discussed (visual highlight only).
// Usage: node record_dashboard.mjs <rawDir> <takeName>
import { launch } from './cdp.mjs';
import fs from 'node:fs';
const [rawDir, take] = process.argv.slice(2);
const dir = `${rawDir}/${take}`; const log = [];
const b = await launch(`/private/tmp/claude-501/s/215058321602/scratchpad/chrome-${take}`, 9335);
await b.navigate('http://127.0.0.1:5173/');
await b.evaluate(`
  document.body.style.zoom='1.25';
  window.sleep=ms=>new Promise(r=>setTimeout(r,ms));
  window.st=async()=>(await fetch('/api/state').then(r=>r.json())).status||{};
  window.evs=async()=>(await fetch('/api/events').then(r=>r.json())).events;
  window.btn=t=>[...document.querySelectorAll('button')].find(x=>x.textContent.trim().startsWith(t));
  window.waitFor=async(src,ms)=>{const p=eval(src);const t0=Date.now();while(Date.now()-t0<ms){const s=await st();if(p(s))return s;await sleep(150);}return await st();};
  const css=document.createElement('style'); css.textContent='.sd-hl{outline:5px solid #13A89E !important; outline-offset:4px; border-radius:6px; transition:outline-color .3s}'; document.head.appendChild(css);
  window.hl=(text,ms=2600,sel='*')=>{const cands=[...document.querySelectorAll('main '+sel)].filter(e=>e.innerText&&e.innerText.includes(text)&&e.offsetHeight>0);
    if(!cands.length)return false; cands.sort((a,b)=>a.innerText.length-b.innerText.length); const el=cands[0];
    el.classList.add('sd-hl'); setTimeout(()=>el.classList.remove('sd-hl'),ms); return true;};
  1`);
const T0 = Date.now(); const OFF = 30; // script clock starts at 0:30 for this take
const now = () => OFF + (Date.now() - T0) / 1000;
const mmss = s => `${Math.floor(s / 60)}:${(s % 60).toFixed(1).padStart(4, '0')}`;
const until = async s => { const w = (s - now()) * 1000; if (w > 0) await new Promise(r => setTimeout(r, w)); };
const ev = e => b.evaluate(e);
const click = async (t) => { const ok = await ev(`(()=>{const x=btn(${JSON.stringify(t)}); if(!x) return false; x.classList.add('sd-hl'); setTimeout(()=>x.classList.remove('sd-hl'),900); setTimeout(()=>x.click(),450); return true})()`); await new Promise(r => setTimeout(r, 1100)); if (!ok) log.push(`MISSING button ${t}`); };
const nav = async (v) => { await ev(`btn(${JSON.stringify(v)}).click(); 1`); await new Promise(r => setTimeout(r, 700)); };
const state = () => ev('st()');
const wait = (pred, ms) => ev(`waitFor(${JSON.stringify(pred)}, ${ms})`);
const note = (scene, ok, msg, s) => log.push(`${ok ? 'PASS' : 'FAIL'} [${scene}] ${mmss(now())} ${msg} :: ${s ? `${s.state} pump=${s.pump_rate_milli} rule=SR-${s.last_rule} ${s.last_reason}` : ''}`);
const hl = (t, ms = 2600) => ev(`hl(${JSON.stringify(t)}, ${ms})`);

let s = await state();
if (s.state !== 'AWAITING_ACK') throw new Error('not in AWAITING_ACK before take: ' + s.state);
await nav('Overview');
await b.startRecording(dir);
// SCENE 3 (0:30-0:45): trust is earned
await new Promise(r => setTimeout(r, 1500)); await hl('Awaiting operator ACK', 3500);
note('S3', s.state === 'AWAITING_ACK', 'Overview shows Awaiting operator ACK', s);
await until(38); await nav('Live Monitoring'); await new Promise(r => setTimeout(r, 600));
await hl('consecutive valid samples', 4000);
s = await state(); note('S3', s.valid_run === 50, `validation ${s.valid_run}/${s.validation_target}`, s);
// SCENE 4 (0:45-1:00): a human decides
await until(45); await nav('Safety Controls');
await click('Start dose'); s = await state(); note('S4', s.last_reason === 'NOT_READY', 'Start dose rejected before ACK', s);
await hl('REJECTED', 2500);
await until(50.5); await click('Acknowledge'); await wait("x=>x.state==='READY'", 3000);
await click('Start dose'); s = await wait("x=>x.infusing", 3000); note('S4', s.infusing && s.pump_rate_milli === 50000, 'ACK then dose ACCEPTED, pump 50 mL/h', s);
await hl('ACCEPTED', 2500); await new Promise(r => setTimeout(r, 1200)); await hl('Pump rate', 2500);
// SCENE 5 (1:00-1:30): crash the driver
await until(60); await nav('Fault Injection Lab');
let nBefore = (await ev('evs()')).length;
await click('Kill sensor driver'); await new Promise(r => setTimeout(r, 900));
await nav('Recovery Timeline');
let ne = (await ev('evs()')).slice(nBefore);
const sh = ne.find(e => e.type === 'STATE_CHANGE' && e.to === 'SAFE_HOLD');
note('S5', !!sh && sh.rule === 8, `QNX event READY->SAFE_HOLD rule SR-${sh?.rule} (${sh?.reason})`, await state());
await hl('READY', 3000, 'tr');
let sawReady = false; const tK = Date.now();
while (Date.now() - tK < 20000) { s = await state(); if (s.state === 'READY') sawReady = true; if (s.state === 'AWAITING_ACK') break; await new Promise(r => setTimeout(r, 200)); }
note('S5', s.state === 'AWAITING_ACK' && !sawReady, 'restart recovers only to AWAITING_ACK (never READY)', s);
await new Promise(r => setTimeout(r, 400)); await hl('AWAITING_ACK', 3500, 'tr');
await until(78); await nav('Overview'); await new Promise(r => setTimeout(r, 500)); await hl('Sensor restarts', 4000, 'tr,div,dt,dd,span'); await new Promise(r => setTimeout(r, 4200)); await hl('Awaiting operator ACK', 3500);
s = await state(); note('S5', s.state === 'AWAITING_ACK', 'Overview after restart: still Awaiting operator ACK, sensor restarted by supervisor', s);
// SCENE 6 (1:30-1:45): a sensor that lies
await until(90); await nav('Safety Controls'); await click('Acknowledge'); await wait("x=>x.state==='READY'", 3000);
await click('Start dose'); await wait("x=>x.infusing", 3000);
await nav('Fault Injection Lab'); await click('Sensor disagreement');
s = await wait("x=>x.state==='SAFE_HOLD'", 4000); note('S6', s.state === 'SAFE_HOLD' && s.last_rule === 16, 'disagreement -> SAFE_HOLD SR-16', s);
await nav('Overview'); await hl('Safe hold', 3000); await new Promise(r => setTimeout(r, 1200)); await hl('SR-16', 3000);
// SCENE 7 (1:45-2:15): frozen driver (centrepiece)
await until(105); await nav('Fault Injection Lab'); await click('Clear fault');
await nav('Overview');
s = await wait("x=>x.state==='AWAITING_ACK'", 20000); note('S7', s.state === 'AWAITING_ACK', 'clear fault -> AWAITING_ACK', s);
const hangBefore = await ev(`(async()=>{const j=await fetch('/api/state').then(r=>r.json()); return j.status.sup?.hang_detections ?? null})()`);
await nav('Safety Controls'); await click('Acknowledge'); await wait("x=>x.state==='READY'", 3000);
await click('Start dose'); await wait("x=>x.infusing", 3000);
await nav('Fault Injection Lab'); await click('Hung driver');
s = await wait("x=>x.state==='SAFE_HOLD'", 5000); note('S7', s.state === 'SAFE_HOLD' && s.pump_rate_milli === 0, 'hung driver -> SAFE_HOLD, pump 0', s);
await nav('Overview'); await hl('Safe hold', 2500); await new Promise(r => setTimeout(r, 900)); await hl('Pump rate', 2500);
await new Promise(r => setTimeout(r, 1800)); await nav('Recovery Timeline');
sawReady = false; const tH = Date.now();
while (Date.now() - tH < 25000) { s = await state(); if (s.state === 'READY') sawReady = true; if (s.state === 'AWAITING_ACK') break; await new Promise(r => setTimeout(r, 200)); }
note('S7', s.state === 'AWAITING_ACK' && !sawReady, 'hang recovery: SAFE_HOLD -> RECOVERY_PENDING -> VALIDATION -> AWAITING_ACK, not READY', s);
await hl('AWAITING_ACK', 4000, 'tr');
await until(125); await nav('Overview'); await new Promise(r => setTimeout(r, 500)); await hl('Hang detections', 4500, 'tr,div,dt,dd,span');
const hangAfter = await ev(`(()=>{const m=document.querySelector('main').innerText.match(/Hang detections\\s*\\n?\\s*(\\d+)/); return m?+m[1]:null})()`);
note('S7', hangAfter !== null && (hangBefore === null || hangAfter > hangBefore), `Supervisor hang detections now ${hangAfter} (before ${hangBefore})`, await state());
await new Promise(r => setTimeout(r, 1000)); await hl('Awaiting operator ACK', 3000);
// SCENE 8 (2:15-2:35): audit
await until(135); await nav('Audit Log');
await ev(`(()=>{const sel=document.querySelectorAll('main select')[1]; Object.getOwnPropertyDescriptor(HTMLSelectElement.prototype,'value').set.call(sel,'16'); sel.dispatchEvent(new Event('change',{bubbles:true})); sel.classList.add('sd-hl'); setTimeout(()=>sel.classList.remove('sd-hl'),2500); return 1})()`);
await new Promise(r => setTimeout(r, 800));
const rows = await ev(`document.querySelectorAll('main table tbody tr').length`);
note('S8', rows > 0, `Audit Log filtered to SR-16: ${rows} rows`, await state());
await hl('SENSOR_DISAGREE', 3500, 'tr'); await new Promise(r => setTimeout(r, 4200)); await hl('Export CSV', 2500);
await until(146); await nav('Recovery Timeline'); await new Promise(r => setTimeout(r, 500)); await hl('STATE CHANGES', 3000);
await until(155);
const res = await b.stopRecording();
log.push(`recorded ${res.frames} frames, ${res.seconds.toFixed(1)} s (script 0:30 to ${mmss(now())})`);
fs.writeFileSync(`${dir}/take_log.txt`, log.join('\n') + '\n');
console.log(log.join('\n'));
b.close();
