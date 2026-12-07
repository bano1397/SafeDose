import type { SdState, Status, Sample } from './types';

export const STATE_COLORS: Record<string, { bg: string; fg: string; soft: string }> = {
  READY: { bg: '#1f8a4c', fg: '#fff', soft: '#e6f4ec' },
  WARNING: { bg: '#c77700', fg: '#fff', soft: '#fdf1dc' },
  SAFE_HOLD: { bg: '#c62828', fg: '#fff', soft: '#fbe7e7' },
  RECOVERY_PENDING: { bg: '#1e63b5', fg: '#fff', soft: '#e3edf9' },
  RECOVERY_VALIDATION: { bg: '#2f7fd1', fg: '#fff', soft: '#e5f0fb' },
  AWAITING_ACK: { bg: '#6a3fb5', fg: '#fff', soft: '#efe8f9' },
  INITIALIZING: { bg: '#5f6b7a', fg: '#fff', soft: '#eef0f3' },
  SHUTDOWN: { bg: '#37404a', fg: '#fff', soft: '#e9ebee' },
};
export const stateColor = (s?: string) => STATE_COLORS[s ?? ''] ?? { bg: '#8a94a0', fg: '#fff', soft: '#f0f2f4' };

export const STATE_LABEL: Record<SdState, string> = {
  INITIALIZING: 'Initializing', READY: 'Ready', WARNING: 'Warning', SAFE_HOLD: 'Safe hold',
  RECOVERY_PENDING: 'Recovery pending', RECOVERY_VALIDATION: 'Recovery validation',
  AWAITING_ACK: 'Awaiting operator ACK', SHUTDOWN: 'Shutdown',
};

/** mL/h x1000 -> "12.345" */
export const milli = (v?: number, digits = 1) => (typeof v === 'number' ? (v / 1000).toFixed(digits) : '-');
export const num = (v?: number) => (typeof v === 'number' ? String(v) : '-');
export const rule = (r?: number) => (r ? `SR-${r}` : '-');

export function sampleOf(s: Status): Sample | null {
  if (typeof s.now_ms !== 'number') return null;
  return { t: s.now_ms, a: s.flow_a_milli ?? 0, b: s.flow_b_milli ?? 0, pump: s.pump_rate_milli ?? 0 };
}

/** Three short lines explaining the current state, built only from live fields. */
export function whyLines(s: Status | null): string[] {
  if (!s || !s.ctl_alive || !s.state) return ['No controller status is available.', '', ''];
  const l1 = `State is ${STATE_LABEL[s.state] ?? s.state}.`;
  const l2 = s.last_reason
    ? `Last reason: ${s.last_reason_text || s.last_reason}${s.last_rule ? ` (rule ${rule(s.last_rule)})` : ''}.`
    : 'No reason recorded yet.';
  let l3 = '';
  switch (s.state) {
    case 'SAFE_HOLD': l3 = 'Pump is held at zero until the sensor recovers and passes validation.'; break;
    case 'RECOVERY_VALIDATION': l3 = `Validating sensor: ${num(s.valid_run)} of ${num(s.validation_target)} consecutive valid samples.`; break;
    case 'RECOVERY_PENDING': l3 = 'Waiting for a restarted sensor to deliver fresh samples.'; break;
    case 'AWAITING_ACK': l3 = 'Sensor validated. An operator acknowledgement is required before dosing.'; break;
    case 'WARNING': l3 = 'New dose requests are rejected while in WARNING (SR-7).'; break;
    case 'READY': l3 = s.infusing ? `Infusing at ${milli(s.pump_rate_milli)} mL/h.` : 'Idle. A dose can be started.'; break;
    default: l3 = '';
  }
  return [l1, l2, l3];
}

export function toCsv(rows: Record<string, unknown>[], cols: string[]): string {
  const esc = (v: unknown) => {
    let t = v === undefined || v === null ? '' : String(v);
    if (/^[=+\-@\t\r]/.test(t)) t = `'${t}`;   // neutralise spreadsheet formulas (CSV injection)
    return /[",\n]/.test(t) ? `"${t.replace(/"/g, '""')}"` : t;
  };
  return [cols.join(','), ...rows.map((r) => cols.map((c) => esc(r[c])).join(','))].join('\n');
}

export function download(name: string, text: string, type: string) {
  const url = URL.createObjectURL(new Blob([text], { type }));
  const a = document.createElement('a');
  a.href = url; a.download = name; a.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}
