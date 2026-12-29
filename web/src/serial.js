const filter = { usbVendorId: 0x303a, usbProductId: 0x4010 }
const upgrade = "No compatible CrossPad response. Select HID mode and update the dongle firmware."
const lost = "Lost contact with CrossPad. Reconnect the dongle and try again."
const closed = "The CrossPad connection is closed."
const bootReply = "rebooting into bootloader..."
const bootFailed = "CrossPad did not confirm bootloader mode. Reconnect in USB HID mode and try again."

function index(value, low, high) {
  if (!Number.isInteger(value) || value < low || value > high) {
    throw new RangeError(`Expected a whole number from ${low} to ${high}.`)
  }
  return value
}

function number(field, low, high) {
  if (!/^-?\d+$/.test(field)) throw new Error(lost)
  return index(Number(field), low, high)
}

function parseInfo(fields) {
  const [, protocol, version, input, ble, xbox, nintendo, slots, map] = fields
  if (fields.length !== 9 || !/^[12]$/.test(protocol) || !version || !/^[A-Q]{16}$/.test(map)) {
    throw new Error(upgrade)
  }
  return {
    protocol: Number(protocol), version, input: number(input, 0, protocol === "1" ? 1 : 2),
    ble: Boolean(number(ble, 0, 1)),
    xbox: number(xbox, 0, 8), nintendo: number(nintendo, 0, 8), slots: number(slots, 1, 8),
    map: Array.from(map, c => c.charCodeAt(0) - 65),
  }
}

function parseOutputCount(fields) {
  if (fields.length !== 2 || !/^[45]$/.test(fields[1])) throw new Error(upgrade)
  return Number(fields[1])
}

function parseState(fields, player) {
  const [, id, mask, pair, kind, rssi, battery, rate, buttons] = fields
  if (fields.length !== 15 || id !== String(player)) throw new Error(lost)
  return {
    player, mask: number(mask, 0, 255), pair: number(pair, 0, 65535),
    kind: number(kind, -1, 3), rssi: number(rssi, -128, 127), battery: number(battery, -1, 3),
    rate: number(rate, 0, 65535), buttons: number(buttons, 0, 65535),
    axes: fields.slice(9, 13).map(v => number(v, -32768, 32767) / 32768),
    triggers: fields.slice(13).map(v => number(v, 0, 1023) / 1023),
  }
}

// pagehide covers tab/window close and navigation, including the back/forward
// cache. Switching tabs or minimizing a window must not cancel gameplay.
export function closeOnExit(target, release) {
  target.addEventListener('pagehide', release)
  return () => {
    target.removeEventListener('pagehide', release)
    release()
  }
}

export async function choosePort(usbFilter, signal, cancelledMessage) {
  const serial = globalThis.navigator?.serial
  if (!serial) throw new Error("Web Serial requires a supported browser such as desktop Chrome or Edge on HTTPS or localhost.")
  let port
  try {
    // Web Serial's picker has no AbortSignal of its own. If an embedded
    // browser never shows it, allow cancellation without opening a late port.
    signal?.throwIfAborted()
    const choice = serial.requestPort({ filters: [usbFilter] })
    if (signal) {
      let cancel
      try {
        const cancelled = new Promise((_, reject) => {
          cancel = () => reject(signal.reason)
          signal.addEventListener("abort", cancel, { once: true })
        })
        port = await Promise.race([choice, cancelled])
      } finally { signal.removeEventListener("abort", cancel) }
    } else port = await choice
  } catch (error) {
    if (error.name === "NotFoundError") throw new Error(cancelledMessage)
    throw error
  }
  signal?.throwIfAborted()
  return port
}

