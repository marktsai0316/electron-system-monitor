export type Capacity = { used: number; total: number; percent: number }
export type Snapshot = {
  schema: 1; cpuUsage: number | null; memory: Capacity | null; storage: Capacity | null;
  board: { manufacturer: string; model: string; firmware: string; biosDate: string };
  os: { distribution: string; kernel: string; arch: string };
  cpu: { vendor: string; model: string; physical: number; logical: number };
  gpus: { vendor: string; model: string; vram: number | null; usage: number | null }[];
  dimms: { slot: string; vendor: string; state: 'empty' | 'present' | 'unknown' }[];
}
export type MonitorState = { snapshot: Snapshot | null; status: 'connecting' | 'ready' | 'unavailable'; updatedAt: number | null }
export type Component = { name: string; versionInfo?: string; licenseDeclared?: string; primaryPackagePurpose?: string }
export type About = {
  app: string; electron: string; chromium: string; node: string; platform: string;
  sbom: { spdxVersion: string; packages: Component[] } | null
}
export type MonitorAPI = { read: () => Promise<MonitorState>; about: () => Promise<About> }
const record = (v: unknown): v is Record<string, unknown> => typeof v === 'object' && v !== null && !Array.isArray(v)
const count = (v: unknown): v is number => typeof v === 'number' && Number.isSafeInteger(v) && v >= 0
const percent = (v: unknown): boolean => count(v) && v <= 100
const str = (v: unknown): boolean => typeof v === 'string' && v.length <= 512
const fields = (v: unknown, keys: string[]): boolean => record(v) && keys.every(k => str(v[k]))
const capacity = (v: unknown): boolean => v === null || (record(v) && count(v.used) && count(v.total) &&
  v.total > 0 && v.used <= v.total && percent(v.percent))
export function parseSnapshot(line: string): Snapshot | null {
  if (line.length > 65536) return null
  let x: unknown
  try { x = JSON.parse(line) } catch { return null }
  if (!record(x) || x.schema !== 1 || !(x.cpuUsage === null || percent(x.cpuUsage)) ||
      !capacity(x.memory) || !capacity(x.storage) ||
      !fields(x.board, ['manufacturer','model','firmware','biosDate']) ||
      !fields(x.os, ['distribution','kernel','arch']) ||
      !record(x.cpu) || !fields(x.cpu, ['vendor','model']) || !count(x.cpu.physical) || !count(x.cpu.logical) ||
      !Array.isArray(x.gpus) || x.gpus.length > 8 || !x.gpus.every(v => record(v) && fields(v,['vendor','model']) &&
          (v.vram === null || count(v.vram)) && (v.usage === null || percent(v.usage))) ||
      !Array.isArray(x.dimms) || x.dimms.length > 16 || !x.dimms.every(v => record(v) && fields(v,['slot','vendor']) &&
          (v.state === 'empty' || v.state === 'unknown' || v.state === 'present'))) return null
  return x as Snapshot
}
