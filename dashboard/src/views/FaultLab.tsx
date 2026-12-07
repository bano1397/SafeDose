import { Card, ReplyLine, useCommand } from '../components';
import type { Status } from '../types';

const FAULTS: { name: string; label: string; what: string; rule: string }[] = [
  { name: 'stale', label: 'Stale data', what: 'Sensor keeps sending the same old sample; data ages past the freshness limit.', rule: 'SR-1 (stale > hold time gives SAFE_HOLD)' },
  { name: 'range', label: 'Out of range', what: 'Sensor reports an impossible flow outside 0 to 999.9 mL/h.', rule: 'SR-2 (immediate SAFE_HOLD)' },
  { name: 'spike', label: 'Spike', what: 'Implausible jumps between consecutive samples.', rule: 'SR-3 (WARNING, then SAFE_HOLD after 3 in 2 s)' },
  { name: 'corrupt', label: 'Corrupt frame', what: 'Bad CRC-16 / malformed samples.', rule: 'SR-4 (3 in a row gives SAFE_HOLD)' },
  { name: 'flag', label: 'Occlusion flag', what: 'Sensor raises a fault flag (simulated occlusion / air-in-line).', rule: 'SR-5 (SAFE_HOLD)' },
  { name: 'disagree', label: 'Sensor disagreement', what: 'Channel A and channel B report different flows.', rule: 'SR-16 (SAFE_HOLD)' },
  { name: 'hang', label: 'Hung driver (communication loss)', what: 'Sensor driver stops answering; supervisor detects the hang.', rule: 'SR-8 (SAFE_HOLD), SR-10 restart' },
];

export function FaultLab({ status, linkUp }: { status: Status | null; linkUp: boolean }) {
  const { last, busy, run } = useCommand();
  return (
    <div>
      <div className="simtag">Simulation. These buttons inject faults into the simulated sensor and processes on the QNX guest.</div>
      <Card title="Sensor faults" right={<span className="muted small">Current state: {status?.state ?? '-'}</span>}>
        <table className="tbl"><tbody>
          {FAULTS.map((f) => (
            <tr key={f.name}>
              <td><button className="btn warn" disabled={busy || !linkUp} onClick={() => run(`Fault: ${f.label}`, { cmd: 'fault', name: f.name })}>{f.label}</button></td>
              <td>{f.what}</td><td className="muted">{f.rule}</td>
            </tr>
          ))}
          <tr>
            <td><button className="btn" disabled={busy || !linkUp} onClick={() => run('Clear fault', { cmd: 'fault', name: 'none' })}>Clear fault</button></td>
            <td>Sensor returns to normal output. Recovery still needs validation and an operator ACK.</td><td className="muted">SR-11</td>
          </tr>
        </tbody></table>
      </Card>
      <Card title="Process faults">
        <table className="tbl"><tbody>
          <tr><td><button className="btn warn" disabled={busy || !linkUp} onClick={() => run('Kill sensor driver', { cmd: 'kill_sensor' })}>Kill sensor driver</button></td>
            <td>Sensor process crashes. Supervisor restarts it with backoff; controller goes to SAFE_HOLD and must re-validate.</td><td className="muted">SR-8, SR-10, SR-11</td></tr>
          <tr><td><button className="btn warn" disabled={busy || !linkUp} onClick={() => run('Kill controller', { cmd: 'kill_ctl' })}>Kill controller</button></td>
            <td>Controller process crashes. It restarts in INITIALIZING then SAFE_HOLD; never restores READY.</td><td className="muted">SR-12</td></tr>
          <tr><td><button className="btn" disabled={busy || !linkUp} onClick={() => run('Reset restart latch', { cmd: 'reset_latch' })}>Reset restart latch</button></td>
            <td>Operator clears SENSOR_UNAVAILABLE after too many restarts, allowing new restart attempts.</td><td className="muted">SR-10</td></tr>
        </tbody></table>
      </Card>
      <Card title="Gateway reply"><ReplyLine last={last} /></Card>
    </div>
  );
}
