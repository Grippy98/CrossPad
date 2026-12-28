import test from 'node:test'
import assert from 'node:assert/strict'
import { assigned, idle, identity, inputChoices, names, physical, ready, refreshProfile, swapAB, joinedPlayers, playerName, startPairing } from '../src/pads.js'

test('three input modes are available in preview and protocol 2, only two on protocol 1', () => {
  const choices = ['Xbox only', 'Mixed', 'BLE only']
  assert.deepEqual(inputChoices(null), choices)
  assert.deepEqual(inputChoices({protocol: 2}), choices)
  assert.deepEqual(inputChoices({protocol: 1}), choices.slice(0, 2))
})

test('live input readback keeps a draft mapping separate from the saved layout', () => {
  const mixed = { input: 1, ble: true, map: identity }
  const bluetooth = { input: 2, ble: true, map: [...identity] }
  const draft = swapAB(identity)
  const updated = refreshProfile({ info: mixed, input: 2, map: draft }, bluetooth)
  assert.equal(updated.info, bluetooth)
  assert.equal(updated.input, 2)
  assert.equal(updated.map, draft)
  assert.deepEqual(updated.info.map, identity)
})

test('BOOT changes follow the device until the user edits the input selection', () => {
  const mixed = { input: 1, map: identity }
  const xbox = { input: 0, map: identity }
  const bluetooth = { input: 2, map: identity }
  let profile = refreshProfile({ info: null, input: 2, map: swapAB(identity) }, xbox)
  assert.equal(profile.input, 0)
  assert.equal(profile.map, identity)
  profile = refreshProfile(profile, mixed)
  assert.equal(profile.input, 1)
  profile = refreshProfile({ ...profile, input: 2 }, xbox)
  assert.equal(profile.input, 2) // polling while the user edits
  assert.equal(profile.info.input, 0)
  profile = refreshProfile(profile, bluetooth)
  assert.equal(refreshProfile(profile, mixed).input, 1) // draft is now applied
})

test('read the actual starting roster before opening pairing, without inferring any arrivals', async () => {
  const calls = []
  const device = {
    async poll(player) { calls.push(['poll', player]); return { mask: 5, pair: 0 } },
    async pair(start) { calls.push(['pair', start]) },
  }
  const initial = await startPairing(device, 3)
  assert.deepEqual(calls, [['poll', 3], ['pair', true]])
  assert.deepEqual(initial, { mask: 5 })
  assert.deepEqual(joinedPlayers(initial.mask, 5), [])
  assert.deepEqual(joinedPlayers(initial.mask, 1), [])
  assert.deepEqual(joinedPlayers(initial.mask, 0b10000011), [2, 8])
})

test('failed roster read does not start pairing and a rejected pairing request is reported', async () => {
  const device = {
    async poll() { throw new Error('Disconnected') },
    async pair() { throw new Error('Pairing declined') },
  }
  await assert.rejects(startPairing(device, 1), /Disconnected/)
  device.poll = async () => ({ mask: 0 })
  await assert.rejects(startPairing(device, 1), /Pairing declined/)
})

test('controller arrival identifies the player and the actual controller family or side', () => {
  assert.equal(playerName({player: 1, kind: 0}), 'Player 1 · Xbox Wireless')
  assert.equal(playerName({player: 2, kind: 1}), 'Player 2 · Switch 2 Pro')
  assert.equal(playerName({player: 4, kind: 2}), 'Player 4 · Joy-Con 2 (L)')
  assert.equal(playerName({player: 8, kind: 3}), 'Player 8 · Joy-Con 2 (R)')
})

test('A/B swaps only two assignments, including custom targets, and is reversible', () => {
  const original = [5, 16, ...identity.slice(2)]
  const swapped = swapAB(original)
  assert.deepEqual(swapped, [16, 5, ...identity.slice(2)])
  assert.deepEqual(swapAB(swapped), original)
  assert.equal(assigned(1, swapped), 0)
  assert.equal(assigned(2, swapped), 32)
  assert.equal(assigned(1, swapAB(identity)), 2)
})

test('duplicate buttons merge, all 16 bits and all 8 player IDs are represented', () => {
  assert.equal(assigned(65535, identity), 65535)
  assert.equal(assigned(3, [15,15,...identity.slice(2)]), 32768)
  assert.deepEqual(ready(0b10001001), [1,4,8])
})

test('offline previews have neutral inputs, no connected players and separate Joy-Con layouts', () => {
  assert.equal(idle.kind, -1)
  assert.deepEqual(ready(idle.mask), [])
  assert.equal(idle.buttons, 0)
  assert.deepEqual(idle.axes, [0, 0, 0, 0])
  assert.deepEqual(idle.triggers, [0, 0])
  assert.equal(names.length, 4)
  assert.equal(physical[2][15], 'Capture')
  assert.equal(physical[3][14], 'Home')
})
