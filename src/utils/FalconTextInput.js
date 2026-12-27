import globalModule from 'global'

let managerInstance = null
let activeSession = null

function logInput(message) {
  // Falcon firmware persists console.error to the miniapp log; warn/log may be dropped.
  try {
    console.error('[HyperFile][input] ' + message)
  } catch (e) {}
}

function isUuidLike(value) {
  return typeof value === 'string'
    && (/^[0-9a-f]{32}$/i.test(value) || /^[0-9a-f-]{36}$/i.test(value))
}

function normalizeText(value) {
  if (typeof value === 'string') return value
  if (value && typeof value === 'object') {
    if (typeof value.value === 'string') return value.value
    if (typeof value.text === 'string') return value.text
    if (typeof value.editText === 'string') return value.editText
  }
  return ''
}

function absorbResult(item, acc, expectedUuid, depth) {
  if (depth > 4 || item === undefined || item === null) return
  if (typeof item === 'string') {
    const value = item.trim()
    if (!value) return
    if (value === expectedUuid || isUuidLike(value)) {
      if (!acc.uuid) acc.uuid = value
      return
    }
    const first = value.charAt(0)
    if (first === '{' || first === '[') {
      try {
        absorbResult(JSON.parse(value), acc, expectedUuid, depth + 1)
        return
      } catch (e) {}
    }
    if (value.length >= acc.text.length) acc.text = value
    return
  }
  if (typeof item === 'boolean') {
    if (item) acc.confirmed = true
    return
  }
  if (typeof item !== 'object') return

  if (item.editConfirmed === true || item.confirmed === true) acc.confirmed = true
  if (item.editCanceled === true || item.canceled === true || item.cancelled === true) acc.canceled = true

  const uuid = item.uuid || item.editUuid || item.calledTaskUuid || item.taskUuid
  if (typeof uuid === 'string' && uuid) acc.uuid = uuid

  const candidate = normalizeText(
    item.editText !== undefined ? item.editText
      : item.text !== undefined ? item.text
        : item.value !== undefined ? item.value
          : item.contents !== undefined ? item.contents
            : item.content
  )
  if (candidate.length >= acc.text.length) acc.text = candidate

  if (item.data !== undefined) absorbResult(item.data, acc, expectedUuid, depth + 1)
  if (item.result !== undefined) absorbResult(item.result, acc, expectedUuid, depth + 1)
}

export function normalizeTextEditResult(input) {
  const acc = { uuid: '', confirmed: false, canceled: false, text: '' }
  absorbResult(input, acc, '', 0)
  return {
    uuid: acc.uuid,
    confirmed: acc.confirmed && !acc.canceled,
    value: acc.confirmed && !acc.canceled ? acc.text : null
  }
}

export function createGlobalManager(module) {
  const Global = module && module.Global
  if (typeof Global !== 'function') {
    throw new Error('当前 Falcon 运行时未提供 Global 输入法接口')
  }
  const manager = new Global()
  // closeTextEdit is optional across Falcon firmware builds. It must not
  // prevent the system editor from being opened.
  if (typeof manager.startTextEdit !== 'function') {
    throw new Error('当前 Falcon Global 实例未提供 startTextEdit')
  }
  return manager
}

function getManager() {
  // Do not defer construction: startTextEdit must run in the original tap
  // call stack or some Falcon firmware builds drop the system IME launch.
  if (!managerInstance) managerInstance = createGlobalManager(globalModule)
  return managerInstance
}

function detachSession(session) {
  if (session.timer) {
    clearTimeout(session.timer)
    session.timer = null
  }
  if (session.moduleEvent && session.moduleHandler) {
    try { session.moduleEvent.off(session.moduleHandler) } catch (e) {}
  }
  if (session.busHandler) {
    try {
      if (session.busToken) $falcon.off('textEditFinished', session.busToken)
      else $falcon.off('textEditFinished', session.busHandler)
    } catch (e) {}
  }
}

function deferClose(session, uuid, immediate) {
  if (!uuid) return
  const close = () => {
    if (!session.manager || typeof session.manager.closeTextEdit !== 'function') return
    try { session.manager.closeTextEdit(uuid) } catch (e) {
      logInput('closeTextEdit failed: ' + (e && e.message ? e.message : e))
    }
  }
  if (immediate) close()
  else setTimeout(close, 60)
}

function finishSession(session, notify, value, error, immediateClose) {
  if (session.closed) return
  session.closed = true
  detachSession(session)
  if (activeSession === session) activeSession = null
  deferClose(session, session.uuid, !!immediateClose)
  if (notify) {
    try { session.onComplete(value, error || null) } catch (callbackError) {
      logInput('completion callback failed: ' + (callbackError && callbackError.message))
    }
  }
}

