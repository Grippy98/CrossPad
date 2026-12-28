import React, { useState } from 'react'
import { createRoot } from 'react-dom/client'
import { Activity, ArrowLeftRight, ArrowUpRight, ChevronDown, Gamepad2, Info, Layers,
  Cpu, Radio, Settings, SlidersHorizontal, Unplug, Usb, X } from 'lucide-react'
import { useCrossPad } from './useCrossPad'
import { labels, names, outputs, physical, ready, assigned, swapAB, same, identity, idle } from './pads'
import Controller from './Controller'
import JoyCon from './JoyCon'
import Pro from './Pro'
import Firmware from './Firmware'
import './style.css'
import './pairing.css'

const github = 'https://github.com/Grippy98/CrossPad'
const pages = ['Controller test', 'Button mapping', 'Device settings']
const icons = [Gamepad2, Layers, Settings]
const motors = ['Left grip', 'Right grip', 'Left trigger', 'Right trigger']
const battery = ['Low', 'Fair', 'Good', 'Full']
const drawingNames = [...names, 'Joy-Con 2 pair']

function Panel({ title, icon: Icon, children, className = '' }) {
  return <section className={'panel ' + className}>
    <h2><Icon aria-hidden="true"/>{title}</h2>{children}
  </section>
}

function Stick({ title, x, y }) {
  const length = Math.max(1, Math.hypot(x, y))
  const number = v => Math.abs(v) < .005 ? '0.00' : v.toFixed(2)
  return <div className="stick"><strong>{title}</strong>
    <div className="plot"><i style={{ left: (50 + 50*x/length)+'%', top: (50 - 50*y/length)+'%' }}/></div>
    <div className="coords"><span>X {number(x)}</span><span>Y {number(y)}</span></div>
  </div>
}

function Live({ sample, kind, map }) {
  const [x, y, u, v] = sample.axes
  const pairs = [['LB', 'LT', 'RB', 'RT'], ['L', 'ZL', 'R', 'ZR'], ['SL', 'L', 'SR', 'ZL'], ['SL', 'R', 'SR', 'ZR']][kind]
  const buttons = labels.filter((_, i) => sample.buttons & (1 << i))
  const active = assigned(sample.buttons, map)
  const displayed = labels.filter((_, i) => active & (1 << i))
  return <Panel title="Live inputs" icon={Activity} className="live">
    <div className="readings">
      <div className="sticks"><Stick title="Left stick" x={x} y={y}/>
        <Stick title="Right stick" x={u} y={v}/></div>
      <div className="triggers"><h3>Bumpers and triggers</h3>
        {sample.triggers.map((v, i) => {
          const held = Boolean(sample.buttons & (1 << (4+i)))
          const [bumper, trigger] = pairs.slice(2*i, 2*i+2)
          return <div key={i}>
            <b className={held ? 'held' : ''} aria-label={bumper + (held ? ' pressed' : ' released')}>{bumper}</b>
            <b className={v > 0 ? 'held' : ''}>{trigger}</b>
            <meter min="0" max="1" value={v} aria-label={trigger + ' pressure'}/>
            <span>{Math.round(v*100)}%</span>
          </div>
        })}
      </div>
      <div className="buttons"><h3>Buttons</h3><div className="pressed">
        {!buttons.length ? 'No buttons pressed' : <>
          {labels.map((name,i) => sample.buttons & (1 << i) ?
            <b key={i}>{physical[kind][i] ?? name}</b> : null)}
          {kind !== 0 || active !== sample.buttons ? <small>Output → {displayed.join(' + ') || 'Disabled'}</small> : null}
        </>}
      </div></div>
    </div>
  </Panel>
}

function Select({ label, value, onChange, options, className = '' }) {
  return <label className={'picker ' + className}>
    <select aria-label={label} value={value} onChange={event => onChange(Number(event.target.value))}>
      {options.map(([i, name]) => <option key={i} value={i}>{name}</option>)}
    </select><ChevronDown size={16} aria-hidden="true"/>
  </label>
}

