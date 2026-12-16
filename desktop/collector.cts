import { spawn, type ChildProcessWithoutNullStreams } from 'node:child_process'
import { parseSnapshot, type MonitorState } from '../shared/model.cjs'

export class Collector {
  state: MonitorState = { status: 'connecting', snapshot: null, updatedAt: null }
  private child: ChildProcessWithoutNullStreams | null = null
  private pendingAt = 0
  private retryAt = 0
  private timer: NodeJS.Timeout
  constructor(private readonly path: string) {
    this.timer = setInterval(() => this.tick(), 1000)
    this.tick()
  }
  stop() {
    clearInterval(this.timer)
    const child = this.child
    this.child = null
    child?.stdin.end()
    child?.kill()
  }
  private tick() {
    if (this.child === null && Date.now() >= this.retryAt) {
      try { this.start() } catch { this.fail() }
    }
    if (this.child === null) return
    if (this.pendingAt && Date.now() - this.pendingAt > 6000) { this.fail(); return }
    if (!this.pendingAt) {
      this.pendingAt = Date.now()
      this.child.stdin.write('sample\n')
    }
  }
  private start() {
    const child = spawn(this.path, [], { windowsHide: true, shell: false })
    this.child = child
    let buffer = ''
    child.stdout.setEncoding('utf8')
    child.stderr.resume()
    child.stdout.on('data', (chunk: string) => {
      if (this.child !== child) return
      buffer += chunk
      if (buffer.length > 65536) { this.fail(); return }
      let end: number
      while ((end = buffer.indexOf('\n')) >= 0) {
        const row = parseSnapshot(buffer.slice(0, end))
        buffer = buffer.slice(end + 1)
        if (!row || !this.pendingAt) { this.fail(); return }
        this.pendingAt = 0
        this.state = { snapshot: row, status: 'ready', updatedAt: Date.now() }
      }
    })
    const onFailure = () => { if (this.child === child) this.fail() }
    child.on('error', onFailure)
    child.on('exit', onFailure)
    child.stdin.on('error', onFailure)
    child.stdout.on('error', onFailure)
    child.stderr.on('error', onFailure)
  }
  private fail() {
    const child = this.child
    this.child = null
    child?.kill()
    this.pendingAt = 0
    this.retryAt = Date.now() + 3000
    this.state = { status: 'unavailable', snapshot: null, updatedAt: null }
  }
}
