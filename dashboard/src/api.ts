import type { Reply } from './types';

export async function sendCmd(body: Record<string, unknown>): Promise<Reply | { error: string }> {
  try {
    const r = await fetch('/api/cmd', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
    const j = await r.json();
    if (!r.ok) return { error: j.error ?? `HTTP ${r.status}` };
    return j as Reply;
  } catch (e) {
    return { error: `Bridge unreachable (${(e as Error).name})` };
  }
}
