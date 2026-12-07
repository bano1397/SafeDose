// Takes still screenshots of each dashboard view at 1920x1080 to check layout and readability.
import { launch } from './cdp.mjs';
import fs from 'node:fs';
const OUT = process.argv[2]; const zoom = process.argv[3] || '1';
const b = await launch('/private/tmp/claude-501/s/215058321602/scratchpad/chrome-peek', 9334);
await b.navigate('http://127.0.0.1:5173/');
await b.evaluate(`document.body.style.zoom='${zoom}'; 1`);
for (const v of ['Overview', 'Safety Controls', 'Fault Injection Lab', 'Recovery Timeline', 'Audit Log']) {
  await b.evaluate(`[...document.querySelectorAll('button')].find(x=>x.textContent.trim().startsWith('${v}')).click(); 1`);
  await new Promise(r => setTimeout(r, 1200));
  const s = await b.send('Page.captureScreenshot', { format: 'jpeg', quality: 70 });
  fs.writeFileSync(`${OUT}/peek_${v.replace(/ /g, '_')}.jpg`, Buffer.from(s.data, 'base64'));
}
b.close(); console.log('ok');
