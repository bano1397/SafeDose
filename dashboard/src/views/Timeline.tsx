import type { SdEvent, Status } from '../types';
import { Card } from '../components';
import { stateColor, STATE_LABEL } from '../format';
import type { SdState } from '../types';

const SUP_TYPES = new Set(['SENSOR_DOWN', 'SENSOR_UP', 'SENSOR_UNAVAILABLE', 'LATCH_CLEARED']);

export function Timeline({ events, status }: { events: SdEvent[]; status: Status | null }) {
  const changes = events.filter((e) => e.type === 'STATE_CHANGE');
  const marks = events.filter((e) => SUP_TYPES.has(e.type));
  if (!events.length) return <Card title="Recovery timeline"><div className="empty">No events received yet.</div></Card>;
  const t0 = events[0].t_ms;
  const tEnd = Math.max(status?.now_ms ?? 0, events[events.length - 1].t_ms, t0 + 1000);
  const span = tEnd - t0;
  const W = 1000;
  const x = (t: number) => ((t - t0) / span) * W;
  const segs = changes.map((e, i) => ({ state: e.to, from: e.t_ms, to: i + 1 < changes.length ? changes[i + 1].t_ms : tEnd, ev: e }));
  return (
    <div>
      <Card title="Recovery timeline" right={<span className="muted small">time relative to first event ({(span / 1000).toFixed(1)} s shown)</span>}>
        {!segs.length ? <div className="empty">No STATE_CHANGE events yet.</div> : (
          <svg viewBox={`0 0 ${W} 110`} className="timeline">
            {segs.map((s) => (
              <g key={s.ev.id}>
                <rect x={x(s.from)} y={20} width={Math.max(1, x(s.to) - x(s.from))} height={34} fill={stateColor(s.state).bg}>
                  <title>{`${s.state} from +${((s.from - t0) / 1000).toFixed(2)} s: ${s.ev.reason_text}`}</title>
                </rect>
              </g>
            ))}
            {marks.map((m, i) => (
              <g key={m.id}>
                <line x1={x(m.t_ms)} x2={x(m.t_ms)} y1={14} y2={62} className={m.type === 'SENSOR_UNAVAILABLE' ? 'mark bad' : 'mark'} />
                <text x={x(m.t_ms)} y={i > 0 && x(m.t_ms) - x(marks[i - 1].t_ms) < 40 && i % 2 === 1 ? 88 : 76} textAnchor="middle" className="axis">{m.type === 'SENSOR_DOWN' ? 'down' : m.type === 'SENSOR_UP' ? 'up' : m.type === 'SENSOR_UNAVAILABLE' ? 'LATCH' : 'reset'}</text>
              </g>
            ))}
            {[0, 0.25, 0.5, 0.75, 1].map((f) => (
              <text key={f} x={Math.min(W - 20, Math.max(20, f * W))} y={100} textAnchor="middle" className="axis">+{((f * span) / 1000).toFixed(1)} s</text>
            ))}
          </svg>
        )}
        <div className="legend">
          {(Object.keys(STATE_LABEL) as SdState[]).map((s) => <span key={s}><span className="lg" style={{ background: stateColor(s).bg }} />{STATE_LABEL[s]} </span>)}
        </div>
        {status?.sup && <p className="muted small">Supervisor: sensor restarts {status.sup.sensor_restarts}, controller restarts {status.sup.ctl_restarts}, latch {status.sup.latched ? 'LATCHED' : 'clear'}.</p>}
      </Card>
      <Card title="State changes">
        <table className="tbl"><thead><tr><th>+time</th><th>From</th><th>To</th><th>Reason</th><th>Rule</th></tr></thead><tbody>
          {changes.slice().reverse().map((e) => (
            <tr key={e.id}><td>+{((e.t_ms - t0) / 1000).toFixed(2)} s</td><td>{e.from}</td>
              <td><span className="chip" style={{ background: stateColor(e.to).bg }}>{e.to}</span></td>
              <td>{e.reason_text}</td><td>{e.rule ? `SR-${e.rule}` : '-'}</td></tr>
          ))}
        </tbody></table>
      </Card>
    </div>
  );
}
