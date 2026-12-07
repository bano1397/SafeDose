import { useState } from 'react';
import type { Reply, Sample, Status } from './types';
import { milli, num, rule, stateColor, STATE_LABEL, whyLines } from './format';
import { sendCmd } from './api';

export function Card(props: { title: string; children: React.ReactNode; className?: string; right?: React.ReactNode }) {
  return (
    <section className={`card ${props.className ?? ''}`}>
      <header className="card-h"><h3>{props.title}</h3>{props.right}</header>
      {props.children}
    </section>
  );
}

export function Stat(props: { label: string; value: React.ReactNode; unit?: string }) {
  return (
    <div className="stat">
      <div className="stat-l">{props.label}</div>
      <div className="stat-v">{props.value}{props.unit && <span className="unit"> {props.unit}</span>}</div>
    </div>
  );
}

export function StateBanner({ status, stale }: { status: Status | null; stale: boolean }) {
  const st = status?.ctl_alive ? status.state : undefined;
  const c = stateColor(stale ? undefined : st);
  return (
    <div className="banner" style={{ background: c.bg, color: c.fg }}>
      <div>
        <div className="banner-k">Controller state{stale ? ' (not live)' : ''}</div>
        <div className="banner-s">{st ? STATE_LABEL[st] ?? st : status ? 'Controller unavailable' : 'No data'}</div>
      </div>
      <div className="banner-r">
        <div>{status?.last_reason_text || status?.last_reason || ''}</div>
        <div className="banner-rule">{status?.last_rule ? `Safety rule ${rule(status.last_rule)}` : ''}</div>
      </div>
    </div>
  );
}

/** Rolling flow chart, plain SVG. Values are mL/h x1000; t is controller now_ms. */
export function FlowChart({ samples, windowMs = 60_000, height = 220 }: { samples: Sample[]; windowMs?: number; height?: number }) {
  const W = 760, H = height, L = 46, R = 10, T = 10, B = 26;
  if (samples.length < 2) return <div className="empty">Waiting for samples...</div>;
  const tEnd = samples[samples.length - 1].t, tStart = tEnd - windowMs;
  const maxV = Math.max(10_000, ...samples.map((s) => Math.max(s.a, s.b, s.pump))) * 1.1;
  const x = (t: number) => L + ((t - tStart) / windowMs) * (W - L - R);
  const y = (v: number) => T + (1 - Math.max(0, v) / maxV) * (H - T - B);
  const path = (k: 'a' | 'b' | 'pump') => samples.map((s, i) => `${i ? 'L' : 'M'}${x(s.t).toFixed(1)},${y(s[k]).toFixed(1)}`).join('');
  const ticks = [0, 0.25, 0.5, 0.75, 1].map((f) => f * maxV);
  return (
    <div>
      <svg viewBox={`0 0 ${W} ${H}`} className="chart" role="img" aria-label="Flow chart">
        {ticks.map((v) => (
          <g key={v}>
            <line x1={L} x2={W - R} y1={y(v)} y2={y(v)} className="grid" />
            <text x={L - 6} y={y(v) + 4} textAnchor="end" className="axis">{(v / 1000).toFixed(0)}</text>
          </g>
        ))}
        {[0, 15, 30, 45, 60].map((s) => (
          <text key={s} x={x(tEnd - s * 1000)} y={H - 8} textAnchor="middle" className="axis">{s ? `-${s}s` : 'now'}</text>
        ))}
        <path d={path('pump')} className="ln pump" />
        <path d={path('a')} className="ln fa" />
        <path d={path('b')} className="ln fb" />
      </svg>
      <div className="legend"><span className="lg fa" />Sensor A <span className="lg fb" />Sensor B <span className="lg pump" />Pump rate <span className="muted">(mL/h)</span></div>
    </div>
  );
}

