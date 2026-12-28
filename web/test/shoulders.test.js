import test from 'node:test'
import assert from 'node:assert/strict'
import { createElement } from 'react'
import { renderToStaticMarkup } from 'react-dom/server'
import { createServer } from 'vite'

function checkXboxFills(markup, mask) {
  const paths = markup.match(/<path\b[^>]*>/g) ?? []
  for (const [control, bit] of Object.entries({ LB: 1, RB: 2, LT: 4, RT: 8 })) {
    const message = `${control} with shoulder mask ${mask.toString(2).padStart(4, '0')}`
    const matches = paths.filter(path => path.includes(` data-control="${control}"`))
    assert.equal(matches.length, 1, message)
    const gradient = matches[0].match(/\sfill="url\(#([^"()]+)\)"/)?.[1]
    assert.ok(gradient && markup.includes(`<linearGradient id="${gradient}"`), message)
    assert.match(gradient, mask & bit ? /shoulderPress$/ : /shoulder$/, message)
  }
}

test('bumper and trigger artwork labels and lights each control independently', async t => {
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
      if (component === 'Controller') checkXboxFills(markup, i)
      states.add(markup)
    }
    assert.equal(states.size, 16, component)
    assert.equal(draw(0, 0, 0), draw(0, 0, 0))
    if (component === 'Controller') {
      checkXboxFills(draw(0, 1 / 1023, 0), 4)
      checkXboxFills(draw(0, 0, 1 / 1023), 8)
      assert.notEqual(draw(0, .5, 0), draw(0, 1, 0))
      assert.notEqual(draw(0, 0, .5), draw(0, 0, 1))
    }
  }
})
