// Records a terminal scene. Each command is REALLY executed at recording time
// (on QNX through scripts/qssh.sh, or on the Mac), and its real stdout is streamed
// into a terminal-style page that is screencast at 1920x1080. Nothing is pre-written.
// Usage: node record_terminal.mjs <rawDir> <takeName> <qnx|mac> <seconds> <cmd1> [cmd2 ...]
import { launch } from './cdp.mjs';
import { spawn } from 'node:child_process';
import fs from 'node:fs';
const [rawDir, take, where, secs, ...cmds] = process.argv.slice(2);
const ROOT = '/Users/sheharbano/Desktop/Shehar/QNX_Hackathon/SafeDose';
const title = where === 'qnx' ? 'root@qnxdemo — QNX 8.0 guest (QEMU x86_64), via ssh' : 'Mac host — SafeDose repository';
const prompt = where === 'qnx' ? '# ' : '$ ';
const html = `<!doctype html><html><head><meta charset="utf-8"><style>
body{margin:0;background:#0B2545;font-family:Menlo,Monaco,monospace;}
.win{position:absolute;left:90px;top:70px;width:1740px;height:940px;background:#0d1117;border-radius:14px;box-shadow:0 20px 60px rgba(0,0,0,.5);overflow:hidden}
.bar{height:46px;background:#1f2733;display:flex;align-items:center;padding-left:18px;color:#c9d1d9;font:600 20px -apple-system,Helvetica,Arial}
.dot{width:14px;height:14px;border-radius:50%;margin-right:9px}
.bar span{margin-left:18px}
pre{margin:0;padding:26px 30px;color:#e6edf3;font-size:27px;line-height:1.42;white-space:pre-wrap;word-break:break-all}
.p{color:#13A89E;font-weight:bold}.c{color:#ffffff;font-weight:bold}.cur{background:#13A89E;color:#13A89E}
</style></head><body><div class="win"><div class="bar"><div class="dot" style="background:#ff5f56"></div><div class="dot" style="background:#ffbd2e"></div><div class="dot" style="background:#27c93f"></div><img src="file:///Users/sheharbano/Desktop/Shehar/QNX_Hackathon/SafeDose/dashboard/public/icon-64.png" style="height:30px;margin-left:16px"><span style="margin-left:10px">${title}</span></div><pre id="t"></pre></div></body></html>`;
const page = `/private/tmp/claude-501/s/215058321602/scratchpad/term_${take}.html`;
fs.writeFileSync(page, html);
const b = await launch(`/private/tmp/claude-501/s/215058321602/scratchpad/chrome-${take}`, 9336);
await b.navigate('file://' + page);
const esc = s => JSON.stringify(s.replace(/&/g, '&amp;').replace(/</g, '&lt;'));
const add = (h) => b.evaluate(`(()=>{const t=document.getElementById('t'); const c=t.querySelector('.cur'); if(c) c.remove(); t.insertAdjacentHTML('beforeend', ${JSON.stringify(h)}); return 1})()`);
const cursor = () => add('<span class="cur">_</span>');
const run = (cmd) => new Promise((res) => {
  const p = where === 'qnx' ? spawn(`${ROOT}/scripts/qssh.sh`, [cmd], { cwd: ROOT }) : spawn('/bin/sh', ['-c', cmd], { cwd: ROOT });
  let out = ''; const chunks = [];
  p.stdout.on('data', d => { out += d; chunks.push(add(`<span>${JSON.parse(esc(String(d)))}</span>`)); });
  p.stderr.on('data', d => { out += d; });
  p.on('close', async code => { await Promise.all(chunks); res({ out, code }); });
});
const T0 = Date.now(); const log = [];
await add(`<span class="p">${prompt}</span>`); await cursor();
await b.startRecording(`${rawDir}/${take}`);
await new Promise(r => setTimeout(r, 900));
for (const cmd of cmds) {
  for (const ch of cmd) { await add(`<span class="c">${JSON.parse(esc(ch))}</span>`); await cursor(); await new Promise(r => setTimeout(r, 38)); }
  await new Promise(r => setTimeout(r, 350)); await add('\n');
  const { out, code } = await run(cmd);
  log.push(`$ ${cmd}\n[exit ${code}] ${out.trim()}`);
  await add(`<span class="p">${prompt}</span>`); await cursor();
  await new Promise(r => setTimeout(r, 1300));
}
const left = Number(secs) * 1000 - (Date.now() - T0); if (left > 0) await new Promise(r => setTimeout(r, left));
const res = await b.stopRecording();
fs.writeFileSync(`${rawDir}/${take}/take_log.txt`, `${title}\nrecorded ${new Date().toISOString()}\n${log.join('\n\n')}\nframes ${res.frames}, ${res.seconds.toFixed(1)} s\n`);
console.log(log.join('\n\n')); console.log(`frames ${res.frames}, ${res.seconds.toFixed(1)} s`);
b.close();
