import test from 'node:test'
import assert from 'node:assert/strict'
import { createElement } from 'react'
import { renderToStaticMarkup } from 'react-dom/server'
import { createServer } from 'vite'

async function load(t, name) {
  const server = await createServer({
    server: { middlewareMode: true, hmr: false, ws: false, watch: null },
    optimizeDeps: { noDiscovery: true },
  })
  t.after(() => server.close())
  return (await server.ssrLoadModule('/src/' + name + '.jsx')).default
}

test('pairing guidance only prompts for the active radios and supported modes', async t => {
  const PairingGuide = await load(t, 'PairingGuide')
  const guide = (input, ble, protocol = 2) => renderToStaticMarkup(createElement(PairingGuide,
    { info: { input, ble, protocol }, seconds: 32 }))
  const xbox = guide(0, false)
  assert.match(xbox, /Xbox controller/)
  assert.match(xbox, /Mixed or BLE only/)
  assert.doesNotMatch(xbox, /SYNC/)
  assert.doesNotMatch(guide(0, false, 1), /BLE only/)
  const mixed = guide(1, true)
  assert.match(mixed, /Xbox controller/)
  assert.match(mixed, /SYNC/)
  const bluetooth = guide(2, true)
  assert.match(bluetooth, /32s/)
  assert.match(bluetooth, /SYNC/)
  assert.doesNotMatch(bluetooth, /Xbox/)
  const failed = guide(2, false)
  assert.match(failed, /unavailable/)
  assert.doesNotMatch(failed, /Xbox|SYNC/)
})

test('mode controls show supported choices in wire order and explain wired Switch output', async t => {
  const ModeControls = await load(t, 'ModeControls')
  const draw = (info, output = 0) => renderToStaticMarkup(createElement(ModeControls,
    { device: { info, input: 1, output } }))
  const names = html => Array.from(html.matchAll(/<input type="radio"[^>]*>([^<]+)<\/label>/g), match => match[1])
  const outputs = ['USB HID', 'XInput', 'Switch 2 Pro']
  const legacy = draw({ protocol: 1, input: 1, outputCount: 3 })
  assert.deepEqual(names(legacy), ['Xbox only', 'Mixed', ...outputs])
  const current = { protocol: 2, input: 1, outputCount: 4 }
  const base = ['Xbox only', 'Mixed', 'BLE only', ...outputs, 'Switch (wired)']
  assert.deepEqual(names(draw(current)), base)
  for (const info of [null, { ...current, outputCount: 5 }]) {
    const html = draw(info)
    assert.deepEqual(names(html), [...base, 'Switch Dual'])
    assert.match(html, /Apply input mode/)
    const dual = draw(info, 4)
    assert.match(dual, /Experimental USB output for two wired gamepads/)
    assert.match(dual, /original Nintendo Switch is unverified/)
    assert.match(dual, /Original Switch controllers cannot pair wirelessly/)
    assert.match(dual, /Apply modes/)
  }
  const wired = draw(current, 3)
  assert.match(wired, /Experimental USB output for one player on the original Nintendo Switch/)
  assert.match(wired, /Original Switch controllers cannot pair wirelessly/)
  assert.match(wired, /map by position.*digital buttons.*Motion and rumble are unavailable/)
  assert.match(wired, /Apply modes/)
})
