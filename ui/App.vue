<script setup lang="ts">
import { computed, nextTick, onMounted, onUnmounted, ref } from 'vue'
import type { About, Capacity, MonitorState } from '../shared/model.cjs'
const page = ref<'dashboard' | 'about'>('dashboard')
const tab = ref<'usage' | 'device'>('usage')
const time = ref(new Date())
const state = ref<MonitorState>({ snapshot: null, status: 'connecting', updatedAt: null })
const about = ref<About | null>(null)
const data = computed(() => state.value.snapshot)
const width = ref(window.innerWidth)
const wide = computed(() => width.value >= 820)
const clock = computed(() => time.value.toLocaleTimeString('en-GB', { hour12: false }))
const date = computed(() => {
  const d = time.value
  return [d.getFullYear(), d.getMonth() + 1, d.getDate()].map(n => String(n).padStart(2,'0')).join('-')
})
let timer: ReturnType<typeof setInterval>
let reading = false
let active = true
const resize = () => { width.value = window.innerWidth }
async function refresh() {
  time.value = new Date()
  if (reading) return
  reading = true
  try { const next = await window.monitor.read(); if (active) state.value = next }
  catch { if (active) state.value = { snapshot: null, status: 'unavailable', updatedAt: null } }
  finally { reading = false }
}
onMounted(() => {
  window.addEventListener('resize', resize)
  timer = setInterval(refresh, 1000)
  void refresh()
  if (window.monitor) void window.monitor.about().then(x => { if (active) about.value = x }).catch(() => {})
})
onUnmounted(() => { active = false; clearInterval(timer); window.removeEventListener('resize', resize) })
async function handleKeys(e: KeyboardEvent) {
  if (!['ArrowLeft', 'ArrowRight', 'Home', 'End'].includes(e.key)) return
  e.preventDefault()
  tab.value = e.key === 'Home' ? 'usage' : e.key === 'End' ? 'device' : tab.value === 'usage' ? 'device' : 'usage'
  await nextTick()
  document.getElementById('tab-' + tab.value)?.focus()
}
function bytes(n: number) {
  const i = n > 0 ? Math.min(Math.floor(Math.log(n) / Math.log(1024)), 4) : 0
  return (n / 1024 ** i).toFixed(i === 0 ? 0 : 1) + ' ' + ['B','KiB','MiB','GiB','TiB'][i]
}
const amount = (v: Capacity | null | undefined) => v == null ? 'Unavailable' : bytes(v.used) + ' / ' + bytes(v.total)
const rows = computed(() => {
  const s = data.value
  const rows = [{ name: 'CPU', key: 'cpu', detail: s?.cpu.model ?? 'Processor', percent: s?.cpuUsage ?? null }]
  for (const [i, g] of (s?.gpus ?? []).entries()) rows.push({ name: 'GPU ' + (i + 1), key: 'gpu-' + i, detail: g.model, percent: g.usage })
  if (!s?.gpus.length) rows.push({ name: 'GPU', key: 'gpu-none', detail: 'No readable adapter', percent: null })
  rows.push({ name: 'Memory', key: 'memory', detail: amount(s?.memory), percent: s?.memory?.percent ?? null },
            { name: 'Storage', key: 'storage', detail: amount(s?.storage), percent: s?.storage?.percent ?? null })
  return rows
})
const val = (x: string | number | null | undefined) => x || 'Unavailable'
</script>

