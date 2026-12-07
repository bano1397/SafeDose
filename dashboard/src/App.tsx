import { useState } from 'react';
import { useLive } from './useLive';
import { Card, FlowChart, OverviewPanel } from './components';
import { Monitoring } from './views/Monitoring';
import { Controls } from './views/Controls';
import { FaultLab } from './views/FaultLab';
import { Timeline } from './views/Timeline';
import { Replay } from './views/Replay';
import { Audit } from './views/Audit';
import { stateColor } from './format';

const TABS = ['Overview', 'Live Monitoring', 'Safety Controls', 'Fault Injection Lab', 'Recovery Timeline', 'Incident Replay', 'Audit Log'] as const;
type Tab = typeof TABS[number];
const STALE_MS = 2000;

export function App() {
  const live = useLive();
  const [tab, setTab] = useState<Tab>('Overview');
  const linkUp = live.bridgeUp && live.link?.state === 'up';
  const age = live.statusRx ? live.now - live.statusRx : Infinity;
  const stale = !linkUp || age > STALE_MS;

  let banner = '';
  if (!live.bridgeUp) banner = 'Bridge not reachable (127.0.0.1:8787). Data shown is not live.';
  else if (live.link?.state !== 'up') banner = `Gateway link ${live.link?.state ?? 'unknown'}${live.link?.detail ? `: ${live.link.detail}` : ''}. Data shown is not live.`;
  else if (stale) banner = `No status for ${(age / 1000).toFixed(1)} s. Data shown is not live.`;

  return (
    <div className="app">
      <aside className="side">
        <div className="brand"><img src="/logo-wordmark.png" alt="SafeDose" /><span>fault-resilient infusion safety controller</span></div>
        <nav>
          {TABS.map((t) => <button key={t} className={t === tab ? 'nav on' : 'nav'} onClick={() => setTab(t)}>{t}</button>)}
        </nav>
        <div className="side-st">
          <span className="dot" style={{ background: stale ? '#9aa3ad' : stateColor(live.status?.state).bg }} />
          {stale ? 'not live' : live.status?.state ?? '-'}
        </div>
      </aside>
      <main className="main">
        {banner && <div className="conn">{banner}</div>}
        <h2 className="title">{tab}</h2>
        {tab === 'Overview' && <>
          <OverviewPanel status={live.status} stale={stale} />
          <Card title="Flow, last 60 s"><div className={stale ? 'stale' : ''}><FlowChart samples={live.samples} height={160} /></div></Card>
        </>}
        {tab === 'Live Monitoring' && <Monitoring status={live.status} samples={live.samples} stale={stale} />}
        {tab === 'Safety Controls' && <Controls status={live.status} stale={stale} linkUp={linkUp} />}
        {tab === 'Fault Injection Lab' && <FaultLab status={live.status} linkUp={linkUp} />}
        {tab === 'Recovery Timeline' && <Timeline events={live.events} status={live.status} />}
        {tab === 'Incident Replay' && <Replay />}
        {tab === 'Audit Log' && <Audit events={live.events} />}
      </main>
      <footer className="foot">Engineering simulation on QNX 8.0 (QEMU). Not a medical device.</footer>
    </div>
  );
}
