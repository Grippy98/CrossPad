import React from 'react'
import { Radio } from 'lucide-react'

// Show instructions for the active radios, even while a mode edit is pending.
export default function PairingGuide({ info: { input, ble, protocol }, seconds }) {
  return <section className="pair-guide" aria-label="Controller pairing">
    <strong><Radio size={18} aria-hidden="true"/>Pairing <span role="timer" aria-label="Time remaining">{seconds}s</span></strong>
    <p id="pair-guidance" role="status">
      {input !== 2 && <>Hold <b>Pair</b> on your Xbox controller until the Xbox light flashes.{' '}</>}
      {input === 0 ? <>For Switch 2 controllers, choose Mixed{protocol === 2 && ' or BLE only'} in Device settings.</> :
        ble ? <>For Joy-Con 2 or Switch 2 Pro, hold <b>SYNC</b> until the player lights cycle. Pair each Joy-Con separately.</> :
          'Bluetooth LE is unavailable. Restart CrossPad to retry.'}
    </p>
  </section>
}
