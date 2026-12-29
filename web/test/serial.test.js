import test from "node:test"
import assert from "node:assert/strict"
import { setImmediate as turn } from "node:timers/promises"
import { closeOnExit, connectUSB } from "../src/serial.js"

const hello = "@H,1,0.2.0-beta.1,1,1,2,0,4,ABCDEFGHIJKLMNOP\n"
const hello2 = input => `@H,2,dev,${input},${Number(input !== 0)},2,0,4,ABCDEFGHIJKLMNOP\n`
const state = "@T,1,5,32,0,-61,3,128,17,1,-2,3,4,200,0\n"

function mockPort(t, respond = () => {}) {
  const port = new EventTarget()
  const original = Object.getOwnPropertyDescriptor(globalThis, "navigator")
  const serial = {
    async requestPort(options) {
      port.request = options
      return port
    },
  }
  Object.defineProperty(globalThis, "navigator", { configurable: true, value: { serial } })
  t.after(() => {
    if (original) Object.defineProperty(globalThis, "navigator", original)
    else delete globalThis.navigator
  })
  port.writes = []
  port.closed = 0
  port.open = async options => { port.options = options }
  port.close = async () => {
    port.closed++
    port.lockedAtClose = port.readable.locked || port.writable.locked
  }
  port.readable = new ReadableStream({
    start(controller) {
      port.rx = data => controller.enqueue(new TextEncoder().encode(data))
      port.eof = () => controller.close()
    },
  })
  port.writable = new WritableStream({
    write(chunk) {
      const command = new TextDecoder().decode(chunk)
      port.writes.push(command)
      return respond(command, port)
    },
  })
  return port
}

function checkClosed(port) {
  assert.equal(port.closed, 1)
  assert.equal(port.lockedAtClose, false)
  assert.equal(port.readable.locked, false)
  assert.equal(port.writable.locked, false)
}

test("opens from the click, recognizes fragmented serial lines and decodes the full state", async t => {
  const port = mockPort(t, (command, p) => {
    p.rx("debug\r\nbooting @H,0\n")
    const data = command === "@H\n" ? hello : state
    for (const byte of data.replace("\n", "\r\n")) p.rx(byte)
  })
  const connecting = connectUSB(assert.fail)
  assert.deepEqual(port.request, { filters: [{ usbVendorId: 0x303a, usbProductId: 0x4010 }] })
  const client = await connecting
  assert.deepEqual(port.options, { baudRate: 115200 })
  const info = await client.info()
  assert.deepEqual(info, {
    protocol: 1, version: "0.2.0-beta.1", outputCount: 3, input: 1, ble: true, xbox: 2, nintendo: 0, slots: 4,
    map: Array.from({ length: 16 }, (_, i) => i),
  })
  assert.deepEqual(await client.info(), info)
  assert.deepEqual(await client.poll(1), {
    player: 1, mask: 5, pair: 32, kind: 0, rssi: -61, battery: 3, rate: 128, buttons: 17,
    axes: [1 / 32768, -2 / 32768, 3 / 32768, 4 / 32768], triggers: [200 / 1023, 0],
  })
  assert.deepEqual(port.writes, ["@H\n", "@H\n", "@T1\n"])
  await client.close()
  await client.close()
  checkClosed(port)
})

test("serializes mutations behind a poll, recovers from @E and expects the mode restart", async t => {
  const port = mockPort(t, (command, p) => {
    if (command === "@H\n") p.rx(hello)
    else if (command === "@V83\n") p.rx("@E,Player is offline\n")
    else if (command === "@S10\n") { p.rx("@S,OK\n"); p.eof() }
    else if (command !== "@T1\n") p.rx(command.slice(0, 2) + ",OK\n")
  })
  const errors = []
  const client = await connectUSB(error => errors.push(error))
  const mapping = (await client.info()).map
  mapping[15] = 16
  const results = Promise.all([
    client.poll(1), client.pair(true), client.pair(false),
    assert.rejects(client.motor(8, 3), /Player is offline/),
    client.motor(1, 0), client.map(mapping), client.modes(1, 0),
  ])
  await turn()
  assert.deepEqual(port.writes, ["@H\n", "@T1\n"])
  port.rx("USB mounted\n" + state)
  assert.equal((await results).at(-1), "restart")
  assert.deepEqual(port.writes, ["@H\n", "@T1\n", "@P1\n", "@P0\n", "@V83\n", "@V10\n", "@MABCDEFGHIJKLMNOQ\n", "@S10\n"])
  await assert.rejects(client.poll(1), /closed/)
  assert.deepEqual(errors, [])
  checkClosed(port)
})

