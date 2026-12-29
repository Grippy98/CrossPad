import React from 'react'
import { inputChoices, outputChoices } from './pads'

function Modes({ title, detail, choices, value, change, disabled, children }) {
  return <fieldset disabled={disabled} aria-label={title}>
    <div><h3>{title}</h3><p>{detail}</p></div>
    <div>{choices.map((text, i) => <label key={text}>
      <input type="radio" name={title} value={i} checked={value === i} onChange={() => change(i)}/>{text}
    </label>)}{children}</div>
  </fieldset>
}

export default function ModeControls({ device }) {
  const { info, busy, input, setInput, output, setOutput, apply } = device
  const wired = output === 3 || output === 4
  const detail = output === 4
    ? 'Experimental USB output for two wired gamepads. Compatibility with the original Nintendo Switch is unverified.'
    : 'Experimental USB output for one player on the original Nintendo Switch.'
  return <div className="mode-body">
    <Modes title="Input mode" detail="Mixed combines Xbox Wireless and Bluetooth LE. Use Bluetooth LE for Joy-Con 2 and Switch 2 Pro."
      choices={inputChoices(info)} value={input} change={setInput} disabled={busy}/>
    <Modes title="USB output" detail={wired
      ? detail + ' Original Switch controllers cannot pair wirelessly with CrossPad.'
      : 'Use USB HID to configure CrossPad. XInput is for Windows. Switch 2 Pro carries one player.'}
      choices={outputChoices(info)} value={output} change={setOutput} disabled={busy}>
      {wired && <p role="status">Xbox buttons map by position. Analog triggers act as digital buttons. Motion and rumble are unavailable.</p>}
    </Modes>
    <button className="accent" disabled={busy || !info || (info.input === input && !output)} onClick={apply}>
      {output ? 'Apply modes' : 'Apply input mode'}
    </button>
    <p className="note">{!info ? 'Preview only. Connect to see which modes your firmware supports.' :
      output ? 'Changing output disconnects USB. To reconnect, tap BOOT with the display lit until USB HID appears.' :
      info?.protocol === 1 ? 'Older firmware may restart after an input change. Saved pairings are kept.' :
      'Changing input keeps USB connected and preserves your pairings.'}</p>
  </div>
}
