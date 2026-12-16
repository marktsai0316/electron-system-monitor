import type { BrowserWindow } from 'electron'
import assert from 'node:assert/strict'
import { mkdirSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { setTimeout } from 'node:timers/promises'

export async function testWindow(win: BrowserWindow) {
  const read = <T,>(js: string) => win.webContents.executeJavaScript(js) as Promise<T>
  const wait = async (expr: string, label: string) => {
    for (let i = 0; i < 55; i++) {
      if (await read<boolean>(expr)) return
      await setTimeout(150)
    }
    throw new Error('GUI timed out: ' + label)
  }
  const dir = process.env.MONITOR_TEST_SCREENSHOT_DIR
  const snap = async (f: string) => {
    if (!dir) return
    mkdirSync(dir, { recursive: true })
    writeFileSync(join(dir, f), (await win.capturePage()).toPNG())
  }
  const click = (s: string) => read(`document.querySelector(${JSON.stringify(s)}).click()`)
  const cols = `getComputedStyle(document.querySelector('.metric-grid')).gridTemplateColumns.split(' ').length`
  await wait(`document.querySelector('[data-status="ready"]') && document.querySelector('.metric-value').textContent.includes('%')`, 'live native samples')
  assert.equal(await read('window.innerWidth'), 820)
  assert.equal(await read(cols), 2)
  assert.equal(await read('typeof require'), 'undefined')
  const time = await read<string>(`document.querySelector('time').textContent`)
  await wait(`document.querySelector('time').textContent !== ${JSON.stringify(time)}`, 'clock')
  await snap('01-wide-usage.png')
  await click('#tab-device')
  await wait(`document.querySelector('#pane-device').offsetHeight > 0`, 'Device Info')
  assert.equal(await read(`Array.from(document.querySelectorAll('#pane-device h2')).slice(0,3).map(e=>e.textContent).join('|')`),
    'Board Information|OS Information|CPU Information')
  await snap('02-wide-device.png')
  win.setContentSize(819, 760)
  await wait(`window.innerWidth === 819 && getComputedStyle(document.querySelector('.device-grid')).gridTemplateColumns.split(' ').length === 1`, '819 px single column')
  win.setContentSize(490, 600)
  await wait(`window.innerWidth === 490`, 'narrow content')
  const scroll = await read<number>(`(() => {const el = document.querySelector('#pane-device'); el.scrollTop=210; return el.scrollTop})()`)
  assert.ok(scroll > 0)
  await click('#tab-usage')
  await wait(`document.querySelector('#pane-usage').offsetHeight > 0`, 'System Usage')
  assert.equal(await read(cols), 1)
  await click('#tab-device')
  await wait(`document.querySelector('#pane-device').scrollTop === ${scroll}`, 'scroll retention')
  await snap('03-narrow-device.png')
  await click('#nav-about')
  await wait(`document.querySelector('#pane-about').innerText.includes('SPDX-2.3') &&
    document.querySelector('#pane-about').innerText.includes('Electron')`, 'About SBOM')
  await snap('04-narrow-about.png')
  await click('#nav-dashboard')
  await wait(`document.querySelector('#pane-device').scrollTop === ${scroll}`, 'scroll survives About')
  console.log('PASS: real native sampling, ticking clock, 820/819 breakpoint, tabs, scroll retention, main/renderer isolation and SPDX About')
}
