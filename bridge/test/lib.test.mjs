import { test } from 'node:test';
import assert from 'node:assert/strict';
import { validateCommand, originAllowed, hostAllowed, recordingNameOk, recordingName, LineSplitter } from '../lib.mjs';

test('allow-list: known commands pass, unknown are refused', () => {
  for (const cmd of ['status', 'dose_stop', 'ack', 'kill_sensor', 'kill_ctl', 'reset_latch']) {
    assert.deepEqual(validateCommand({ cmd }).msg, { cmd });
  }
  for (const cmd of ['set_pump', 'events', '', 'STATUS', 'status ', '__proto__']) {
    assert.ok(validateCommand({ cmd }).error, cmd);
  }
  assert.ok(validateCommand(null).error);
  assert.ok(validateCommand([{ cmd: 'ack' }]).error);
  assert.ok(validateCommand({ cmd: 7 }).error);
});

test('extra keys are stripped from forwarded commands', () => {
  assert.deepEqual(validateCommand({ cmd: 'ack', auth: 'x', name: 'stale' }).msg, { cmd: 'ack' });
});

test('dose_start validation: types and ranges', () => {
  assert.deepEqual(validateCommand({ cmd: 'dose_start', rate: 50, vtbi: 5 }).msg, { cmd: 'dose_start', rate: 50, vtbi: 5 });
  assert.ok(validateCommand({ cmd: 'dose_start', rate: 0.1, vtbi: 1000 }).msg);
  assert.ok(validateCommand({ cmd: 'dose_start', rate: 500, vtbi: 0.1 }).msg);
  const bad = [
    { rate: 0.09, vtbi: 5 }, { rate: 500.1, vtbi: 5 }, { rate: -5, vtbi: 5 }, { rate: 50, vtbi: 0 },
    { rate: 50, vtbi: 1000.5 }, { rate: '50', vtbi: 5 }, { rate: 50 }, { rate: NaN, vtbi: 5 },
    { rate: Infinity, vtbi: 5 }, { rate: 50, vtbi: null },
  ];
  for (const b of bad) assert.ok(validateCommand({ cmd: 'dose_start', ...b }).error, JSON.stringify(b));
});

test('fault name allow-list', () => {
  for (const name of ['none', 'stale', 'range', 'spike', 'corrupt', 'flag', 'disagree', 'hang']) {
    assert.deepEqual(validateCommand({ cmd: 'fault', name }).msg, { cmd: 'fault', name });
  }
  for (const name of ['../../etc', 'clear', 'STALE', '', 3, undefined]) {
    assert.ok(validateCommand({ cmd: 'fault', name }).error, String(name));
  }
});

test('CSRF origin check', () => {
  assert.ok(originAllowed('http://127.0.0.1:5173', 8787));
  assert.ok(originAllowed('http://localhost:5173', 8787));
  assert.ok(originAllowed('http://127.0.0.1:8787', 8787));
  for (const o of [undefined, '', 'null', 'http://evil.example', 'http://127.0.0.1:5174', 'https://127.0.0.1:5173', 'http://127.0.0.1:5173/']) {
    assert.equal(originAllowed(o, 8787), false, String(o));
  }
  assert.ok(hostAllowed('127.0.0.1:8787', 8787));
  assert.equal(hostAllowed('evil.example:8787', 8787), false);
});

test('recording names: strict regex, no traversal', () => {
  const n = recordingName(new Date('2026-12-07T10:11:12.345Z'));
  assert.equal(n, 'session-20261207T101112Z.jsonl');
  assert.ok(recordingNameOk(n));
  assert.ok(recordingNameOk('session-20261207T101112Z-2.jsonl'));
  for (const bad of ['../secret', '..%2Fsecret', 'session-20261207T101112Z.jsonl/../../x', '/etc/passwd',
    'session-20261207T101112Z.json', 'session-x.jsonl', '.session-20261207T101112Z.jsonl', 'session-20261207T101112Z.jsonl\0']) {
    assert.equal(recordingNameOk(bad), false, bad);
  }
});

test('line splitter handles partial chunks', () => {
  const s = new LineSplitter();
  assert.deepEqual(s.push('{"a":1}\n{"b"'), ['{"a":1}']);
  assert.deepEqual(s.push(':2}\n\n'), ['{"b":2}']);
});
