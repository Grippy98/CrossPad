import React, { useEffect, useRef, useState } from 'react'
import { ArrowUpRight, CheckCircle2, Cpu, Download, RotateCw, Usb, X } from 'lucide-react'
import { release } from './release'
import { openInstaller } from './flash'
import { closeOnExit } from './serial'

const releaseUrl = 'https://github.com/Grippy98/CrossPad/releases/tag/v' + release.version
const recovery = 'Hold BOOT while plugging the dongle back in, then retry the installation.'

export default function Firmware({ device, onDismiss }) {
  const dialog = useRef(null)
  const operation = useRef(null)
  const [restarted, setRestarted] = useState(false)
  const [status, setStatus] = useState('')
  const [error, setError] = useState('')
  const [board, setBoard] = useState(null)
  const [mode, setMode] = useState('')
  const [confirmed, setConfirmed] = useState(false)
  const [progress, setProgress] = useState(null)
  const [done, setDone] = useState(false)
  const writing = progress !== null
  const locked = writing || device.busy
  const supported = !!navigator.serial && !!window.crypto?.subtle

  useEffect(() => {
    const node = dialog.current
    node.showModal()
    const clean = closeOnExit(window, () => operation.current?.abort())
    // A page restored from the back/forward cache must select its port again.
    function restored(e) { if (e.persisted) node.close() }
    window.addEventListener('pageshow', restored)
    return () => {
      clean()
      window.removeEventListener('pageshow', restored)
      node.close()
    }
  }, [])

  useEffect(() => {
    if (!writing) return
    function warn(e) { e.preventDefault(); e.returnValue = true }
    window.addEventListener('beforeunload', warn)
    return () => window.removeEventListener('beforeunload', warn)
  }, [writing])

  function fail(message) {
    operation.current?.abort()
    setError(message)
    setBoard(null)
    setStatus('')
    setProgress(null)
    setConfirmed(false)
  }

  async function selectPort() {
    const op = new AbortController()
    operation.current = op
    setError('')
    setStatus('Choose the Espressif USB JTAG/serial port in Chrome.')
    try {
      const session = await openInstaller({
        signal: op.signal, status: setStatus,
        onDisconnect: () => fail('The dongle disconnected. ' + recovery),
      })
      if (op.signal.aborted) return
      setBoard(session)
      setMode(session.compatible ? 'apps' : '')
      setStatus('')
    } catch (e) {
      if (!op.signal.aborted) fail(e.message || 'Unable to inspect the dongle. ' + recovery)
    }
  }

  async function install() {
    const { signal } = operation.current
    setProgress(0)
    try {
      await board.install(mode, confirmed, setProgress)
      if (signal.aborted) return
      setDone(true)
      setProgress(null)
    } catch (e) {
      if (!signal.aborted) fail('Installation failed. ' + e.message + ' ' + recovery)
    }
  }

  const message = error || (device.message?.error && device.message.text)
  return <dialog className="firmware" ref={dialog} aria-labelledby="flash-title"
    onCancel={e => { if (locked) e.preventDefault() }} onClose={onDismiss}>
    <div className="flash-header">
      <h2 id="flash-title"><Cpu/>Flash firmware</h2>
      <button disabled={locked} aria-label="Close installer" onClick={() => dialog.current.close()}><X size={20}/></button>
    </div>
    <div className="flash-body">
      <div className="flash-target"><strong>LILYGO T-Dongle-S3</strong>
        <a href={releaseUrl} target="_blank" rel="noreferrer">v{release.version} <ArrowUpRight/></a>
      </div>
      {!supported ? <p role="alert">Open this page over HTTPS in desktop Chrome or Edge to flash via USB.</p>
      : done ? <>
        <h3 role="status"><CheckCircle2/>Firmware installed and verified</h3>
        <p>Unplug the dongle and plug it back in with <strong>BOOT released</strong>. {mode === 'apps'
          ? 'CrossPad will start in the saved USB mode with your pairings and settings.'
          : 'CrossPad will start in USB HID mode with Mixed input.'}</p>
        <p>In USB HID mode, choose <strong>Connect USB</strong> to configure the dongle.</p>
        <button className="connect" onClick={() => dialog.current.close()}>Done</button>
      </> : writing ? <>
        <h3 role="status">{progress === 100 ? 'Verifying the written firmware…' : 'Writing firmware… ' + progress + '%'}</h3>
        <progress aria-label="Firmware write" value={progress} max="100"/>
        <p>Keep the dongle plugged in and this tab open until verification finishes.</p>
      </> : board ? <>
        <h3><CheckCircle2/>ESP32-S3 · 16 MB detected</h3>
        <div role="radiogroup" aria-label="Installation type" className="flash-options">
          <label><input type="radio" name="install" disabled={!board.compatible} checked={mode === 'apps'}
            onChange={() => { setMode('apps'); setConfirmed(false) }}/>
            <span><strong>Update applications</strong>{board.compatible
              ? 'Keeps pairings, USB mode and button mappings.'
              : 'Unavailable. The partition table does not match CrossPad.'}</span></label>
          <label><input type="radio" name="install" checked={mode === 'full'}
            onChange={() => { setMode('full'); setConfirmed(false) }}/>
            <span><strong>Full install</strong>Replaces the current firmware and clears all pairings and settings. Choose this for a new board.</span></label>
        </div>
        {mode && <label className="flash-confirm"><input type="checkbox" checked={confirmed}
          onChange={e => setConfirmed(e.target.checked)}/>
          <span>This is the standard 16 MB T-Dongle-S3.{mode === 'full' && ' I agree to erase its pairings and settings.'}</span>
        </label>}
        <button className="accent" disabled={!mode || !confirmed} onClick={install}><Download size={18}/>
          {mode === 'full' ? 'Erase settings and install' : mode === 'apps' ? 'Install update' : 'Install firmware'}</button>
      </> : status ? <>
        <h3 role="status">{status}</h3>
        <progress aria-label="Preparing the installer"/>
        <p>If no picker appears, open the site directly in desktop Chrome. Close other serial monitors before retrying.</p>
      </> : <>
        {message && <p className="notice error" role="alert">{message}</p>}
        {device.client ? <>
          <h3>Restart in bootloader mode</h3>
          <p>CrossPad v{device.info?.version} is connected. Restarting pauses play and disconnects USB. You’ll choose the bootloader port next.</p>
          {device.info?.version !== release.version && <p className="notice error">Installing v{release.version} will replace v{device.info?.version}. Check the release version before continuing.</p>}
          <button className="connect" disabled={device.busy} onClick={async () => {
            if (await device.bootloader()) setRestarted(true)
          }}><RotateCw size={18}/>{device.busy ? 'Restarting…' : 'Restart in bootloader'}</button>
        </> : <>
          <h3>{restarted ? 'Select the new USB port' : 'Connect in bootloader mode'}</h3>
          {restarted ? <p>Wait for the display to go dark. If no port appears, hold BOOT while plugging the dongle back in.</p>
            : <>
              <p>Hold <strong>BOOT</strong> while plugging in the dongle, then release it. The display stays dark.</p>
              <p>Already running CrossPad? Hold <strong>BOOT for 10 seconds</strong> in any USB mode, then release it.</p>
            </>}
          <p>Choose the <strong>Espressif USB JTAG/serial</strong> port in the browser. CrossPad will check the board and firmware before you confirm installation.</p>
          <button className="connect" onClick={selectPort}><Usb size={19}/>Select bootloader port</button>
        </>}
        <p className="flash-note">For the standard 16 MB board only. The Plus and Dual models are unsupported.</p>
      </>}
    </div>
  </dialog>
}
