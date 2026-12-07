import { useState } from 'react';
import type { Status } from '../types';
import { Card, ReplyLine, StateBanner, useCommand } from '../components';
import { milli } from '../format';

export function Controls({ status, stale, linkUp }: { status: Status | null; stale: boolean; linkUp: boolean }) {
  const [rate, setRate] = useState('50');
  const [vtbi, setVtbi] = useState('5');
  const { last, busy, run } = useCommand();
  const r = Number(rate), v = Number(vtbi);
  const valid = Number.isFinite(r) && r >= 0.1 && r <= 500 && Number.isFinite(v) && v >= 0.1 && v <= 1000;
  const awaiting = !stale && status?.state === 'AWAITING_ACK';
  const ackText = awaiting
    ? 'Acknowledge: sensor validated, allow return to READY'
    : `ACK is only possible in AWAITING_ACK (now: ${stale ? 'no live data' : status?.state ?? 'unknown'})`;
  return (
    <div>
      <StateBanner status={status} stale={stale} />
      <div className="grid2">
        <Card title="Start dose">
          <div className="form">
            <label>Rate (mL/h, 0.1 to 500)<input type="number" step="0.1" min="0.1" max="500" value={rate} onChange={(e) => setRate(e.target.value)} /></label>
            <label>Volume to be infused (mL, 0.1 to 1000)<input type="number" step="0.1" min="0.1" max="1000" value={vtbi} onChange={(e) => setVtbi(e.target.value)} /></label>
          </div>
          <button className="btn primary" disabled={!valid || busy || !linkUp} onClick={() => run(`Start dose ${r} mL/h, ${v} mL`, { cmd: 'dose_start', rate: r, vtbi: v })}>
            Start dose
          </button>
          <p className="muted small">The controller decides: it accepts only in READY with fresh, valid sensor data (SR-0, SR-6, SR-7).</p>
        </Card>
        <Card title="Stop and acknowledge">
          <button className="btn danger wide" onClick={() => run('Stop', { cmd: 'dose_stop' })}>Stop infusion</button>
          <p className="muted small">Stop is always available.</p>
          <button className="btn purple wide" disabled={!awaiting || busy} onClick={() => run('Operator ACK', { cmd: 'ack' })}>{ackText}</button>
          <div className="kv mt">
            <span>Pump rate</span><b>{milli(status?.pump_rate_milli)} mL/h</b>
            <span>Doses accepted / rejected</span><b>{status?.doses_accepted ?? '-'} / {status?.doses_rejected ?? '-'}</b>
          </div>
        </Card>
      </div>
      <Card title="Gateway reply"><ReplyLine last={last} /></Card>
    </div>
  );
}
