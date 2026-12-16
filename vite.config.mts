import { execFileSync } from 'node:child_process'
import { randomUUID } from 'node:crypto'
import { readFileSync } from 'node:fs'
import { createRequire } from 'node:module'
import { defineConfig, type Plugin } from 'vite'
import vue from '@vitejs/plugin-vue'

const require = createRequire(import.meta.url)
const pkg = require('./package.json') as { version: string }
const versions = () => JSON.parse(execFileSync(require('electron') as string,
  ['-p', 'JSON.stringify(process.versions)'],
  { encoding: 'utf8', env: { ...process.env, ELECTRON_RUN_AS_NODE: '1' } }).trim()) as Record<string,string>
type Dependency = { key: string; name: string; version: string; license: string; role: string; url?: string }
function inventory(): Plugin {
  return {
    name: 'system-monitor-spdx',
    generateBundle(_opts, bundle) {
      const runtime = versions()
      const deps: Dependency[] = [
        { key: 'App', name: 'Electron System Monitor', version: pkg.version, license: 'NOASSERTION', role: 'APPLICATION' },
        { key: 'Collector', name: 'Native System Monitor collector', version: pkg.version, license: 'NOASSERTION', role: 'APPLICATION' },
        { key: 'Electron', name: 'Electron', version: runtime.electron, license: 'MIT', role: 'FRAMEWORK' },
        { key: 'Chromium', name: 'Chromium', version: runtime.chrome, license: 'NOASSERTION', role: 'FRAMEWORK' },
        { key: 'Node', name: 'Node.js', version: runtime.node, license: 'MIT', role: 'FRAMEWORK' }
      ]
      const installed = new Map<string,string>()
      for (const chunk of Object.values(bundle)) {
        if (chunk.type !== 'chunk') continue
        for (const id of Object.keys(chunk.modules)) {
          const matches = [...id.matchAll(/(?:^|\/)node_modules\/((?:@[^/]+\/)?[^/]+)\//g)]
          const last = matches.at(-1)
          if (!last || last[1].startsWith('.')) continue
          installed.set(last[1], id.slice(0, last.index! + last[0].length) + 'package.json')
        }
      }
      for (const [name, path] of [...installed].sort(([a], [b]) => a.localeCompare(b))) {
        const entry = JSON.parse(readFileSync(path,'utf8')) as { version: string; license?: string }
        deps.push({key:'Bundle-' + deps.length, name, version:entry.version, license:entry.license ?? 'NOASSERTION',
          role:'LIBRARY', url:'https://registry.npmjs.org/' + name})
      }
      const ID = (k: string) => 'SPDXRef-' + k
      const relation = (a: string, type: string, b: string) => ({spdxElementId: ID(a), relationshipType: type, relatedSpdxElement: ID(b)})
      const doc = {
        spdxVersion:'SPDX-2.3', dataLicense:'CC0-1.0', SPDXID:'SPDXRef-DOCUMENT',
        name:'Electron System Monitor ' + pkg.version,
        documentNamespace:'https://spdx.org/spdxdocs/electron-system-monitor-' + randomUUID(),
        creationInfo:{created:new Date().toISOString().replace(/\.\d{3}Z$/, 'Z'), creators:['Tool: electron-system-monitor-build']},
        comment:'Build inventory of direct runtime components and bundled renderer packages. It is not a CVE scan or a complete Chromium subcomponent inventory.',
        documentDescribes:['SPDXRef-App'],
        packages:deps.map(d => ({name:d.name, SPDXID:ID(d.key), versionInfo:d.version,
          downloadLocation:'NOASSERTION', filesAnalyzed:false, copyrightText:'NOASSERTION',
          licenseConcluded:'NOASSERTION', licenseDeclared:d.license, primaryPackagePurpose:d.role,
          ...(d.url ? {homepage:d.url} : {})})),
        relationships:[
          relation('App','CONTAINS','Collector'), relation('App','DEPENDS_ON','Electron'),
          relation('Electron','CONTAINS','Chromium'), relation('Electron','CONTAINS','Node'),
          ...deps.filter(d => d.role === 'LIBRARY').map(d => relation('App','CONTAINS',d.key))
        ]
      }
      this.emitFile({ type:'asset', fileName:'system-monitor.spdx.json', source: JSON.stringify(doc,null,2)+'\n' })
    }
  }
}
export default defineConfig({ base:'./', plugins:[vue(), inventory()], build:{outDir:'dist-ui', emptyOutDir:false} })
