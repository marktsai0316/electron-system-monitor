/* Assemble an unpacked, same-platform application from the pinned Electron runtime. */
const { cpSync, mkdirSync, mkdtempSync, copyFileSync, writeFileSync, existsSync } = require('node:fs')
const { basename, dirname, join, resolve } = require('node:path')

const root = resolve(__dirname, '..')
const electron = require('electron')
const electronDir = dirname(electron)
const win = process.platform === 'win32'
if (!win && process.platform !== 'linux') throw new Error('Only Windows and Linux are supported')
const collector = win ? 'monitor-collector.exe' : 'monitor-collector'
const inputs = ['dist-ui/index.html', 'dist-desktop/desktop/main.cjs', 'build-native/bin/' + collector]
if (inputs.some(f => !existsSync(join(root, f)))) throw new Error('Run npm run build first')
const parent = join(root, 'artifacts')
mkdirSync(parent, {recursive:true})
const out = mkdtempSync(join(parent, 'system-monitor-' + process.platform + '-' + process.arch + '-'))
cpSync(electronDir, out, {recursive:true, filter: p => p !== electron && !(basename(p) === 'default_app.asar' &&
  p === join(electronDir,'resources','default_app.asar'))})
const exe = win ? 'SystemMonitor.exe' : 'system-monitor'
copyFileSync(electron, join(out, exe))
if (!win) require('node:fs').chmodSync(join(out,exe), 0o755)
const app = join(out,'resources','app')
mkdirSync(app,{recursive:true})
mkdirSync(join(out,'resources','collector'),{recursive:true})
for (const dir of ['dist-ui','dist-desktop']) cpSync(join(root,dir),join(app,dir),{recursive:true})
copyFileSync(join(root,'build-native','bin',collector),join(out,'resources','collector',collector))
const {name, version, description, main} = require('../package.json')
writeFileSync(join(app,'package.json'),JSON.stringify({name,productName:'System Monitor',version,description,main},null,2)+'\n')
console.log(join(out,exe))