export function OverviewPanel({ status, stale }: { status: Status | null; stale: boolean }) {
  const s = status;
  const vtbi = s?.vtbi_milli ?? 0, del = s?.delivered_ul ?? 0;
  const pct = vtbi > 0 ? Math.min(100, (del / vtbi) * 100) : 0;
  const sup = s?.sup;
  return (
    <div className={stale ? 'stale' : ''}>
      <StateBanner status={s} stale={stale} />
      <div className="grid3">
        <Card title="Pump">
          <Stat label="Pump rate" value={milli(s?.pump_rate_milli)} unit="mL/h" />
          <Stat label="Requested rate" value={milli(s?.rate_milli)} unit="mL/h" />
          <Stat label="Infusing" value={s?.infusing ? 'Yes' : s ? 'No' : '-'} />
        </Card>
        <Card title="Flow sensors">
          <Stat label="Sensor A" value={milli(s?.flow_a_milli)} unit="mL/h" />
          <Stat label="Sensor B" value={milli(s?.flow_b_milli)} unit="mL/h" />
          <Stat label="Sensor link" value={s ? (s.sensor_link ? 'Connected' : 'Lost') : '-'} />
        </Card>
        <Card title="Dose progress">
          <Stat label="Delivered / VTBI" value={`${milli(del, 2)} / ${milli(vtbi, 2)}`} unit="mL" />
          <div className="bar"><div className="bar-f" style={{ width: `${pct}%` }} /></div>
          <div className="muted small">{vtbi > 0 ? `${pct.toFixed(0)} %` : 'No dose programmed'}</div>
        </Card>
      </div>
      <div className="grid2">
        <Card title="Why is the system in this state?">
          <ol className="why">{whyLines(s).filter(Boolean).map((l, i) => <li key={i}>{l}</li>)}</ol>
        </Card>
        <Card title="Supervisor">
          {s?.sup_alive && sup ? (
            <div className="kv">
              <span>Sensor driver</span><b>{sup.sensor_alive ? `alive (pid ${sup.sensor_pid})` : 'down'}</b>
              <span>Controller</span><b>{sup.ctl_alive ? `alive (pid ${sup.ctl_pid})` : 'down'}</b>
              <span>Sensor restarts</span><b>{sup.sensor_restarts} ({sup.failures_in_window}/{sup.max_restarts} in {sup.window_ms / 1000} s window)</b>
              <span>Controller restarts</span><b>{sup.ctl_restarts}</b>
              <span>Hang detections</span><b>{sup.hang_detections}</b>
              <span>Restart latch</span><b className={sup.latched ? 'bad' : ''}>{sup.latched ? 'LATCHED (sensor unavailable)' : 'clear'}</b>
              <span>Last action</span><b>{sup.last_action || '-'}</b>
            </div>
          ) : <div className="empty">Supervisor not reachable.</div>}
        </Card>
      </div>
    </div>
  );
}

export function useCommand() {
  const [last, setLast] = useState<{ label: string; reply?: Reply; error?: string; at: number } | null>(null);
  const [busy, setBusy] = useState(false);
  const run = async (label: string, body: Record<string, unknown>) => {
    setBusy(true);
    const r = await sendCmd(body);
    setBusy(false);
    setLast('error' in r ? { label, error: r.error, at: Date.now() } : { label, reply: r, at: Date.now() });
  };
  return { last, busy, run };
}

export function ReplyLine({ last }: { last: ReturnType<typeof useCommand>['last'] }) {
  if (!last) return <div className="reply muted">No command sent yet.</div>;
  const t = new Date(last.at).toLocaleTimeString();
  if (last.error) return <div className="reply rej">{t} {last.label}: not sent ({last.error})</div>;
  const r = last.reply!;
  return (
    <div className={`reply ${r.result === 'ACCEPTED' ? 'acc' : 'rej'}`}>
      {t} {last.label}: <b>{r.result}</b> ({r.reason}){r.source === 'bridge' ? ' - from bridge' : ''}
    </div>
  );
}

export { num };
