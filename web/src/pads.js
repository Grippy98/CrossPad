export const labels = ['A', 'B', 'X', 'Y', 'LB', 'RB', 'View', 'Menu', 'L3', 'R3', 'Up', 'Down', 'Left', 'Right', 'Guide', 'Share']
export const identity = labels.map((_, i) => i)
export const names = ['Xbox Series', 'Switch 2 Pro', 'Joy-Con 2 (L)', 'Joy-Con 2 (R)']
export const inputs = ['Xbox only', 'Mixed', 'BLE only']
export const inputChoices = info => info?.protocol === 1 ? inputs.slice(0, 2) : inputs
export const outputs = ['USB HID', 'XInput', 'Switch 2 Pro', 'Switch (wired)', 'Switch Dual']
export const outputChoices = info => info ? outputs.slice(0, info.outputCount) : outputs
export const idle = { mask: 0, pair: 0, player: 1, kind: -1, buttons: 0, axes: [0, 0, 0, 0], triggers: [0, 0] }
export const players = Array.from({ length: 8 }, (_, i) => i + 1)
export const ready = mask => players.filter(p => mask & (1 << (p - 1)))
export const joinedPlayers = (previous, mask) => ready(mask & ~previous)
export const playerName = ({ player, kind }) => 'Player ' + player + ' · ' + (kind === 0 ? 'Xbox Wireless' : names[kind])

// Read the starting roster before opening the window, including when the
// user connects and pairs in a single click.
export async function startPairing(device, player) {
  const { mask } = await device.poll(player)
  await device.pair(true)
  return { mask }
}

export const physical = [
  labels,
  ['B', 'A', 'Y', 'X', 'L', 'R', '−', '+', 'L3', 'R3', 'Up', 'Down', 'Left', 'Right', 'Home', 'Capture'],
  ['←', '↓', '↑', '→', 'SL', 'SR', '−', null, 'Stick', null, null, null, null, null, null, 'Capture'],
  ['A', 'X', 'B', 'Y', 'SL', 'SR', null, '+', 'Stick', null, null, null, null, null, 'Home', null],
]
export const same = (a, b) => a.every((v, i) => v === b[i])
// BOOT can change the active input while the configurator is open. Compare
// each editor with the last readback so polling never overwrites local edits.
export function refreshProfile(previous, info) {
  const saved = previous.info
  return {
    info,
    input: saved && previous.input !== saved.input ? previous.input : info.input,
    map: saved && !same(previous.map, saved.map) ? previous.map : info.map,
  }
}

export const swapAB = map => [map[1], map[0], ...map.slice(2)]
export function assigned(buttons, map) {
  return map.reduce((mask, target, i) => (buttons & (1 << i)) && target < 16 ? mask | (1 << target) : mask, 0)
}
