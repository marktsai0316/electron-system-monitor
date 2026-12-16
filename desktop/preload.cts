import { contextBridge, ipcRenderer } from 'electron'
import type { MonitorAPI } from '../shared/model.cjs'
const api: MonitorAPI = {
  read: () => ipcRenderer.invoke('monitor:read'),
  about: () => ipcRenderer.invoke('monitor:about')
}
contextBridge.exposeInMainWorld('monitor', Object.freeze(api))
