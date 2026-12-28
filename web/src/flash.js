import { choosePort } from './serial.js'
import { release } from './release.js'

const bootPort = { usbVendorId: 0x303a, usbProductId: 0x1001 }
const tableOffset = 0x8000
const appsOffset = 0x10000
const terminal = { clean() {}, write() {}, writeLine() {} }

async function verify(bytes, asset) {
  if (bytes.length === asset.size && bytes.length > 0) {
    const hash = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes))
    const hex = Array.from(hash, b => b.toString(16).padStart(2, '0')).join('')
    if (hex === asset.sha256) return
  }
  throw new Error(asset.name + ' failed verification. Reload CrossPad and try again.')
}

// Download once. Both slices must also match their separately published files.
export async function firmware(signal) {
  const response = await fetch('./firmware/' + release.full.name + '?v=' + release.version, { signal })
  if (!response.ok) throw new Error('Could not download the firmware. Check your connection and retry.')
  const full = new Uint8Array(await response.arrayBuffer())
  await verify(full, release.full)
  const table = full.subarray(tableOffset, tableOffset + release.table.size)
  const apps = full.subarray(appsOffset)
  await verify(table, release.table)
  await verify(apps, release.apps)
  return { table, apps, full }
}

async function inspect(loader, table, signal) {
  await loader.detectChip('no_reset', 3)
  signal.throwIfAborted()
  if (loader.chip?.CHIP_NAME !== 'ESP32-S3') {
    throw new Error('Wrong chip. CrossPad requires an ESP32-S3.')
  }
  const security = await loader.getSecurityInfo()
  if (loader.secureDownloadMode || security.parsedFlags.SECURE_BOOT_EN !== false ||
      security.parsedFlags.SECURE_DOWNLOAD_ENABLE !== false || security.flashCryptCnt !== 0) {
    throw new Error('CrossPad cannot be installed on a protected board.')
  }
  signal.throwIfAborted()
  await loader.chip.postConnect?.(loader)
  await loader.runStub()
  if (!loader.IS_STUB) throw new Error('Could not start the Espressif flash tool on the dongle.')
  if (await loader.detectFlashSize() !== '16MB') {
    throw new Error('Could not confirm 16 MB of flash. Check that this is the standard T-Dongle-S3.')
  }
  const installed = await loader.readFlash(tableOffset, table.length)
  if (installed.length !== table.length) throw new Error('Could not read the complete partition table.')
  return table.every((byte, i) => installed[i] === byte)
}

// Keep the same open port from inspection to confirmation. A detached device
// invalidates this session, even if the OS reuses the same serial port name.
export async function openInstaller({ signal, status, onDisconnect }) {
  const port = await choosePort(bootPort, signal, 'No port selected. Choose the Espressif USB JTAG/serial port.')
  const { usbVendorId, usbProductId } = port.getInfo()
  if (usbVendorId !== bootPort.usbVendorId || usbProductId !== bootPort.usbProductId) {
    throw new Error('Select the Espressif bootloader port.')
  }

  let transport, closing, used = false
  function close() {
    port.removeEventListener('disconnect', disconnected)
    signal.removeEventListener('abort', close)
    if (transport && !closing) closing = transport.disconnect().catch(() => {})
    return closing
  }
  function disconnected() {
    close()
    onDisconnect()
  }
  port.addEventListener('disconnect', disconnected)
  signal.addEventListener('abort', close, { once: true })

  try {
    status('Downloading and verifying CrossPad…')
    const [{ Transport, ESPLoader }, images] = await Promise.all([import('esptool-js'), firmware(signal)])
    signal.throwIfAborted()
    status('Checking the chip, flash size and partition table…')
    transport = new Transport(port)
    const loader = new ESPLoader({ transport, baudrate: 115200, romBaudrate: 115200, terminal })
    const compatible = await inspect(loader, images.table, signal)
    signal.throwIfAborted()

    async function install(mode, confirmed, progress) {
      signal.throwIfAborted()
      if (used || closing) throw new Error('Select the bootloader again.')
      if (!confirmed || !['apps', 'full'].includes(mode)) throw new Error('Confirm the board and installation first.')
      if (mode === 'apps' && !compatible) throw new Error('The installed partition layout does not match CrossPad.')
      const address = mode === 'apps' ? appsOffset : 0
      const data = images[mode]
      if (!data.length || address + data.length > 16 * 1024 * 1024) throw new Error('Invalid firmware size.')
      used = true
      try {
        // One contiguous write. esptool-js pads the last block and compares
        // the device digest with the image after the final progress callback.
        await loader.writeFlash({
          fileArray: [{ data, address }], flashMode: 'keep', flashSize: 'keep', flashFreq: 'keep',
          eraseAll: false, compress: false,
          reportProgress(_, written, total) {
            signal.throwIfAborted()
            progress(Math.floor(written * 100 / total))
          },
        })
        signal.throwIfAborted()
      } finally { await close() }
    }
    return { compatible, install, close }
  } catch (error) {
    await close()
    // The serial picker can be dismissed while port.open() is still pending.
    if (transport?.baudrate && signal.aborted) await transport.disconnect().catch(() => {})
    throw error
  }
}
