import type { Sample, Status } from '../types';
import { Card, FlowChart } from '../components';

const REJ = ['STALE', 'RANGE', 'SPIKE', 'CORRUPT', 'FLAG', 'DISAGREE', 'IO', 'REPEAT'];
const RULE: Record<string, string> = { STALE: 'SR-1', RANGE: 'SR-2', SPIKE: 'SR-3', CORRUPT: 'SR-4', FLAG: 'SR-5', DISAGREE: 'SR-16', IO: 'SR-8', REPEAT: 'SR-4' };

export function Monitoring({ status, samples, stale }: { status: Status | null; samples: Sample[]; stale: boolean }) {
  const vr = status?.valid_run ?? 0, vt = status?.validation_target ?? 0;
  const pct = vt > 0 ? Math.min(100, (vr / vt) * 100) : 0;
  return (
    <div className={stale ? 'stale' : ''}>
      <Card title="Flow, last 60 s"><FlowChart samples={samples} /></Card>
      <div className="grid2">
        <Card title="Recovery validation (SR-11)">
          <div className="big">{status ? `${vr} / ${vt}` : '-'}<span className="unit"> consecutive valid samples</span></div>
          <div className="bar"><div className="bar-f blue" style={{ width: `${pct}%` }} /></div>
          <div className="muted small">Last sample result: {status?.last_vresult ?? '-'} | samples total: {status?.samples_total ?? '-'}</div>
        </Card>
        <Card title="Rejected samples by type">
          <table className="tbl compact"><tbody>
            {REJ.map((k) => (
              <tr key={k}><td>{k}</td><td className="muted">{RULE[k]}</td><td className="r"><b>{status?.rejected?.[k] ?? '-'}</b></td></tr>
            ))}
          </tbody></table>
          <div className="muted small">Control cycles: {status?.cycles ?? '-'} | overruns: {status?.overruns ?? '-'} | watchdog trips: {status?.watchdog_trips ?? '-'}</div>
        </Card>
      </div>
    </div>
  );
}
