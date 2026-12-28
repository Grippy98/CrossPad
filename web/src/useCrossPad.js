import { useState, useRef, useEffect } from 'react'
import { connectUSB } from './serial'
import { demoDevice, idle, identity, ready, outputs, same } from './pads'

export function useCrossPad() {
  const [client, setClient] = useState(null)
  const [busy, setBusy] = useState(false)
  const [info, setInfo] = useState(null)
  const [player, setPlayer] = useState(1)
  const [paired, setPaired] = useState(false)
  const [sample, setSample] = useState(idle)
  const [other, setOther] = useState(null)
  const [map, setMap] = useState(identity)
  const [mixed, setMixed] = useState(true)
  const [output, setOutput] = useState(0)
  const [motor, setMotor] = useState(-1)
  const [message, setMessage] = useState(null)
  const current = useRef(null)
  const motorTimer = useRef()
  const picker = useRef(null)
  const notify = (text, error = false) => setMessage({ text, error })
  const dirty = !same(map, info?.map ?? identity)

  function clear() {
    current.current = null
    clearTimeout(motorTimer.current)
    setClient(null)
    setMotor(-1)
    setInfo(null)
    setSample(idle)
    setOther(null)
    setPlayer(1)
    setPaired(false)
    setMixed(true)
    setOutput(0)
    setMap(identity)
  }

  async function act(fn) {
    if (busy) return
    setBusy(true)
    setMessage(null)
    try { await fn() }
    catch (error) { if (error.name !== 'AbortError') notify(error.message, true) }
    finally { picker.current = null; setBusy(false) }
  }
  function connect(demo = false) {
    return act(async () => {
      if (client) {
        clear()
        await client.close()
        return
      }
      picker.current = new AbortController()
      const device = demo ? demoDevice() : await connectUSB(error => {
        if (current.current === device) {
          clear()
          notify(error.message, true)
        }
      }, picker.current.signal)
      current.current = device
      try {
        const profile = await device.info()
        if (current.current !== device) return
        setClient(device)
        setInfo(profile)
        setMap(profile.map)
        setMixed(profile.mixed)
        setOutput(0)
      } catch (error) {
        clear()
        await device.close()
        throw error
      }
    })
  }

  useEffect(() => {
    if (!client) return
    let stopped = false, timer, counterpart, lastRefresh = 0, lastMask
    async function read() {
      try {
        const state = await client.poll(player)
        if (stopped) return
        const available = ready(state.mask)
        if (state.kind < 0 && available.length) {
          setPlayer(available[0])
          return
        }
        // A pair is a view only. Each side retains its own input report.
        let partner = null
        if (paired && state.kind >= 2) {
          const wanted = state.kind === 2 ? 3 : 2
          if (state.mask !== lastMask) counterpart = null
          if (!counterpart) {
            for (const id of available) {
              if (id === player) continue
              const next = await client.poll(id)
              if (stopped) return
              if (next.kind === wanted) { partner = next; break }
            }
            counterpart = partner?.player ?? -1
          } else if (counterpart > 0) {
            const next = await client.poll(counterpart)
            if (next.kind === wanted) partner = next
            else counterpart = null
          }
        }
        if (stopped) return
        setSample(state)
        setOther(partner)
        if (lastMask !== state.mask || Date.now() - lastRefresh > 3500) {
          const latest = await client.info()
          if (stopped) return
          setInfo(latest)
          lastRefresh = Date.now()
        }
        lastMask = state.mask
        timer = setTimeout(read, document.hidden ? 400 : 32)
      } catch (error) {
        if (stopped || client !== current.current) return
        clear()
        notify(error.message, true)
        await client.close()
      }
    }
    read()
    return () => { stopped = true; clearTimeout(timer) }
  }, [client, player, paired])

  useEffect(() => {
    const handle = () => {
      const device = current.current
      if (device) { clear(); device.close() }
    }
    window.addEventListener('pagehide', handle)
    return () => window.removeEventListener('pagehide', handle)
  }, [])

  function save() {
    return act(async () => {
      await client.map(map)
      const result = await client.info()
      if (client !== current.current) return
      if (!same(result.map, map)) throw new Error('Mapping readback failed. Reconnect to check your saved layout.')
      setInfo(result)
      notify(client.demo ? 'Demo layout updated. Nothing was written to a device.' : 'Mapping saved and verified on CrossPad.')
    })
  }

  function apply() {
    return act(async () => {
      const summary = (mixed ? 'Mixed' : 'Xbox only') + ' input and ' + outputs[output] + ' output'
      if (client.demo) {
        notify('Demo preview of ' + summary + '. No hardware changed.')
        return
      }
      if (!window.confirm('Restart CrossPad with ' + summary + '? USB will disconnect.' +
        (output ? ' Use BOOT to return to USB HID before reconnecting.' : '') +
        (dirty ? ' Your unsaved mapping will be discarded.' : ''))) return
      await client.modes(mixed, output)
      clear()
      notify('CrossPad is restarting with ' + summary + '. ' +
        (output ? 'To configure again, tap BOOT while the screen is lit until USB HID appears.' : 'Choose Connect USB after the restart.'))
    })
  }

  function pulse(index) {
    return act(async () => {
      await client.motor(player, index)
      if (client !== current.current) return
      clearTimeout(motorTimer.current)
      setMotor(index)
      motorTimer.current = setTimeout(() => setMotor(-1), 550)
    })
  }
  const pair = () => act(() => client.pair(!sample.pair))
  return { client, info, busy, connect, cancelPicker: () => picker.current?.abort(), message, setMessage, apply, save, pulse, pair,
    mixed, setMixed, output, setOutput, map, setMap, dirty, player, setPlayer, paired, setPaired,
    sample: sample.player === player ? sample : idle, other, motor }
}