test("live HID input changes refresh the profile and keep polling on the same port", async t => {
  let input = 1
  const port = mockPort(t, (command, p) => {
    if (command === "@H\n") p.rx(hello2(input))
    else if (command === "@C\n") p.rx("@C,5\n")
    else if (command === "@T1\n") p.rx(state)
    else {
      input = Number(command[2])
      p.rx("@S,LI")
      p.rx("VE\r\n")
    }
  })
  const client = await connectUSB(assert.fail)
  // Even an unread initial @H must be invalidated by a mode switch.
  for (const selection of [2, 0, 1]) {
    assert.equal(await client.modes(selection, 0), "live")
    const profile = await client.info()
    assert.equal(profile.protocol, 2)
    assert.equal(profile.outputCount, 5)
    assert.equal(profile.input, selection)
    assert.equal(profile.ble, selection !== 0)
    assert.equal((await client.poll(1)).mask, 5)
    assert.equal(port.closed, 0)
  }
  assert.deepEqual(port.writes, ["@H\n", "@C\n", "@S20\n", "@H\n", "@T1\n", "@S00\n", "@H\n", "@T1\n", "@S10\n", "@H\n", "@T1\n"])
  await client.close()
  checkClosed(port)
})

for (const output of [0, 1, 2]) {
  test(`@S,OK still closes USB for output ${output} even before the device detaches`, async t => {
    const port = mockPort(t, (command, p) => p.rx(command === "@H\n" ? hello : "@S,OK\n"))
    const client = await connectUSB(assert.fail)
    assert.equal(await client.modes(0, output), "restart")
    await assert.rejects(client.info(), /closed/)
    checkClosed(port)
  })
}

for (const [reply, count, output] of [
  ["@E,Invalid request", 4, 1], ["@E,Invalid request", 4, 2], ["@E,Invalid request", 4, 3],
  ["@C,4", 4, 3], ["@C,5", 5, 4],
]) {
  test(`protocol 2 checks ${reply} once before switching to USB output ${output}`, async t => {
    const port = mockPort(t, (command, p) => {
      if (command === "@H\n") p.rx(hello2(2))
      else if (command === "@C\n") p.rx(reply + "\r\n")
      else p.rx("@S,OK\n")
    })
    const client = await connectUSB(assert.fail)
    assert.equal((await client.info()).outputCount, count)
    assert.equal((await client.info()).outputCount, count)
    await assert.rejects(client.modes(3, 0), RangeError)
    await assert.rejects(client.modes(2, count), RangeError)
    assert.equal(await client.modes(2, output), "restart")
    assert.deepEqual(port.writes, ["@H\n", "@C\n", "@H\n", `@S2${output}\n`])
    checkClosed(port)
  })
}

for (const reply of ["@E,Busy", "@E,Invalid request!", "@C,5,extra", "@C,0", "@C,6", "@C,five", "timeout"]) {
  test(`protocol 2 cannot infer output support from ${reply}`, async t => {
    if (reply === "timeout") t.mock.timers.enable({ apis: ["setTimeout"] })
    const port = mockPort(t, (command, p) => p.rx(command === "@H\n" ? hello2(1) : reply + "\n"))
    const failure = assert.rejects(connectUSB(assert.fail), /firmware/)
    if (reply === "timeout") {
      await turn()
      t.mock.timers.tick(3000)
    }
    await failure
    assert.deepEqual(port.writes, ["@H\n", "@C\n"])
    checkClosed(port)
  })
}

test("a rejected BLE mode change keeps the existing connection and input", async t => {
  const port = mockPort(t, (command, p) => {
    if (command === "@H\n") p.rx(hello2(0))
    else if (command === "@C\n") p.rx("@E,Invalid request\n")
    else p.rx("@E,Bluetooth unavailable\n")
  })
  const client = await connectUSB(assert.fail)
  await assert.rejects(client.modes(2, 0), /Bluetooth unavailable/)
  assert.equal((await client.info()).input, 0)
  assert.equal(port.closed, 0)
  await client.close()
  checkClosed(port)
})

for (const reply of [hello2(2).replace("@H,2,", "@H,1,"), hello2(3)]) {
  test(`rejects an out-of-range input mode on protocol ${reply[3]}`, async t => {
    const port = mockPort(t, (_, p) => p.rx(reply))
    await assert.rejects(connectUSB(assert.fail), /firmware/)
    assert.deepEqual(port.writes, ["@H\n"])
    checkClosed(port)
  })
}

