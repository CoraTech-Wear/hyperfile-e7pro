import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'

const rawSource = await readFile(new URL('../src/utils/FalconTextInput.js', import.meta.url), 'utf8')
const source = rawSource.replace("import globalModule from 'global'", 'const globalModule = {}')
const TextInput = await import('data:text/javascript;base64,' + Buffer.from(source).toString('base64'))

test('normalizes the firmware callback object used by PenBili', () => {
  assert.deepEqual(TextInput.normalizeTextEditResult({
    text: '中文输入',
    cursorIndex: 4,
    editConfirmed: true
  }), {
    uuid: '',
    confirmed: true,
    value: '中文输入'
  })
})

test('normalizes wrapped and serialized callback payloads', () => {
  assert.equal(TextInput.normalizeTextEditResult({
    data: JSON.stringify({ editConfirmed: true, text: '书名' })
  }).value, '书名')
  assert.equal(TextInput.normalizeTextEditResult(
    JSON.stringify({ uuid: 'session-1', editConfirmed: true, value: '文件名' })
  ).value, '文件名')
})

test('discards canceled input and ignores malformed serialized payloads', () => {
  assert.equal(TextInput.normalizeTextEditResult({
    editCanceled: true,
    text: 'discarded'
  }).value, null)
  assert.equal(TextInput.normalizeTextEditResult('{bad').confirmed, false)
})

test('creates the Falcon manager when closeTextEdit is unavailable', () => {
  class Global {
    startTextEdit() { return 'session-1' }
  }
  const manager = TextInput.createGlobalManager({ Global })
  assert.ok(manager instanceof Global)
  assert.equal(manager.startTextEdit(), 'session-1')
  assert.equal(manager.closeTextEdit, undefined)
  assert.throws(() => TextInput.createGlobalManager({}), /Global 输入法接口/)
})


test('launches the system editor synchronously in the caller stack', () => {
  let started = false
  class Global {
    startTextEdit() {
      started = true
      return 'sync-session'
    }
  }
  globalThis.__falconTextInputTestGlobal = Global
  // The source module's global import is replaced with this mutable object.
  // Re-import a dedicated copy so this test can inject the firmware class.
  const injected = rawSource
    .replace("import globalModule from 'global'", 'const globalModule = { Global: globalThis.__falconTextInputTestGlobal }')
    .replace("console.warn('[HyperFile][input] ' + message)", "console.error('[HyperFile][input] ' + message)")
  return import('data:text/javascript;base64,' + Buffer.from(injected).toString('base64')).then(module => {
    const session = module.beginTextEdit({ text: 'test' }, () => {})
    assert.equal(started, true, 'startTextEdit must run before beginTextEdit returns')
    session.close()
    delete globalThis.__falconTextInputTestGlobal
  })
})
