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
  return <div className="mode-body">
    <Modes title="Input mode" detail="Mixed combines Xbox Wireless and Bluetooth LE. Use Bluetooth LE for Joy-Con 2 and Switch 2 Pro."
      choices={inputChoices(info)} value={input} change={setInput} disabled={busy}/>
    <Modes title="USB output" detail={output === 3
      ? 'Experimental USB output for one player on the original Nintendo Switch. Original Switch controllers cannot pair wirelessly with CrossPad.'
      : 'Use USB HID to configure CrossPad. XInput is for Windows. Switch 2 Pro carries one player.'}
      choices={outputChoices(info)} value={output} change={setOutput} disabled={busy}>
      {output === 3 && <p role="status">Xbox buttons map by position. Analog triggers act as digital buttons. Motion and rumble are unavailable.</p>}
    </Modes>
    <button className="accent" disabled={busy || !info || (info.input === input && !output)} onClick={apply}>
      {output ? 'Apply modes' : 'Apply input mode'}
    </button>
    <p className="note">{!info ? 'Connect to see supported modes. BLE only and Switch (wired) require development firmware.' :
      output ? 'Changing output disconnects USB. To reconnect, tap BOOT with the display lit until USB HID appears.' :
      info?.protocol === 1 ? 'Older firmware may restart after an input change. Saved pairings are kept.' :
      'Changing input keeps USB connected and preserves your pairings.'}</p>
  </div>
}
