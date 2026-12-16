import { app, BrowserWindow, ipcMain, Menu, net, protocol, session } from 'electron'
import { readFileSync } from 'node:fs'
import { join, resolve, sep } from 'node:path'
import { pathToFileURL } from 'node:url'
import { Collector } from './collector.cjs'
import { testWindow } from './selftest.cjs'
import type { About } from '../shared/model.cjs'

const origin = 'app://monitor'
protocol.registerSchemesAsPrivileged([{ scheme: 'app', privileges: { standard: true, secure: true } }])
let collector: Collector | null = null
const selfTest = process.argv.includes('--self-test')
const create = async () => {
  const view = resolve(app.getAppPath(), 'dist-ui')
  const collectorPath = join(app.isPackaged ? process.resourcesPath : app.getAppPath(),
    ...(app.isPackaged ? ['collector'] : ['build-native', 'bin']),
    process.platform === 'win32' ? 'monitor-collector.exe' : 'monitor-collector')
  protocol.handle('app', req => {
    try {
      const u = new URL(req.url)
      if (u.host !== 'monitor' || req.method !== 'GET') return new Response(null, { status: 403 })
      const pathname = decodeURIComponent(u.pathname)
      const path = resolve(view, '.' + (pathname === '/' ? '/index.html' : pathname))
      if (!path.startsWith(view + sep)) return new Response(null, { status: 403 })
      return net.fetch(pathToFileURL(path).href)
    } catch { return new Response(null, { status: 400 }) }
  })
  session.defaultSession.setPermissionRequestHandler((_web, _permission, callback) => callback(false))
  session.defaultSession.setPermissionCheckHandler(() => false)
  if (process.platform !== 'darwin') Menu.setApplicationMenu(null)
  const window = new BrowserWindow({
    title: 'System Monitor', width: 820, height: 760, minWidth: 440, minHeight: 540,
    useContentSize: true, backgroundColor: '#0c1526', show: false,
    webPreferences: { preload: join(__dirname, 'preload.cjs'), contextIsolation: true,
      sandbox: true, nodeIntegration: false, webSecurity: true, webviewTag: false }
  })
  window.webContents.setWindowOpenHandler(() => ({ action: 'deny' }))
  window.webContents.on('will-navigate', e => e.preventDefault())
  window.webContents.on('will-redirect', e => e.preventDefault())
  window.webContents.on('will-attach-webview', e => e.preventDefault())
  const knownFrame = (event: Electron.IpcMainInvokeEvent) => {
    if (event.sender !== window.webContents || event.senderFrame !== window.webContents.mainFrame ||
        event.senderFrame?.url !== origin + '/index.html') throw new Error('Rejected IPC sender')
  }
  collector = new Collector(collectorPath)
  let sbom: About['sbom'] = null
  try { sbom = JSON.parse(readFileSync(join(view, 'system-monitor.spdx.json'), 'utf8')) }
  catch { console.error('SBOM unavailable') }
  const about = { app: app.getVersion(), electron: process.versions.electron, chromium: process.versions.chrome,
    node: process.versions.node, platform: process.platform + ' ' + process.arch, sbom }
  ipcMain.handle('monitor:read', event => { knownFrame(event); return collector?.state })
  ipcMain.handle('monitor:about', event => { knownFrame(event); return about })
  window.once('ready-to-show', () => window.show())
  await window.loadURL(origin + '/index.html')
  if (selfTest) {
    await testWindow(window)
    app.quit()
  }
}
app.once('window-all-closed', () => app.quit())
app.on('before-quit', () => collector?.stop())
app.whenReady().then(create).catch(e => { console.error(e); app.exit(1) })