function Canvas({ device: d, mapping, view, setView, selected, choose }) {
  const { sample: s, client, player, other, paired } = d
  const live = s.kind >= 0
  const kind = live ? s.kind : view === 4 ? 2 : view
  const showBoth = live ? paired && kind >= 2 : view === 4
  const props = { buttons: s.buttons, axes: s.axes, triggers: s.triggers, motor: d.motor,
    selected: mapping ? selected : undefined, onSelect: mapping ? choose : undefined }
  const options = ready(s.mask)
  const stats = [s.rssi ? s.rssi + ' dBm' : null, s.rate + ' Hz', battery[s.battery] && 'Battery ' + battery[s.battery]].filter(Boolean)
  const hint = mapping ? 'Select a button on the controller or in the list.' :
    !client ? 'Connect your dongle in USB HID mode' :
    !live ? (d.pairSeconds ? 'Waiting for a controller…' : 'Choose Pair controller to add a player') :
    showBoth ? (other ? 'Players ' + player + ' and ' + other.player + ' · Inputs show player ' + player : 'Waiting for the other Joy-Con 2') :
    stats.join(' · ')
  return <section className="panel canvas">
    <div className="canvas-head">
      <Gamepad2 aria-hidden="true"/>
      {options.length ? <Select label="Player" value={player} onChange={p => { d.setPlayer(p); d.setPaired(false) }}
        options={options.map(p => [p, 'Player ' + p])} className="player"/> :
        <strong>{mapping ? 'Physical button' : 'Player 1'}</strong>}
      {live && kind < 2 && <span className="model">{kind ? names[1] : 'Xbox Wireless'}</span>}
      {live && kind >= 2 && <Select label="Joy-Con view" value={paired ? 1 : 0}
        onChange={v => d.setPaired(Boolean(v))} options={[[0,names[kind]], [1,drawingNames[4]]]}/>}
      {!live && <Select label="Preview controller" value={view} onChange={setView}
        options={drawingNames.map((name, i) => [i, name])}/>}
      {!mapping && <span className={'live-label dot ' + (live ? 'online' : '')}>
        {live ? 'Live' : 'Waiting for input'}</span>}
    </div>
    <div className="drawing">
      <div className="hardware">
        {kind === 0 ? <Controller {...props}/> : kind === 1 ? <Pro {...props}/> :
          <JoyCon {...props} side={kind} other={showBoth ? (other ?? idle) : null}/>}
      </div>
      <p>{hint}</p>
    </div>
  </section>
}

function Test({ device: d, ...preview }) {
  const canPulse = d.sample.kind === 0 && d.client
  const kind = d.sample.kind >= 0 ? d.sample.kind : preview.view === 4 ? 2 : preview.view
  return <>
    <div className="columns"><Canvas device={d} {...preview}/>
      <Live sample={d.sample} kind={kind} map={d.info?.map ?? identity}/></div>
    <div className="panel bar rumble"><h2><Radio/>Rumble test</h2>
      {d.sample.kind > 0 ? <span>Motor tests are available on Xbox controllers.</span> :
        motors.map((name,i) => <button key={name} className={d.motor === i ? 'pulse' : ''}
          disabled={!canPulse || d.busy} onClick={() => d.pulse(i)}>{name}</button>)}
    </div>
  </>
}