for (const [output, reply] of [[1, "@S,LIVE"], [2, "@S,LIVE"], [0, "@S,LIVE,extra"]]) {
  test(`rejects unexpected ${reply} for output ${output}`, async t => {
    const port = mockPort(t, (command, p) => p.rx(command === "@H\n" ? hello : reply + "\n"))
    const client = await connectUSB()
    await assert.rejects(client.modes(1, output), /Lost contact/)
    checkClosed(port)
  })
}

test("bootloader waits for the current poll and exact firmware confirmation, then releases USB", async t => {
  const port = mockPort(t, (command, p) => {
    if (command === "@H\n") p.rx(hello)
    if (command === "B") p.rx("keys: B=bootloader\n@B,OK\nrebooting into bootloader... later\nrebooting into ")
  })
  const errors = []
  const client = await connectUSB(error => errors.push(error))
  const poll = client.poll(1)
  const restart = client.bootloader()
  const later = assert.rejects(client.poll(2), /closed/)
  await turn()
  assert.deepEqual(port.writes, ["@H\n", "@T1\n"])
  port.rx(state)
  await poll
  await turn()
  assert.deepEqual(port.writes, ["@H\n", "@T1\n", "B"])
  assert.equal(port.closed, 0)
  port.rx("bootloader...\r\n")
  port.dispatchEvent(new Event("disconnect"))
  await restart
  await later
  await assert.rejects(client.info(), /closed/)
  await assert.rejects(client.bootloader(), /closed/)
  assert.deepEqual(port.writes, ["@H\n", "@T1\n", "B"])
  assert.deepEqual(errors, [])
  checkClosed(port)
})

test("bootloader closes without waiting for USB to disappear", async t => {
  const port = mockPort(t, (command, p) => p.rx(command === "@H\n" ? hello : "rebooting into bootloader...\n"))
  const client = await connectUSB(assert.fail)
  await client.bootloader()
  checkClosed(port)
  assert.deepEqual(port.writes, ["@H\n", "B"])
})

for (const failure of ["timeout", "unplug"]) {
  test(`bootloader ${failure} without confirmation does not count as success`, async t => {
    if (failure === "timeout") t.mock.timers.enable({ apis: ["setTimeout"] })
    const port = mockPort(t, (command, p) => {
      if (command === "@H\n") p.rx(hello)
      else if (failure === "unplug") p.eof()
      else p.rx("rebooting into bootloader...") // incomplete line
    })
    const errors = []
    const client = await connectUSB(error => errors.push(error))
    const failed = assert.rejects(client.bootloader(), /confirm bootloader/)
    if (failure === "timeout") {
      await turn()
      t.mock.timers.tick(3000)
    }
    await failed
    assert.equal(errors.length, 1)
    assert.match(errors[0].message, /confirm bootloader/)
    checkClosed(port)
  })
}

test("a device rejection leaves the live connection usable", async t => {
  const port = mockPort(t, (command, p) => {
    if (command === "@H\n") p.rx(hello)
    else if (command === "B") p.rx("@E,Busy\n")
    else p.rx(state)
  })
  const client = await connectUSB(assert.fail)
  await assert.rejects(client.bootloader(), /Busy/)
  assert.equal((await client.poll(1)).mask, 5)
  await client.close()
  checkClosed(port)
})

test("invalid arguments cannot send console characters or target a different player", async t => {
  const port = mockPort(t, (_, p) => p.rx(hello))
  const client = await connectUSB(assert.fail)
  for (const request of [
    client.poll(0), client.motor(9, 1), client.motor(1, 4), client.map([1]),
    client.map(Array(16).fill(17)), client.map(Array(16)), client.pair("@X"), client.modes(0, 3),
    client.modes(2, 0), client.modes(2, 1), client.modes(true, 0), client.modes("1", 0),
  ]) await assert.rejects(request)
  assert.deepEqual(port.writes, ["@H\n"])
  await client.close()
  checkClosed(port)
})

test("legacy firmware receives only the safe handshake and times out cleanly", async t => {
  t.mock.timers.enable({ apis: ["setTimeout"] })
  const port = mockPort(t, (_, p) => p.rx("Legacy serial console\nignored\n"))
  const failure = assert.rejects(connectUSB(assert.fail), /firmware/)
  await turn()
  t.mock.timers.tick(3000)
  await failure
  assert.deepEqual(port.writes, ["@H\n"])
  checkClosed(port)
})

test("unsupported protocol versions fail before any other command", async t => {
  const port = mockPort(t, (_, p) => p.rx(hello.replace("@H,1,", "@H,3,")))
  await assert.rejects(connectUSB(assert.fail), /firmware/)
  assert.deepEqual(port.writes, ["@H\n"])
  checkClosed(port)
})

