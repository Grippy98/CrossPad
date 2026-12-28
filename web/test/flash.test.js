// Run npm run firmware before npm test on a fresh checkout.
import test from 'node:test'
import assert from 'node:assert/strict'
import { createHash } from 'node:crypto'
import { readFileSync } from 'node:fs'
import { openInstaller } from '../src/flash.js'
import { release } from '../src/release.js'

function staged(asset) {
  try {
    return readFileSync(new URL('../public/firmware/' + asset.name, import.meta.url))
  } catch (error) {
    if (error.code === 'ENOENT') throw Error('Missing ' + asset.name + '. Run npm run firmware before npm test.')
    throw error
  }
}

const full = staged(release.full)
const table = staged(release.table)
const bootPort = { usbVendorId: 0x303a, usbProductId: 0x1001 }

// Only replace Web Serial and the firmware download. The application loads
// the actual esptool-js package, including the ESP32-S3 RAM stub.
function setup(t, options = {}) {
  const port = new EspPort(options)
  const controller = new AbortController()
  const onDisconnect = t.mock.fn()
  const original = Object.getOwnPropertyDescriptor(globalThis, 'navigator')
  const serial = { async requestPort({ filters }) {
    assert.deepEqual(filters, [bootPort])
    return port
  } }
  Object.defineProperty(globalThis, 'navigator', { configurable: true, value: { serial } })
  t.after(() => {
    if (original) Object.defineProperty(globalThis, 'navigator', original)
    else delete globalThis.navigator
  })
  t.mock.method(globalThis, 'fetch', async url => {
    assert.equal(url, './firmware/' + release.full.name + '?v=' + release.version)
    return new Response(options.download ?? full)
  })
  const open = () => openInstaller({ signal: controller.signal, status() {}, onDisconnect })
  return { port, open, controller, onDisconnect }
}

test('updates all apps, preserving bootloader, table, NVS and selected USB mode', async t => {
  const { port, open } = setup(t)
  const before = Buffer.from(port.flash.subarray(0, 0x10000))
  const session = await open()
  assert.equal(session.compatible, true)
  assert.deepEqual(port.reads, [[0x8000, table.length]])
  await assert.rejects(session.install('apps', false), /Confirm/)
  await assert.rejects(session.install('invalid', true), /Confirm/)
  assert.equal(port.writes.length, 0)
  const progress = []
  await session.install('apps', true, n => progress.push(n))
  assert.equal(progress[0], 0)
  assert.equal(progress.at(-1), 100)
  assert.ok(progress.every((n, i) => !i || n >= progress[i - 1]))
  assert.deepEqual(port.writes, [[0x10000, release.apps.size]])
  assert.deepEqual(port.digests, port.writes)
  assert.ok(port.flash.subarray(0, 0x10000).equals(before))
  assert.ok(port.flash.subarray(0x10000, full.length).equals(full.subarray(0x10000)))
  await assert.rejects(session.install('full', true), /again/)
  assert.equal(port.closed, 1)
})

test('a different partition table requires a separately confirmed full install', async t => {
  const { port, open } = setup(t)
  port.flash[0x8000] ^= 1
  const session = await open()
  assert.equal(session.compatible, false)
  await assert.rejects(session.install('apps', true), /partition layout/)
  await assert.rejects(session.install('full', false), /Confirm/)
  assert.equal(port.writes.length, 0)
  await session.install('full', true, () => {})
  assert.deepEqual(port.writes, [[0, full.length]])
  assert.deepEqual(port.digests, port.writes)
  assert.ok(port.flash.subarray(0, full.length).equals(full))
  assert.equal(port.closed, 1)
})

for (const [reason, options, message] of [
  ['HID port', { product: 0x4010 }, /bootloader port/],
  ['wrong chip', { chipId: 5 }, /Wrong chip/],
  ['secure boot', { flags: 1 }, /protected board/],
  ['restricted download', { flags: 4 }, /protected board/],
  ['flash encryption', { flashCryptCnt: 1 }, /protected board/],
  ['8 MB flash', { flashId: 0x1740ef }, /16 MB/],
  ['unknown flash size', { flashId: 0 }, /16 MB/],
  ['a corrupted partition table transfer', { corruptRead: true }, /Digest mismatch/i],
]) {
  test('refuses ' + reason + ' before any flash write', async t => {
    const { port, open } = setup(t, options)
    await assert.rejects(open(), message)
    assert.equal(port.closed, options.product ? 0 : 1)
    assert.equal(port.writes.length, 0)
  })
}

test('rejects a damaged release before opening the port', async t => {
  const download = Buffer.from(full)
  download[0x10000] ^= 1
  const { port, open } = setup(t, { download })
  await assert.rejects(open(), /failed verification/)
  assert.equal(port.readable, undefined)
})

test('corruption on the board fails verification after the last progress event', async t => {
  const { port, open } = setup(t, { corrupt: true })
  const session = await open()
  let progress
  await assert.rejects(session.install('apps', true, n => { progress = n }), /MD5/)
  assert.equal(progress, 100)
  assert.deepEqual(port.digests, [[0x10000, release.apps.size]])
  assert.equal(port.closed, 1)
})

test('cancel while the port is opening still releases the late connection', async t => {
  const { port, open, controller } = setup(t)
  const start = port.open.bind(port)
  port.open = async options => {
    controller.abort()
    await start(options)
  }
  await assert.rejects(open(), { name: 'AbortError' })
  assert.equal(port.closed, 1)
  assert.equal(port.writes.length, 0)
})

