export const labels = ['A', 'B', 'X', 'Y', 'LB', 'RB', 'View', 'Menu', 'L3', 'R3', 'Up', 'Down', 'Left', 'Right', 'Guide', 'Share']
export const identity = labels.map((_, i) => i)
export const names = ['Xbox Series', 'Switch 2 Pro', 'Joy-Con 2 (L)', 'Joy-Con 2 (R)']
export const outputs = ['USB HID', 'XInput', 'Switch 2 Pro']
export const idle = { mask: 0, pair: 0, player: 1, kind: -1, buttons: 0, axes: [0, 0, 0, 0], triggers: [0, 0] }
export const players = Array.from({ length: 8 }, (_, i) => i + 1)
export const ready = mask => players.filter(p => mask & (1 << (p - 1)))
export const physical = [
  labels,
  ['B', 'A', 'Y', 'X', 'L', 'R', '−', '+', 'L3', 'R3', 'Up', 'Down', 'Left', 'Right', 'Home', 'Capture'],
  ['←', '↓', '↑', '→', 'SL', 'SR', '−', null, 'Stick', null, null, null, null, null, null, 'Capture'],
  ['A', 'X', 'B', 'Y', 'SL', 'SR', null, '+', 'Stick', null, null, null, null, null, 'Home', null],
]
export const same = (a, b) => a.every((v, i) => v === b[i])
export const swapAB = map => [map[1], map[0], ...map.slice(2)]
export function assigned(buttons, map) {
  return map.reduce((mask, target, i) => (buttons & (1 << i)) && target < 16 ? mask | (1 << target) : mask, 0)
}

// This session is entirely in memory. Only a user gesture on Connect USB
// can open a real serial port.
export function demoDevice() {
  const profile = { version: 'Demo', mixed: true, ble: true, xbox: 1, nintendo: 3, slots: 4, map: identity }
  let until = 0
  return {
    demo: true,
    info: async () => ({ ...profile }),
    poll: async player => {
      const kind = player - 1
      const t = performance.now() / 1000 + kind
      const buttons = [0, 1, 2, 3, 4, 5, 8]
      const phase = Math.sin(t * 1.4)
      // Show that either side can register a bumper and trigger at once.
      const shoulders = phase > .8 ? 16 : phase < -.8 ? 32 : 0
      return {
        mask: 15, player, kind, pair: Math.max(0, Math.ceil((until - Date.now()) / 1000)),
        rate: 120, battery: 3, rssi: -52, buttons: shoulders | (1 << buttons[Math.floor(t * 1.4) % buttons.length]),
        axes: [Math.cos(t * 2) * .78, Math.sin(t * 2) * .78,
          kind < 2 ? Math.cos(t * 1.6) * .5 : 0, kind < 2 ? Math.sin(t * 1.6) * .5 : 0],
        triggers: [Math.max(0, Math.sin(t * 1.4)), Math.max(0, -Math.sin(t * 1.4))].map(v => kind ? Math.round(v) : v),
      }
    },
    pair: async start => { until = start ? Date.now() + 60000 : 0 },
    map: async values => { profile.map = values.slice() },
    motor: async () => {},
    close: async () => {},
  }
}