export async function connectUSB(onDisconnect, signal) {
  const port = await choosePort(filter, signal, "No port selected. Choose CrossPad in HID mode to connect.")
  try {
    await port.open({ baudRate: 115200 })
  } catch {
    throw new Error("Could not open CrossPad. Close other tabs and serial monitors using the dongle, then retry.")
  }

  let reader, writer, pending, closing, hello
  let verified = false
  let restarting = false
  let queue = Promise.resolve()
  const encoder = new TextEncoder()
  // Let an already delivered final line reach readLines before handling detach.
  const disconnected = () => queueMicrotask(() => shutdown(new Error(pending?.boot ? bootFailed : lost)))
  const cancelled = () => shutdown()

  function shutdown(error) {
    if (closing) return closing
    port.removeEventListener("disconnect", disconnected)
    signal?.removeEventListener("abort", cancelled)
    pending?.reject(error || new Error(closed))
    // Initiate close in this event turn, even when the underlying USB read
    // takes time to cancel. A closing document may not run another turn.
    const stopped = reader?.cancel()
    reader?.releaseLock()
    writer?.releaseLock()
    closing = Promise.allSettled([stopped, port.close()]).then(() => {
      if (error && verified && !restarting) onDisconnect?.(error)
    })
    return closing
  }

  async function readLines() {
    const decoder = new TextDecoder()
    let tail = ""
    try {
      while (!closing) {
        const { value, done } = await reader.read()
        if (done) break
        const lines = (tail + decoder.decode(value, { stream: true })).split("\n")
        tail = lines.pop()
        if (tail.length > 1024) tail = "…" // discard oversized console lines
        for (const raw of lines) {
          const line = raw.replace(/\r$/, "")
          if (!pending) continue
          const matches = pending.boot ? line === bootReply : line.startsWith(pending.prefix)
          if (!matches && !line.startsWith("@E,")) continue
          if (line === "@S,OK" || line === bootReply) restarting = true
          pending.resolve(line)
          pending = null
        }
      }
    } catch { /* read failure or unplug */ }
    disconnected()
  }

  // No transaction IDs on the wire. A timeout invalidates the connection so
  // a late response can never be mistaken for a subsequent poll or write.
  async function exchange(command, parse) {
    if (closing) throw new Error(closed)
    // The firmware's single-byte boot shortcut is only available after @H.
    const boot = command === "B"
    if (boot && !verified) throw new Error(upgrade)
    const failureMessage = !verified ? upgrade : boot ? bootFailed : lost
    let timer
    let line
    try {
      line = await new Promise((resolve, reject) => {
        const reply = new Promise(received => {
          pending = { boot, prefix: command.slice(0, 2) + ",", resolve: received, reject }
        })
        timer = setTimeout(() => reject(new Error(failureMessage)), 2000)
        const sent = writer.write(encoder.encode(boot ? command : command + "\n"))
        Promise.all([reply, sent]).then(([response]) => resolve(response), reject)
      })
    } catch (error) {
      const failure = new Error(closing ? error.message : failureMessage)
      await shutdown(failure)
      throw failure
    } finally {
      clearTimeout(timer)
      pending = null
    }
    // Early protocol 2 builds have four outputs and don't recognize @C.
    if (command === "@C" && line === "@E,Invalid request") return 4
    if (line.startsWith("@E,")) throw new Error(verified ? line.slice(3) || "CrossPad rejected the command." : upgrade)
    try {
      if (!parse && line !== (boot ? bootReply : command.slice(0, 2) + ",OK")) throw new Error(lost)
      const result = parse?.(line.split(","))
      if (restarting) await shutdown()
      return result
    } catch {
      const failure = new Error(verified ? lost : upgrade)
      await shutdown(failure)
      throw failure
    }
  }

  function request(command, parse) {
    const task = queue.then(() => exchange(command, parse))
    queue = task.catch(() => {}) // @E rejects one request without poisoning the queue
    return task
  }

  try {
    signal?.throwIfAborted()
    signal?.addEventListener("abort", cancelled, { once: true })
    reader = port.readable.getReader()
    writer = port.writable.getWriter()
    port.addEventListener("disconnect", disconnected)
    readLines()
    // This is the only command safe to send to a legacy serial console.
    hello = await request("@H", parseInfo)
    hello.outputCount = hello.protocol === 1 ? 3 : await request("@C", parseOutputCount)
    signal?.throwIfAborted()
    if (closing) throw new Error(lost)
    verified = true
  } catch (error) {
    await shutdown()
    signal?.throwIfAborted()
    throw error
  }

  const { protocol, outputCount } = hello
  return {
    close: () => shutdown(),
    async info() {
      if (closing) throw new Error(closed)
      if (!hello) return request("@H", fields => {
        const profile = parseInfo(fields)
        if (profile.protocol !== protocol) throw new Error(lost)
        return { ...profile, outputCount }
      })
      const result = hello
      hello = null
      return result
    },
    async poll(player) {
      return request("@T" + index(player, 1, 8), fields => parseState(fields, player))
    },
    async pair(start) {
      if (typeof start !== "boolean") throw new TypeError("Expected a pairing switch.")
      return request(start ? "@P1" : "@P0")
    },
    async motor(player, motor) {
      return request("@V" + index(player, 1, 8) + index(motor, 0, 3))
    },
    async map(values) {
      if (!Array.isArray(values) || values.length !== 16) throw new RangeError("Expected 16 button assignments.")
      const encoded = Array.from(values, v => String.fromCharCode(65 + index(v, 0, 16))).join("")
      hello = null
      return request("@M" + encoded)
    },
    async modes(input, output) {
      const command = "@S" + index(input, 0, protocol === 1 ? 1 : 2) + index(output, 0, outputCount - 1)
      hello = null
      return request(command, fields => {
        if (fields.length !== 2) throw new Error(lost)
        if (fields[1] === "OK") return "restart"
        if (output === 0 && fields[1] === "LIVE") return "live"
        throw new Error(lost)
      })
    },
    async bootloader() {
      hello = null
      return request("B")
    },
  }
}
