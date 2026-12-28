import { useState, useRef, useEffect } from 'react'
import { closeOnExit, connectUSB } from './serial'
import { idle, identity, ready, inputs, outputs, same, refreshProfile, startPairing, joinedPlayers, playerName } from './pads'

const emptyProfile = { info: null, input: 1, map: identity }

export function useCrossPad(autoSelect = true) {
  const [client, setClient] = useState(null)
  const [busy, setBusy] = useState(false)
  const [{ info, input, map }, setProfile] = useState(emptyProfile)
  const [player, setPlayer] = useState(1)
  const [paired, setPaired] = useState(false)
  const [sample, setSample] = useState(idle)
  const [other, setOther] = useState(null)
  const [output, setOutput] = useState(0)
  const [motor, setMotor] = useState(-1)
  const [message, setMessage] = useState(null)
  const current = useRef(null)
  const acting = useRef(false)
  const motorTimer = useRef()
  const picker = useRef(null)
  const pairing = useRef(null)
  const notify = (text, error = false) => setMessage({ text, error })
  const dirty = !same(map, info?.map ?? identity)
  const setInfo = latest => setProfile(previous => refreshProfile(previous, latest))
  const setInput = value => setProfile(previous => ({ ...previous, input: value }))
  const setMap = values => setProfile(previous => ({ ...previous, map: values }))

  function clear() {
    current.current = null
    pairing.current = null
    clearTimeout(motorTimer.current)
    setClient(null)
    setMotor(-1)
    setProfile(emptyProfile)
    setSample(idle)
    setOther(null)
    setPlayer(1)
    setPaired(false)
    setOutput(0)
  }

  async function act(fn) {
    if (busy || acting.current) return false
    acting.current = true
    setBusy(true)
    setMessage(null)
    try { return await fn() }
    catch (error) {
      if (error.name !== 'AbortError') notify(error.message, true)
      return false
    }
    finally { picker.current = null; acting.current = false; setBusy(false) }
  }
  function connect(pairOnConnect = false) {
    return act(async () => {
      if (client) {
        if (pairOnConnect) return
        clear()
        await client.close()
        return
      }
      picker.current = new AbortController()
      const device = await connectUSB(error => {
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
        setOutput(0)
      } catch (error) {
        clear()
        await device.close()
        throw error
      }
      if (pairOnConnect) await openPairing(device)
    })
  }

  async function openPairing(device) {
    const attempt = await startPairing(device, player)
    if (device === current.current) pairing.current = attempt
  }

  function pair() {
    if (!client) return connect(true)
    return act(async () => {
      if (!sample.pair) return openPairing(client)
      await client.pair(false)
      pairing.current = null
    })
  }

  useEffect(() => {
    if (!client || busy) return
    let stopped = false, timer, counterpart, lastRefresh = 0, lastMask
    const inactive = () => stopped || current.current !== client || acting.current
    async function read() {
      if (inactive()) return
      try {
        const state = await client.poll(player)
        if (inactive()) return
        // A physical BOOT press can open the same window as the web button.
        if (state.pair && !pairing.current) pairing.current = { mask: state.mask }
        const attempt = pairing.current
        if (attempt) {
          // Xbox-only firmware closes its window just before input is ready.
          if (state.pair) attempt.until = 0
          else if (!attempt.until) attempt.until = Date.now() + 5000
          const joined = []
          for (const id of joinedPlayers(attempt.mask, state.mask)) {
            const next = id === player ? state : await client.poll(id)
            if (inactive()) return
            if (next.kind >= 0) joined.push(next)
          }
          attempt.mask = state.mask
          if (joined.length) {
            notify(joined.map(p => playerName(p) + ' connected.').join(' '))
            attempt.connected = true
            const latest = joined.at(-1)
            if (autoSelect && latest.player !== player) {
              setPaired(false)
              setOther(null)
              setSample(latest)
              setPlayer(latest.player)
              return
            }
          }
          if (attempt.until && Date.now() >= attempt.until) {
            pairing.current = null
            if (!attempt.connected) notify('Pairing ended. No new controller connected.')
          }
        }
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
              if (inactive()) return
              if (next.kind === wanted) { partner = next; break }
            }
            counterpart = partner?.player ?? -1
          } else if (counterpart > 0) {
            const next = await client.poll(counterpart)
            if (next.kind === wanted) partner = next
            else counterpart = null
          }
        }
        if (inactive()) return
        setSample(state)
        setOther(partner)
        if (lastMask !== state.mask || Date.now() - lastRefresh > 3500) {
          const latest = await client.info()
          if (inactive()) return
          setInfo(latest)
          lastRefresh = Date.now()
        }
        lastMask = state.mask
        timer = setTimeout(read, document.hidden ? 400 : 32)
      } catch (error) {
        if (inactive()) return
        clear()
        notify(error.message, true)
        await client.close()
      }
    }
    read()
    return () => { stopped = true; clearTimeout(timer) }
  }, [client, player, paired, busy, autoSelect])

  useEffect(() => closeOnExit(window, () => {
    picker.current?.abort()
    const device = current.current
    if (device) {
      clear()
      void device.close()
    }
  }), [])

  function save() {
    return act(async () => {
      await client.map(map)
      const result = await client.info()
      if (client !== current.current) return
      if (!same(result.map, map)) throw new Error('Mapping readback failed. Reconnect to check your saved layout.')
      setInfo(result)
      notify('Mapping saved and verified on CrossPad.')
    })
  }

  function apply() {
    return act(async () => {
      const summary = inputs[input] + ' input and ' + outputs[output] + ' output'
      if (output) {
        if (!window.confirm('Switch CrossPad to ' + summary + '? USB will disconnect.' +
          ' Use BOOT to return to USB HID before reconnecting.' +
          (dirty ? ' Your unsaved mapping will be discarded.' : ''))) return
      } else if (info.protocol === 1 && dirty &&
        !window.confirm('Apply ' + inputs[input] + ' input? Older firmware may restart and discard your unsaved mapping.')) return
      const result = await client.modes(input, output)
      if (client !== current.current) return
      if (result === 'live') {
        const latest = await client.info()
        if (client !== current.current) return
        setInfo(latest)
        if (latest.input !== input) throw new Error('CrossPad did not confirm the selected input mode. Try applying it again.')
        notify('Input changed to ' + inputs[input] + '. USB stayed connected.')
        return
      }
      clear()
      notify('CrossPad is switching to ' + summary + '. ' +
        (output ? 'To configure again, tap BOOT while the screen is lit until USB HID appears.' : 'Choose Connect USB after the restart.'))
    })
  }

  function bootloader() {
    return act(async () => {
      if (!client || client !== current.current) throw new Error('Connect CrossPad in USB HID mode first.')
      if (dirty && !window.confirm('Discard your unsaved button mapping and restart CrossPad in bootloader mode?')) return false
      await client.bootloader()
      clear()
      return true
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
  return { client, info, busy, connect, cancelPicker: () => picker.current?.abort(), message, setMessage, apply, bootloader, save, pulse, pair,
    input, setInput, output, setOutput, map, setMap, dirty, player, setPlayer, paired, setPaired,
    sample: sample.player === player ? sample : idle, pairSeconds: sample.pair, other, motor }
}
