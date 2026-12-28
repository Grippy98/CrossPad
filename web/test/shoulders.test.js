import test from 'node:test'
import assert from 'node:assert/strict'
import { createElement } from 'react'
import { renderToStaticMarkup } from 'react-dom/server'
import { createServer } from 'vite'

test('bumper and trigger artwork has four labels and 16 distinct combinations', async t => {
  const server = await createServer({
    server: { middlewareMode: true, hmr: false, watch: null },
    optimizeDeps: { noDiscovery: true },
  })
  t.after(() => server.close())
  for (const [component, labels] of [
    ['Controller', ['LB', 'LT', 'RB', 'RT']],
    ['Pro', ['L', 'ZL', 'R', 'ZR']],
  ]) {
    const { default: Pad } = await server.ssrLoadModule('/src/' + component + '.jsx')
    const draw = (buttons, left, right) => renderToStaticMarkup(createElement(Pad, {
      buttons, triggers: [left, right],
    }))
    const states = new Set()
    for (let i = 0; i < 16; i++) {
      const markup = draw((i & 3) << 4, (i >> 2) & 1, (i >> 3) & 1)
      for (const label of labels) assert.ok(markup.includes('>' + label + '</text>'), label)
      states.add(markup)
    }
    assert.equal(states.size, 16, component)
    assert.equal(draw(0, 0, 0), draw(0, 0, 0))
    if (component === 'Controller') assert.notEqual(draw(0, .5, 0), draw(0, 1, 0))
  }
})
