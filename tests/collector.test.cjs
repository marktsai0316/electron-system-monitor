const assert = require('node:assert/strict')
const { spawn } = require('node:child_process')
const { once } = require('node:events')
const { createInterface } = require('node:readline')
const { resolve } = require('node:path')
const { setTimeout } = require('node:timers/promises')
const test = require('node:test')
const { parseSnapshot } = require('../dist-desktop/shared/model.cjs')

test('collector emits validated JSONL with fresh CPU samples and no unique identifiers', {timeout: 12000}, async () => {
  const path = resolve(__dirname,'..','build-native','bin',
    process.platform === 'win32' ? 'monitor-collector.exe' : 'monitor-collector')
  const child = spawn(path, [], {windowsHide: true, shell: false})
  child.stderr.resume()
  const closed = once(child,'close')
  const lines = createInterface({input: child.stdout})[Symbol.asyncIterator]()
  const sample = async () => {
    child.stdin.write('sample\n')
    const result = await lines.next()
    assert.equal(result.done, false)
    const snapshot = parseSnapshot(result.value)
    assert.ok(snapshot)
    assert.equal('serial' in snapshot.board, false)
    assert.ok(snapshot.gpus.every(g => !('sample_id' in g)))
    return snapshot
  }
  try {
    const first = await sample()
    assert.equal(first.cpuUsage, null)
    assert.ok(first.os.distribution)
    assert.ok(first.memory?.total > 0)
    await setTimeout(1100)
    const live = await sample()
    assert.ok(typeof live.cpuUsage === 'number' && live.cpuUsage >= 0 && live.cpuUsage <= 100)
    assert.equal(parseSnapshot(JSON.stringify({...live, cpuUsage:101})), null)
    assert.equal(parseSnapshot(JSON.stringify({...live, memory:{total:1,used:2,percent:100}})), null)
    assert.equal(parseSnapshot(JSON.stringify({...live, gpus:Array(9).fill(live.gpus[0])})), null)
    assert.equal(parseSnapshot('broken'), null)
  } finally {
    child.stdin.end()
    if (!(await Promise.race([closed.then(() => true), setTimeout(2000, false)]))) child.kill()
  }
  const [code] = await closed
  assert.equal(code, 0)
})
