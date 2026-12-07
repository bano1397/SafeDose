import { useEffect, useRef, useState } from 'react';
import type { Link, Reply, Sample, SdEvent, Status } from './types';
import { sampleOf } from './format';

const WINDOW_MS = 60_000;
const MAX_EVENTS = 500;

export interface Live {
  bridgeUp: boolean;
  link: Link | null;
  status: Status | null;
  statusRx: number;            // Date.now() when the last status arrived (0 = never)
  samples: Sample[];
  events: SdEvent[];
  replies: Reply[];
}

export function useLive(): Live & { now: number } {
  const [live, setLive] = useState<Live>({ bridgeUp: false, link: null, status: null, statusRx: 0, samples: [], events: [], replies: [] });
  const [now, setNow] = useState(Date.now());
  const ref = useRef(live);
  ref.current = live;

  useEffect(() => {
    const es = new EventSource('/api/stream');
    let pending: Partial<Live> | null = null;
    let samples: Sample[] = [];
    let events: SdEvent[] = [];
    const seen = new Set<string>();
    const addEvent = (e: SdEvent) => {
      const k = `${e.id}:${e.t_ms}`;
      if (seen.has(k)) return;
      seen.add(k);
      events = [...events, e].slice(-MAX_EVENTS);
    };
    const flush = () => { if (pending) { const p = pending; pending = null; setLive((l) => ({ ...l, ...p })); } };
    const timer = setInterval(() => { flush(); setNow(Date.now()); }, 250);

    es.onopen = () => { pending = { ...(pending ?? {}), bridgeUp: true }; };
    es.onerror = () => { pending = { ...(pending ?? {}), bridgeUp: false }; };
    es.onmessage = (m) => {
      let msg: any;
      try { msg = JSON.parse(m.data); } catch { return; }
      switch (msg.type) {
        case 'snapshot':
          for (const e of msg.events ?? []) addEvent(e);
          pending = { ...(pending ?? {}), bridgeUp: true, link: msg.link, events };
          break;
        case 'link':
          pending = { ...(pending ?? {}), link: { state: msg.state, since: msg.since, detail: msg.detail, attempts: msg.attempts } };
          break;
        case 'status': {
          const s = sampleOf(msg);
          if (s) {
            // controller restart resets its clock: start a fresh window
            if (samples.length && s.t < samples[samples.length - 1].t) samples = [];
            samples = [...samples, s].filter((x) => x.t >= s.t - WINDOW_MS);
          }
          pending = { ...(pending ?? {}), status: msg, statusRx: Date.now(), samples };
          break;
        }
        case 'event':
          addEvent(msg.event);
          pending = { ...(pending ?? {}), events };
          break;
        case 'reply':
          pending = { ...(pending ?? {}), replies: [...ref.current.replies, msg].slice(-20) };
          break;
      }
    };
    return () => { clearInterval(timer); es.close(); };
  }, []);

  return { ...live, now };
}
