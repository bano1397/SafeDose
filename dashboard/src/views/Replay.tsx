import { useEffect, useMemo, useState, useRef } from 'react';
import type { Sample, SdEvent, Status } from '../types';
import { Card, FlowChart, OverviewPanel } from '../components';
import { sampleOf } from '../format';

interface Rec { rx_ms: number; msg: any }
interface Frame { status: Status; rx: number; evCount: number }

export function Replay() {
  const [list, setList] = useState<{ name: string; bytes: number; active: boolean }[]>([]);
  const [name, setName] = useState('');
  const [frames, setFrames] = useState<Frame[]>([]);
  const [events, setEvents] = useState<SdEvent[]>([]);
  const [idx, setIdx] = useState(0);
  const [playing, setPlaying] = useState(false);
  const [err, setErr] = useState('');

  const refresh = () => fetch('/api/recordings').then((r) => r.json()).then((j) => setList(j.recordings ?? [])).catch(() => setErr('Bridge unreachable'));
  useEffect(() => { refresh(); }, []);

  const loadSeq = useRef(0);
  const load = async (n: string) => {
    setErr(''); setPlaying(false); setName(n);
    const my = ++loadSeq.current;              // a slower earlier load must not overwrite a newer choice
    try {
      const text = await (await fetch(`/api/recordings/${encodeURIComponent(n)}`)).text();
      if (my !== loadSeq.current) return;
      const fr: Frame[] = []; const ev: SdEvent[] = []; const seen = new Set<string>();
      for (const line of text.split('\n')) {
        if (!line) continue;
        let r: Rec; try { r = JSON.parse(line); } catch { continue; }
        if (r.msg?.type === 'event' && r.msg.event) {
          const k = `${r.msg.event.id}:${r.msg.event.t_ms}`;
          if (!seen.has(k)) { seen.add(k); ev.push(r.msg.event); }
        } else if (r.msg?.type === 'status') fr.push({ status: r.msg, rx: r.rx_ms, evCount: ev.length });
      }
      setFrames(fr); setEvents(ev); setIdx(0);
      if (!fr.length) setErr('Recording has no status frames.');
    } catch { setErr('Could not load recording'); }
  };

  useEffect(() => {
    if (!playing) return;
    const t = setInterval(() => setIdx((i) => { if (i + 1 >= frames.length) { setPlaying(false); return i; } return i + 1; }), 200);
    return () => clearInterval(t);
  }, [playing, frames.length]);

  const cur = frames[idx];
  const samples = useMemo<Sample[]>(() => {
    if (!cur) return [];
    const out: Sample[] = [];
    for (let i = idx; i >= 0; i--) {
      const s = sampleOf(frames[i].status);
      if (!s) continue;
      if (out.length && (s.t > out[0].t || out[0].t - s.t > 60_000)) break;
      out.unshift(s);
    }
    return out;
  }, [frames, idx, cur]);
  const evAtPoint = cur ? events.slice(0, cur.evCount).slice(-8).reverse() : [];

  return (
    <div>
      <Card title="Incident replay" right={<button className="btn small" onClick={refresh}>Refresh list</button>}>
        <div className="row">
          <select value={name} onChange={(e) => e.target.value && load(e.target.value)}>
            <option value="">Select a recording...</option>
            {list.map((r) => <option key={r.name} value={r.name}>{r.name} ({(r.bytes / 1024).toFixed(0)} KB){r.active ? ' - recording now' : ''}</option>)}
          </select>
          {frames.length > 0 && <>
            <button className="btn" onClick={() => setPlaying((p) => !p)}>{playing ? 'Pause' : 'Play'}</button>
            <input type="range" className="grow" min={0} max={Math.max(0, frames.length - 1)} value={idx} onChange={(e) => { setPlaying(false); setIdx(Number(e.target.value)); }} />
            <span className="muted small">{cur ? new Date(cur.rx).toLocaleTimeString() : ''} ({idx + 1}/{frames.length})</span>
          </>}
        </div>
        {err && <div className="reply rej">{err}</div>}
        <p className="muted small">Replay shows recorded data only. Nothing here is live and no command can be sent from this view.</p>
      </Card>
      {cur && <>
        <div className="replaytag">REPLAY - recorded {new Date(cur.rx).toLocaleString()}</div>
        <OverviewPanel status={cur.status} stale={false} />
        <Card title="Flow at this point (recorded)"><FlowChart samples={samples} /></Card>
        <Card title="Latest events at this point">
          <table className="tbl compact"><tbody>{evAtPoint.map((e) => <tr key={`${e.id}:${e.t_ms}`}><td>#{e.id}</td><td>{e.type}</td><td>{e.from !== e.to ? `${e.from} -> ${e.to}` : ''}</td><td>{e.reason_text}</td><td>{e.rule ? `SR-${e.rule}` : ''}</td></tr>)}</tbody></table>
        </Card>
      </>}
    </div>
  );
}