function probeText(manager, uuid) {
  const names = [
    'getTextEditValue', 'getTextEditContent', 'getTextEditText',
    'getCurrentTextEditValue', 'getEditText', 'getContent', 'getText', 'getValue'
  ]
  for (let i = 0; i < names.length; i++) {
    let fn
    try { fn = manager[names[i]] } catch (e) { fn = null }
    if (typeof fn !== 'function') continue
    try {
      const value = normalizeText(fn.call(manager, uuid))
      if (value) return value
    } catch (e1) {
      try {
        const value = normalizeText(fn.call(manager))
        if (value) return value
      } catch (e2) {}
    }
  }
  return ''
}

function handleFinished(session, args, source) {
  if (session.closed) return
  const acc = { uuid: '', confirmed: false, canceled: false, text: '' }
  const values = Array.isArray(args) ? args : [args]
  for (let i = 0; i < values.length; i++) {
    absorbResult(values[i], acc, session.uuid, 0)
  }

  if (!session.uuid && acc.uuid) session.uuid = acc.uuid
  if (session.uuid && acc.uuid && acc.uuid !== session.uuid) {
    logInput('ignored callback from another session (' + source + ')')
    return
  }

  if (!acc.text) acc.text = probeText(session.manager, session.uuid)
  if (!acc.confirmed && !acc.canceled && acc.text) acc.confirmed = true

  logInput('finished via ' + source + ': confirmed=' + acc.confirmed
    + ', canceled=' + acc.canceled + ', textLen=' + acc.text.length)

  if (acc.canceled) {
    finishSession(session, true, null, null, false)
    return
  }
  if (!acc.confirmed) {
    // Some firmware emits an intermediate callback without the final flag.
    // Do not close the active editor until it confirms or the watchdog fires.
    if (acc.text) session.lastText = acc.text
    return
  }
  const value = acc.text || session.lastText || ''
  finishSession(session, true, value, null, false)
}

export function beginTextEdit(options, onComplete) {
  // Intentionally synchronous up to startTextEdit(). Callers may still await
  // the returned session, but the native IME launch happens before that await.
  const manager = getManager()
  if (activeSession) finishSession(activeSession, false, null, null, true)

  const event = manager.textEditFinished
  const session = {
    manager,
    moduleEvent: event && typeof event.on === 'function' && typeof event.off === 'function' ? event : null,
    moduleHandler: null,
    busHandler: null,
    busToken: null,
    uuid: '',
    lastText: '',
    timer: null,
    closed: false,
    onComplete: typeof onComplete === 'function' ? onComplete : function () {}
  }

  const handler = function () {
    handleFinished(session, Array.prototype.slice.call(arguments), 'module')
  }
  if (session.moduleEvent) {
    session.moduleHandler = handler
    try { session.moduleEvent.on(handler) } catch (e) {
      session.moduleHandler = null
      session.moduleEvent = null
      logInput('module event subscribe failed: ' + (e && e.message))
    }
  }

  try {
    session.busHandler = function () {
      handleFinished(session, Array.prototype.slice.call(arguments), 'bus')
    }
    session.busToken = $falcon.on('textEditFinished', session.busHandler)
  } catch (e) {
    session.busHandler = null
    session.busToken = null
    logInput('event bus subscribe unavailable: ' + (e && e.message))
  }

  // Some E7 Pro firmware builds expose startTextEdit but do not expose
  // either completion event bridge. Event subscription is for reading the
  // final value; it is not a prerequisite for launching the system IME.
  if (!session.moduleHandler && !session.busHandler) {
    logInput('no completion event bridge; launching editor without callback')
  }

  try {
    let uuid = manager.startTextEdit(JSON.stringify(options || {}))
    if (uuid && typeof uuid === 'object') uuid = uuid.uuid || uuid.value || ''
    session.uuid = typeof uuid === 'string' ? uuid : ''
    if (!session.uuid) logInput('startTextEdit returned no UUID; accepting text-bearing completion events')
    else logInput('startTextEdit session=' + session.uuid.slice(0, 8))

    if (session.closed) {
      deferClose(session, session.uuid, false)
    } else {
      activeSession = session
      session.timer = setTimeout(() => {
        if (session.closed) return
        logInput('input session timed out after 90 seconds')
        finishSession(session, true, null, new Error('输入法等待超时'), true)
      }, 90000)
    }
  } catch (error) {
    detachSession(session)
    throw error
  }

  return {
    close() {
      finishSession(session, false, null, null, true)
    }
  }
}
