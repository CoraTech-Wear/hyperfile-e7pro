import { fs } from './FileSystem/FileSystem.js'

function decodeUtf8(value) {
  if (typeof value === 'string') return value
  if (value == null) return ''
  if (value.constructor && value.constructor.name === 'Buffer' && typeof value.toString === 'function') {
    return value.toString('utf8')
  }
  if (value instanceof ArrayBuffer) value = new Uint8Array(value)
  if (ArrayBuffer.isView(value)) {
    const bytes = new Uint8Array(value.buffer, value.byteOffset, value.byteLength)
    let out = ''
    for (let i = 0; i < bytes.length;) {
      const a = bytes[i++]
      if (a < 0x80) out += String.fromCharCode(a)
      else if ((a & 0xe0) === 0xc0 && i < bytes.length) out += String.fromCharCode(((a & 31) << 6) | (bytes[i++] & 63))
      else if ((a & 0xf0) === 0xe0 && i + 1 < bytes.length) out += String.fromCharCode(((a & 15) << 12) | ((bytes[i++] & 63) << 6) | (bytes[i++] & 63))
      else if ((a & 0xf8) === 0xf0 && i + 2 < bytes.length) {
        let cp = ((a & 7) << 18) | ((bytes[i++] & 63) << 12) | ((bytes[i++] & 63) << 6) | (bytes[i++] & 63)
        cp -= 0x10000
        out += String.fromCharCode(0xd800 + (cp >> 10), 0xdc00 + (cp & 1023))
      } else out += '\ufffd'
    }
    return out
  }
  return String(value)
}

export async function readBinary(path) {
  const mod = await import('hyperfile_local_ops').then(m => m.default || m)
  if (!mod || typeof mod.readBinary !== 'function') {
    throw new Error('当前 HyperFile 原生模块不支持二进制读取，请更新应用包')
  }
  return mod.readBinary(path)
}

export async function readBookSource(path) {
  const ext = String(path || '').split('.').pop().toLowerCase()
  if (ext === 'epub' || ext === 'umd') return readBinary(path)
  return decodeUtf8(await fs.readFile(path))
}