for (const action of ['cancel', 'disconnect']) {
  test(action + ' invalidates a pending confirmation and releases the port once', async t => {
    const { port, open, controller, onDisconnect } = setup(t)
    const session = await open()
    if (action === 'cancel') controller.abort()
    else port.dispatchEvent(new Event('disconnect'))
    await assert.rejects(session.install('full', true), /abort|again/i)
    await session.close()
    assert.equal(onDisconnect.mock.callCount(), action === 'disconnect' ? 1 : 0)
    assert.equal(port.closed, 1)
    assert.equal(port.writes.length, 0)
  })
}

// Small Web Serial peer for Espressif's SLIP protocol. Only the operations
// used by the installer are accepted. Firmware and stub bytes are never run.
// https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/serial-protocol.html
const digest = bytes => createHash('md5').update(bytes).digest()

function decode(frame) {
  assert.equal(frame[0], 0xc0)
  assert.equal(frame.at(-1), 0xc0)
  const data = Buffer.alloc(frame.length - 2)
  let n = 0
  for (let i = 1; i < frame.length - 1; ++i) {
    if (frame[i] !== 0xdb) data[n++] = frame[i]
    else {
      const escaped = frame[++i]
      assert.ok(escaped === 0xdc || escaped === 0xdd)
      data[n++] = escaped === 0xdc ? 0xc0 : 0xdb
    }
  }
  return data.subarray(0, n)
}

class EspPort extends EventTarget {
  constructor(options) {
    super()
    this.options = options
    this.flash = Buffer.alloc(16 * 1024 * 1024, 0xa5)
    table.copy(this.flash, 0x8000)
    this.closed = 0
    this.reads = []
    this.writes = []
    this.digests = []
  }

  getInfo() { return { ...bootPort, usbProductId: this.options.product ?? bootPort.usbProductId } }
  async open({ baudRate }) {
    assert.equal(baudRate, 115200)
    this.readable = new ReadableStream({ start: rx => { this.rx = rx } })
    this.writable = new WritableStream({ write: bytes => this.respond(decode(bytes)) })
  }
  async close() {
    assert.ok(!this.readable.locked && !this.writable.locked)
    ++this.closed
  }

  send(payload) {
    const frame = [0xc0]
    for (const b of payload) {
      if (b === 0xc0) frame.push(0xdb, 0xdc)
      else if (b === 0xdb) frame.push(0xdb, 0xdd)
      else frame.push(b)
    }
    frame.push(0xc0)
    for (let i = 0; i < frame.length; i += 64) this.rx.enqueue(Uint8Array.from(frame.slice(i, i + 64)))
  }

  respond(data) {
    if (data.length === 4) { // Final READ_FLASH acknowledgement
      assert.equal(data.readUInt32LE(0), this.pending.length)
      const checksum = digest(this.pending)
      if (this.options.corruptRead) checksum[0] ^= 1
      return this.send(checksum)
    }
    const op = data[1]
    const word = index => data.readUInt32LE(8 + index * 4)
    const ack = (value = 0, body = Buffer.alloc(0)) => {
      const reply = Buffer.alloc(8 + body.length + (this.stub ? 2 : 4))
      reply[0] = 1
      reply[1] = op
      reply.writeUInt16LE(reply.length - 8, 2)
      reply.writeUInt32LE(value, 4)
      body.copy(reply, 8)
      this.send(reply)
    }
    switch (op) {
      case 0x08: // SYNC
        for (let i = 0; i < 8; ++i) ack(0x20120707)
        return
      case 0x14: { // GET_SECURITY_INFO
        const info = Buffer.alloc(20)
        info.writeUInt32LE(this.options.flags ?? 0)
        info[4] = this.options.flashCryptCnt ?? 0
        info[12] = this.options.chipId ?? 9
        return ack(0, info)
      }
      case 0x09: return ack() // SPI register configuration
      case 0x0a: return ack(word(0) === 0x60002058 ? (this.options.flashId ?? 0x1840ef) : 0)
      case 0x05: return ack() // RAM stub begin
      case 0x07: return ack() // RAM stub data
      case 0x06: // RAM stub start
        ack()
        this.stub = true
        return this.send(Buffer.from('OHAI'))
      case 0xd2: // READ_FLASH
        assert.ok(this.stub)
        this.reads.push([word(0), word(1)])
        this.pending = this.flash.subarray(word(0), word(0) + word(1))
        ack()
        return this.send(this.pending)
      case 0x02: // FLASH_BEGIN
        assert.ok(this.stub)
        this.writes.push([word(3), word(0)])
        this.offset = word(3)
        this.sequence = 0
        return ack()
      case 0x03: { // FLASH_DATA
        const block = data.subarray(24)
        assert.equal(word(0), block.length)
        assert.equal(word(1), this.sequence++)
        assert.equal(data.readUInt32LE(4), block.reduce((sum, b) => sum ^ b, 0xef))
        this.flash.set(block, this.offset)
        this.offset += block.length
        return ack()
      }
      case 0x04: // FLASH_END
        if (this.options.corrupt) this.flash[0x10000] ^= 1
        return ack()
      case 0x13: // SPI_FLASH_MD5
        this.digests.push([word(0), word(1)])
        return ack(0, digest(this.flash.subarray(word(0), word(0) + word(1))))
      default: assert.fail('Unexpected command 0x' + op.toString(16))
    }
  }
}