function Mapping({ device: d, ...preview }) {
  const [selected, setSelected] = useState(0)
  const kind = d.sample.kind >= 0 ? d.sample.kind : preview.view === 4 ? 2 : preview.view
  function choose(i) {
    setSelected(i)
    document.getElementById('map-' + i)?.focus()
  }
  function change(values) {
    d.setMap(values)
    d.setMessage(null)
  }
  return <>
    <div className="columns mapping">
      <Canvas device={d} {...preview} mapping selected={selected} choose={choose}/>
      <Panel title="Assignments" icon={Layers} className="map">
        <div className="routes">{labels.map((name, i) => {
          const source = physical[kind][i]
          return <label key={i} className={(selected === i ? 'chosen ' : '') + (d.map[i] !== i ? 'modified' : '')}>
            <span>{source ?? name}{kind !== 0 && (source !== name) && <small>{source ? ' ('+name+')' : ' *'}</small>}</span>
            <select id={'map-' + i} aria-label={'Map ' + name} value={d.map[i]} disabled={d.busy}
              onFocus={() => setSelected(i)}
              onChange={event => change(d.map.map((v, j) => i === j ? Number(event.target.value) : v))}>
              {[...labels, 'Disabled'].map((target, j) => <option key={target} value={j}>{target}</option>)}
            </select>
          </label>
        })}</div>
      </Panel>
    </div>
    <div className="panel bar map-bar">
      <span><Info size={19}/> {d.dirty && d.client ? 'Unsaved changes · All players and USB modes' : d.client ? 'Applies to all players and USB modes' : 'Preview only · Connect USB to load and save'}</span>
      <button disabled={d.busy} onClick={() => { change(swapAB(d.map)); setSelected(0) }}><ArrowLeftRight size={18}/>Swap A/B</button>
      <button disabled={d.busy || same(d.map, identity)} onClick={() => change(identity)}>Reset to default</button>
      <button className="accent" disabled={!d.client || !d.dirty || d.busy} onClick={d.save}>Save mapping</button>
    </div>
    {kind > 0 && <p className="note">Assignments use Xbox positions. Parentheses show the equivalent Xbox button.
      {kind >= 2 && ' * This Joy-Con has no matching button. The assignment still applies to other players.'}</p>}
  </>
}

function Modes({ title, detail, choices, value, change, disabled }) {
  return <fieldset disabled={disabled} aria-label={title}>
    <div><h3>{title}</h3><p>{detail}</p></div>
    <div>{choices.map((text, i) => <label key={text}>
      <input type="radio" name={title} value={i} checked={value === i} onChange={() => change(i)}/>{text}
    </label>)}</div>
  </fieldset>
}

function Device({ device: d }) {
  const { info, sample, busy } = d
  return <div className="columns settings">
    <Panel title="Modes" icon={SlidersHorizontal}>
      <div className="mode-body">
        <Modes title="Input mode" detail="Mixed combines Xbox Wireless with Switch 2 controllers using Bluetooth LE."
          choices={['Mixed', 'Xbox only']} value={d.mixed ? 0 : 1} change={i => d.setMixed(i === 0)} disabled={busy}/>
        <Modes title="USB output" detail="Use USB HID to configure CrossPad. XInput is for Windows. Switch 2 Pro carries one player."
          choices={outputs} value={d.output} change={d.setOutput} disabled={busy}/>
        <button className="accent" disabled={busy || !info || (info.mixed === d.mixed && !d.output)} onClick={d.apply}>Apply and restart</button>
        <p className="note">{d.output ? 'To reconnect after the restart, tap BOOT while the display is on until USB HID appears.' :
          'A restart disconnects USB briefly. Saved pairings are kept.'}</p>
      </div>
    </Panel>
    <Panel title="Device" icon={Usb} className="device">
      <dl>{[['Firmware', info?.version], ['Connected', info && ready(sample.mask).length],
        ['Saved Xbox', info?.xbox], ['Saved Switch 2', info?.nintendo], ['Bluetooth LE', info && (info.ble ? 'On' : info.mixed ? 'Unavailable' : 'Off')]]
        .map(([title, text]) => <div key={title}><dt>{title}</dt><dd>{text ?? '—'}</dd></div>)}</dl>
      {!d.pairSeconds && <p className="note">{!info ? 'Connect CrossPad in USB HID mode using desktop Chrome.' :
        'Choose Pair controller above to start a 60-second pairing window.'}</p>}
    </Panel>
  </div>
}