<template>
<div class="shell" :class="{wide}">
  <aside class="rail">
    <div class="brand"><span aria-hidden="true" class="mark">▥</span><span v-if="wide">Monitor</span></div>
    <nav aria-label="Primary">
      <button id="nav-dashboard" :aria-current="page === 'dashboard' ? 'page' : undefined" @click="page = 'dashboard'">
        <span aria-hidden="true" class="ico">▦</span><span>Dashboard</span>
      </button>
      <button id="nav-about" :aria-current="page === 'about' ? 'page' : undefined" @click="page = 'about'">
        <span aria-hidden="true" class="ico">ⓘ</span><span>About</span>
      </button>
    </nav>
  </aside>
  <main class="main">
    <header class="mast"><div><p class="eyebrow">SYSTEM MONITOR</p><h1>{{ page === 'dashboard' ? 'Dashboard' : 'About' }}</h1></div>
      <div class="clock"><time :datetime="date + 'T' + clock">{{ clock }}</time><span>{{ date }}</span></div>
    </header>
    <div v-show="page === 'dashboard'" class="tabbar" role="tablist" aria-label="Dashboard views" @keydown="handleKeys">
      <button id="tab-usage" role="tab" aria-controls="pane-usage" :aria-selected="tab === 'usage'" :tabindex="tab === 'usage' ? 0 : -1" @click="tab = 'usage'">System Usage</button>
      <button id="tab-device" role="tab" aria-controls="pane-device" :aria-selected="tab === 'device'" :tabindex="tab === 'device' ? 0 : -1" @click="tab = 'device'">Device Info</button>
    </div>
    <section v-show="page === 'dashboard' && tab === 'usage'" id="pane-usage" class="pane" role="tabpanel" aria-labelledby="tab-usage" tabindex="0">
      <div class="section-head"><h2>Live Usage</h2><span class="status" :data-status="state.status">{{ state.status === 'ready' ? 'Local · 1 s' : state.status === 'connecting' ? 'Connecting…' : 'Collector unavailable' }}</span></div>
      <div class="metric-grid">
        <article v-for="m in rows" :key="m.key" class="card metric">
          <div class="metric-header"><h3>{{ m.name }}</h3><span class="metric-value">{{ m.percent === null ? 'Unavailable' : m.percent + '%' }}</span></div>
          <p>{{ m.detail }}</p>
          <progress v-if="m.percent !== null" :value="m.percent" max="100" :aria-label="m.name + ' utilization'" />
          <span v-else class="missingbar" aria-hidden="true" />
        </article>
      </div>
      <p class="note">GPU usage is utilization, not VRAM occupancy. Storage reflects the system volume.</p>
    </section>
    <section v-show="page === 'dashboard' && tab === 'device'" id="pane-device" class="pane" role="tabpanel" aria-labelledby="tab-device" tabindex="0">
      <div class="device-grid">
        <div class="stack">
          <article class="card"><h2>Board Information</h2><dl>
            <dt>Manufacturer</dt><dd>{{ val(data?.board.manufacturer) }}</dd>
            <dt>Board model</dt><dd>{{ val(data?.board.model) }}</dd>
            <dt>BIOS / UEFI</dt><dd>{{ val(data?.board.firmware) }}</dd>
            <dt>BIOS Build Date</dt><dd>{{ val(data?.board.biosDate) }}</dd>
          </dl></article>
          <article class="card"><h2>OS Information</h2><dl>
            <dt>Operating system</dt><dd>{{ val(data?.os.distribution) }}</dd>
            <dt>Kernel / Build</dt><dd>{{ val(data?.os.kernel) }}</dd>
            <dt>Architecture</dt><dd>{{ val(data?.os.arch) }}</dd>
          </dl></article>
        </div>
        <div class="stack">
          <article class="card"><h2>CPU Information</h2><dl>
            <dt>Vendor</dt><dd>{{ val(data?.cpu.vendor) }}</dd>
            <dt>Model</dt><dd>{{ val(data?.cpu.model) }}</dd>
            <dt>Physical cores</dt><dd>{{ val(data?.cpu.physical) }}</dd>
            <dt>Logical processors</dt><dd>{{ val(data?.cpu.logical) }}</dd>
          </dl></article>
          <article class="card"><h2>GPU Information</h2>
            <p v-if="!data?.gpus.length">Unavailable</p>
            <dl v-for="(g, i) in data?.gpus" :key="i">
              <dt>GPU {{ i + 1 }}</dt><dd>{{ g.model }}</dd>
              <dt>Vendor</dt><dd>{{ g.vendor }}</dd>
              <dt>Dedicated VRAM</dt><dd>{{ g.vram === null ? 'Unavailable' : bytes(g.vram) }}</dd>
            </dl>
          </article>
          <article class="card"><h2>DRAM Modules</h2>
            <p v-if="!data?.dimms.length">Unavailable</p>
            <ul v-else class="dimm-list"><li v-for="(d, i) in data.dimms" :key="i"><span>{{ d.slot }}</span><span>{{ d.state === 'empty' ? 'Empty' : d.vendor }}</span></li></ul>
          </article>
        </div>
      </div>
    </section>
    <section v-show="page === 'about'" id="pane-about" class="pane" aria-label="About" tabindex="0">
      <div class="stack">
        <article class="card"><h2>Build &amp; Runtime</h2><dl>
          <dt>Application</dt><dd>{{ val(about?.app) }}</dd>
          <dt>Platform</dt><dd>{{ val(about?.platform) }}</dd>
          <dt>Electron</dt><dd>{{ val(about?.electron) }}</dd>
          <dt>Chromium</dt><dd>{{ val(about?.chromium) }}</dd>
          <dt>Node.js</dt><dd>{{ val(about?.node) }}</dd>
        </dl></article>
        <article class="card"><h2>Software Bill of Materials</h2>
          <p class="note">{{ about?.sbom?.spdxVersion ?? 'Unavailable' }} · Bundled components · Not a vulnerability scan</p>
          <ul v-if="about?.sbom" class="components"><li v-for="p in about.sbom.packages" :key="p.name">
            <strong>{{ p.name }}</strong><span>{{ p.versionInfo ?? 'Unspecified' }}</span><span>{{ p.licenseDeclared ?? 'NOASSERTION' }}</span><span>{{ p.primaryPackagePurpose }}</span>
          </li></ul>
        </article>
      </div>
    </section>
  </main>
</div>
</template>
