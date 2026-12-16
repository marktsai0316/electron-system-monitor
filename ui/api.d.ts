import type { MonitorAPI } from '../shared/model.cjs'
declare global { interface Window { monitor: MonitorAPI } }
export {}
