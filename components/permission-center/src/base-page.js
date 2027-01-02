export class BasePage extends $falcon.Page {
  constructor() {
    super()
    this._timers = new Set()
    this.options = {}
  }

  setTimeout(fn, ms) {
    const token = setTimeout(() => {
      this._timers.delete(token)
      fn()
    }, ms)
    this._timers.add(token)
    return token
  }

  onLoad(options) {
    if (typeof super.onLoad === 'function') super.onLoad(options)
    this.options = options || {}
  }

  onDestroy() {
    for (const token of this._timers) clearTimeout(token)
    this._timers.clear()
    if (typeof super.onDestroy === 'function') super.onDestroy()
  }

  onUnload() {
    for (const token of this._timers) clearTimeout(token)
    this._timers.clear()
    if (typeof super.onUnload === 'function') super.onUnload()
  }
}