test("closing during a pending poll cancels queued work without reporting an unplug", async t => {
  const port = mockPort(t, (command, p) => { if (command === "@H\n") p.rx(hello) })
  const client = await connectUSB(assert.fail)
  const tasks = Promise.all([assert.rejects(client.poll(2), /closed/), assert.rejects(client.pair(false), /closed/)])
  await turn()
  await client.close()
  await tasks
  assert.deepEqual(port.writes, ["@H\n", "@T2\n"])
  checkClosed(port)
})

test("an idle disconnect is detected even without another poll", async t => {
  const port = mockPort(t, (_, p) => p.rx(hello))
  const errors = []
  const client = await connectUSB(error => errors.push(error))
  port.dispatchEvent(new Event("disconnect"))
  await turn()
  assert.equal(errors.length, 1)
  await assert.rejects(client.info(), /closed/)
  checkClosed(port)
})

for (const failure of ["read", "write", "disconnect", "wrong player", "timeout"]) {
  test(`${failure} closes the streams, rejects queued work and signals one disconnect`, async t => {
    if (failure === "timeout") t.mock.timers.enable({ apis: ["setTimeout"] })
    const port = mockPort(t, (command, p) => {
      if (command === "@H\n") return p.rx(hello)
      if (failure === "write") throw new Error("write failed")
      if (failure === "read") p.eof()
      if (failure === "wrong player") p.rx(state.replace("@T,1,", "@T,8,"))
      if (failure === "disconnect") p.dispatchEvent(new Event("disconnect"))
    })
    const errors = []
    const client = await connectUSB(error => errors.push(error))
    const pending = Promise.all([assert.rejects(client.poll(1)), assert.rejects(client.pair(true))])
    if (failure === "timeout") {
      await turn()
      t.mock.timers.tick(3000)
    }
    await pending
    assert.equal(errors.length, 1)
    assert.match(errors[0].message, /Reconnect/)
    assert.deepEqual(port.writes, ["@H\n", "@T1\n"])
    checkClosed(port)
  })
}

test("browser support, picker cancellation and busy ports have actionable errors", async t => {
  const port = mockPort(t)
  port.open = async () => { throw new Error("busy") }
  await assert.rejects(connectUSB(), /serial monitors/)
  navigator.serial.requestPort = async () => { throw new DOMException("cancel", "NotFoundError") }
  await assert.rejects(connectUSB(), /No port selected/)
  delete navigator.serial
  await assert.rejects(connectUSB(), /Chrome or Edge/)
  assert.deepEqual(port.writes, [])
})

test("cancelling an unresponsive picker never opens the late selection", async t => {
  const port = mockPort(t)
  let release
  navigator.serial.requestPort = () => new Promise(resolve => { release = resolve })
  const picker = new AbortController()
  const connecting = connectUSB(assert.fail, picker.signal)
  picker.abort()
  await assert.rejects(connecting, { name: "AbortError" })
  release(port)
  await turn()
  assert.equal(port.options, undefined)
  assert.deepEqual(port.writes, [])
})

test("window close initiates port release immediately even with a pending read and queued writes", async t => {
  const port = mockPort(t, (command, p) => { if (command === "@H\n") p.rx(hello) })
  let finish
  port.readable = new ReadableStream({
    start(controller) { port.rx = data => controller.enqueue(new TextEncoder().encode(data)) },
    cancel() { return new Promise(resolve => { finish = resolve }) },
  })
  const client = await connectUSB(assert.fail)
  const page = new EventTarget()
  const unmount = closeOnExit(page, () => client.close())
  page.dispatchEvent(new Event('visibilitychange'))
  assert.equal(port.closed, 0)
  const pending = Promise.all([assert.rejects(client.poll(1)), assert.rejects(client.pair(true))])
  await turn()
  page.dispatchEvent(new Event('pagehide'))
  checkClosed(port)
  finish()
  await pending
  unmount()
  assert.deepEqual(port.writes, ["@H\n", "@T1\n"])
  checkClosed(port)
})

for (const step of ['opening', 'handshake']) {
  test('window close cancels connection during ' + step, async t => {
    const port = mockPort(t)
    let finish
    if (step === 'opening') port.open = () => new Promise(resolve => { finish = resolve })
    const page = new EventTarget()
    const picker = new AbortController()
    const unmount = closeOnExit(page, () => picker.abort())
    const connection = assert.rejects(connectUSB(assert.fail, picker.signal), { name: 'AbortError' })
    await turn()
    page.dispatchEvent(new Event('pagehide'))
    finish?.()
    await connection
    unmount()
    checkClosed(port)
  })
}
