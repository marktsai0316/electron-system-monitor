/* Assemble Linux and Windows x64 ZIPs from a Linux x64 build host. */
'use strict'
const { spawnSync } = require('node:child_process')
const { createHash } = require('node:crypto')
const {
  chmodSync, closeSync, copyFileSync, cpSync, createReadStream, existsSync, mkdirSync, mkdtempSync,
  openSync, readSync, renameSync, writeFileSync
} = require('node:fs')
const { basename, dirname, isAbsolute, join, resolve } = require('node:path')
const pkg = require('../package.json')

const root = resolve(__dirname, '..')
const versionRE = /^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9.-]+)?$/
function run(command, args, cwd = root) {
  const result = spawnSync(command, args, { cwd, stdio: 'inherit' })
  if (result.error) throw new Error(command + ': ' + result.error.message)
  if (result.status !== 0) throw new Error(command + ' ' + args.join(' ') + ' failed (' + (result.signal ?? result.status) + ')')
}
function available(command, flag = '--version') {
  return spawnSync(command, [flag], { cwd: root, stdio: 'ignore' }).status === 0
}
function winCompiler() {
  const given = process.env.MINGW_CC
  if (given) {
    const path = isAbsolute(given) || !given.includes('/') ? given : resolve(root, given)
    if (!available(path)) throw new Error('MINGW_CC is not runnable: ' + path)
    return path
  }
  const installed = ['x86_64-w64-mingw32-clang', 'x86_64-w64-mingw32-gcc'].find(c => available(c))
  if (!installed) throw new Error('Install x86_64 LLVM MinGW and put it on PATH, or set MINGW_CC to the full compiler path.')
  return installed
}
async function sha(path) {
  const hash = createHash('sha256')
  for await (const chunk of createReadStream(path)) hash.update(chunk)
  return hash.digest('hex')
}
function header(path, bytes, offset) {
  const fd = openSync(path, 'r')
  const buffer = Buffer.alloc(bytes)
  try { if (readSync(fd, buffer, 0, bytes, offset) !== bytes) throw new Error('Truncated executable: ' + path) }
  finally { closeSync(fd) }
  return buffer
}
function checkExecutable(path, windows) {
  const head = header(path, 64, 0)
  if (windows) {
    if (head.toString('ascii', 0, 2) === 'MZ') {
      const pe = header(path, 26, head.readUInt32LE(60))
      if (pe.readUInt32LE(0) === 0x00004550 && pe.readUInt16LE(4) === 0x8664 &&
          pe.readUInt16LE(24) === 0x020b) return
    }
  } else if (head.readUInt32BE(0) === 0x7f454c46 && head[4] === 2 && head[5] === 1 &&
             head.readUInt16LE(18) === 62) return
  throw new Error('Executable is not ' + (windows ? 'Windows PE32+' : 'Linux ELF64') + ' x64: ' + path)
}
function embed(folder, exeName, collector, windows) {
  const executable = join(folder, exeName)
  checkExecutable(executable, windows)
  checkExecutable(collector, windows)
  const app = join(folder, 'resources', 'app')
  const bin = join(folder, 'resources', 'collector')
  mkdirSync(app, { recursive: true })
  mkdirSync(bin, { recursive: true })
  for (const dir of ['dist-ui', 'dist-desktop']) cpSync(join(root, dir), join(app, dir), { recursive: true })
  copyFileSync(collector, join(bin, basename(collector)))
  const { name, version, description, main } = pkg
  writeFileSync(join(app,'package.json'),
    JSON.stringify({ name, productName: 'System Monitor', version, description, main }, null, 2) + '\n')
  for (const file of ['dist-ui/index.html', 'dist-ui/system-monitor.spdx.json', main]) {
    if (!existsSync(join(app, file))) throw new Error('Missing packaged resource: ' + file)
  }
}
async function main() {
  if (process.platform !== 'linux' || process.arch !== 'x64') throw new Error('Run package:all on a Linux x64 host. Use npm run package for same-platform packaging.')
  if (!versionRE.test(pkg.version)) throw new Error('Invalid project version in package.json')
  for (const tool of ['npm','cmake','zip','unzip', ...(process.env.ELECTRON_WINDOWS_ZIP ? [] : ['curl'])]) {
    if (!available(tool, ['zip','unzip'].includes(tool) ? '-v' : '--version')) throw new Error('Missing required tool: ' + tool)
  }
  const compiler = winCompiler()
  const electronVersion = require('electron/package.json').version
  if (!versionRE.test(electronVersion)) throw new Error('Invalid installed Electron version')
  const runtimeFile = 'electron-v' + electronVersion + '-win32-x64.zip'
  const expected = require('electron/checksums.json')[runtimeFile]
  if (!/^[0-9a-f]{64}$/.test(expected ?? '')) throw new Error('No official SHA-256 for ' + runtimeFile)

  const destination = join(root, 'artifacts')
  mkdirSync(destination, { recursive: true })
  const work = mkdtempSync(join(destination, '.package-all-work-'))
  const runtime = process.env.ELECTRON_WINDOWS_ZIP ? resolve(root, process.env.ELECTRON_WINDOWS_ZIP) : join(work, runtimeFile)
  if (!process.env.ELECTRON_WINDOWS_ZIP) {
    run('curl', ['--fail','--location','--retry','2','--proto','=https','--max-time','300',
      'https://github.com/electron/electron/releases/download/v' + electronVersion + '/' + runtimeFile, '--output', runtime])
  }
  if (await sha(runtime) !== expected) throw new Error('SHA-256 mismatch for ' + runtimeFile + '; archive was not extracted.')
  console.log('Verified Electron Windows runtime SHA-256.')

  run('npm', ['run','build'])
  const linuxCollector = join(root, 'build-native', 'bin', 'monitor-collector')
  const windowsBuild = join(work, 'build-windows')
  run('cmake', ['-S','native','-B',windowsBuild,'-DCMAKE_BUILD_TYPE=Release','-DCMAKE_SYSTEM_NAME=Windows',
    '-DCMAKE_SYSTEM_PROCESSOR=x86_64','-DCMAKE_C_COMPILER=' + compiler])
  run('cmake', ['--build',windowsBuild,'--config','Release'])
  const winCollector = join(windowsBuild, 'bin', 'monitor-collector.exe')

  const stem = 'electron-system-monitor-' + pkg.version
  const linux = stem + '-linux-x64', windows = stem + '-windows-x64'
  const linuxDir = join(work, linux), windowsDir = join(work, windows)
  const linuxExecutable = require('electron')
  const linuxRuntime = dirname(linuxExecutable)
  const linuxVersion = require('node:fs').readFileSync(join(linuxRuntime,'version'),'utf8').trim().replace(/^v/,'')
  if (linuxVersion !== electronVersion) throw new Error('Installed Linux Electron runtime version mismatch')
  mkdirSync(linuxDir)
  cpSync(linuxRuntime, linuxDir, { recursive:true, filter: p => p !== linuxExecutable &&
    p !== join(linuxRuntime, 'resources', 'default_app.asar') })
  copyFileSync(linuxExecutable, join(linuxDir, 'system-monitor'))
  chmodSync(join(linuxDir, 'system-monitor'), 0o755)
  embed(linuxDir, 'system-monitor', linuxCollector, false)
  chmodSync(join(linuxDir,'resources','collector','monitor-collector'), 0o755)
  writeFileSync(join(linuxDir,'START-HERE.txt'), 'Extract the entire folder and run ./system-monitor from a Linux desktop session.\nKeep the bundled runtime files and resources directory together.\n')

  mkdirSync(windowsDir)
  run('unzip', ['-q',runtime,'-d',windowsDir,'-x','resources/default_app.asar'])
  renameSync(join(windowsDir,'electron.exe'), join(windowsDir,'SystemMonitor.exe'))
  embed(windowsDir, 'SystemMonitor.exe', winCollector, true)
  writeFileSync(join(windowsDir,'START-HERE.txt'), 'Extract the entire folder and open SystemMonitor.exe on Windows x64.\nKeep the bundled DLLs and resources directory together.\n')

  const names = [linux, windows]
  const hashes = []
  for (const name of names) {
    run('zip', ['-q','-1','-r',name + '.zip',name], work)
    run('unzip', ['-tq',name + '.zip'], work)
    hashes.push(await sha(join(work,name + '.zip')) + '  ' + name + '.zip')
  }
  const complete = mkdtempSync(join(destination, stem + '-release-'))
  for (const name of names) renameSync(join(work,name + '.zip'), join(complete,name + '.zip'))
  writeFileSync(join(complete,'SHA256SUMS'),hashes.join('\n')+'\n')
  console.log('\nPortable ZIPs and SHA256SUMS: ' + complete)
  console.log('Build staging files: ' + work)
}
main().catch(error => {
  console.error('package:all: ' + error.message)
  process.exitCode = 1
})
