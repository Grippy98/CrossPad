import test from 'node:test'
import assert from 'node:assert/strict'
import { assigned, demoDevice, identity, ready, swapAB } from '../src/pads.js'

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

test('demo sessions isolate mapping changes and expose separate Joy-Con players', async () => {
  const client = demoDevice()
  await client.map(swapAB(identity))
  assert.deepEqual((await client.info()).map, swapAB(identity))
  assert.deepEqual((await demoDevice().info()).map, identity)
  assert.equal((await client.poll(3)).kind, 2)
  assert.equal((await client.poll(4)).kind, 3)
})
