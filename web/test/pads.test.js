import test from 'node:test'
import assert from 'node:assert/strict'
import { assigned, idle, identity, names, physical, ready, swapAB, joinedPlayers, playerName, startPairing } from '../src/pads.js'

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