function App() {
  const [page, setPage] = useState(0)
  const [view, setView] = useState(0)
  const d = useCrossPad(page !== 1)
  const [firmware, setFirmware] = useState(false)
  function toggle() {
    if (d.client && d.dirty && !window.confirm('Disconnect and discard unsaved assignments?')) return
    d.connect()
  }
  const props = {device: d, view, setView}
  return <>
    <header><div className="container header">
      <div className="brand"><img src="./crosspad.svg" alt=""/>CrossPad</div>
      <nav aria-label="Configurator">
        {pages.map((name, i) => {
          const Icon = icons[i]
          return <button key={name} aria-current={page === i ? 'page' : undefined}
            onClick={() => { setPage(i); d.setMessage(null) }}><Icon/>{name}</button>
        })}
      </nav>
      <button className="connect" onClick={toggle} disabled={d.busy}>
        {d.client ? <Unplug/> : <Usb/>}{d.client ? 'Disconnect' : 'Connect USB'}
      </button>
    </div></header>
    <main className="container">
      <div className="title"><h1>{pages[page]}</h1>
        <div className="session"><span className={'dot ' + (d.client ? 'online' : '')}>
          {d.client ? 'Connected' : 'Disconnected'}</span>
          <div className="session-actions">
            <button className="pair-button" disabled={d.busy} onClick={d.pair}
              aria-describedby={d.pairSeconds ? 'pair-guidance' : undefined}>
              <Radio size={18} aria-hidden="true"/>{d.pairSeconds ? 'Stop pairing' : 'Pair controller'}
            </button>
            <button aria-haspopup="dialog" onClick={() => { d.setMessage(null); setFirmware(true) }}
              disabled={d.busy}><Cpu size={18}/>Flash firmware</button>
          </div>
        </div>
      </div>
      {firmware && <Firmware device={d} onDismiss={() => setFirmware(false)}/>}
      {d.busy && !d.client && !firmware && <div className="notice" role="status"><Usb size={19}/>
        <span>Choose CrossPad in the serial port picker. If no picker appears, open this page in desktop Chrome with CrossPad in USB HID mode.</span>
        <button onClick={d.cancelPicker}>Cancel</button></div>}
      {d.message && <div role="status" className={'notice' + (d.message.error ? ' error' : '')}>
        <Info size={19}/><span>{d.message.text}</span>
        <button aria-label="Dismiss" onClick={() => d.setMessage(null)}><X size={18}/></button></div>}
      {d.pairSeconds > 0 && <section className="pair-guide" aria-label="Controller pairing">
        <strong><Radio size={18} aria-hidden="true"/>Pairing <span role="timer" aria-label="Time remaining">{d.pairSeconds}s</span></strong>
        <p id="pair-guidance" role="status">Hold <b>Pair</b> on your Xbox controller until the Xbox light flashes.{' '}
          {d.info?.mixed && d.info?.ble ? <>For Joy-Con 2 or Switch 2 Pro, hold <b>SYNC</b> until the player lights cycle. Pair each Joy-Con separately.</> :
            d.info?.mixed ? 'Bluetooth LE is unavailable. Restart CrossPad to retry.' :
              'For Switch 2 controllers, enable Mixed in Device settings.'}
        </p>
      </section>}
      {page === 0 ? <Test {...props}/> : page === 1 ? <Mapping {...props}/> : <Device {...props}/>}
    </main>
    <footer><div className="container">
      <span>CrossPad · T-Dongle-S3</span>
      <a href={github + '/blob/main/T-Dongle-S3.md#web-configurator'} target="_blank" rel="noreferrer">Setup guide <ArrowUpRight/></a>
      <a href={github} target="_blank" rel="noreferrer">GitHub <ArrowUpRight/></a>
    </div></footer>
  </>
}
createRoot(document.getElementById('root')).render(<App/>)
