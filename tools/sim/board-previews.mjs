// Rebuild the README illustration from the four LCD frames and the original
// product photo. SVG viewports keep the simulator pixels and photo separate.
import { readFile, writeFile } from 'node:fs/promises'
import { createHash } from 'node:crypto'

const dir = new URL('../../docs/tdongle/', import.meta.url)
const url = 'https://lilygo.cc/cdn/shop/files/T-Dongle-LILYGO_2.jpg?v=1706175550'
const source = process.argv[2] ? await readFile(process.argv[2]) :
  Buffer.from(await (await fetch(url)).arrayBuffer())
if (createHash('sha256').update(source).digest('hex') !== '02eebec6f09ffca11c23e9500fca88b4aa63e48af8697f021229d88f7df04842') {
  throw new Error('LILYGO photo changed. Check alignment before regenerating the previews.')
}
const lcd = await readFile(new URL('status.png', dir))
const panels = ['Waiting', 'Pairing', 'Mixed input', 'Switch 2 Pro output'].map((title, i) => {
  const col = i % 2, row = i >> 1
  return `  <g transform="translate(${col * 840} ${row * 288})">
    <title>${title}</title>
    <use xlink:href="#front"/>
    <g transform="translate(118 58) skewY(0.25)">
      <rect width="324" height="141" rx="4" fill="#090d10"/>
      <svg x="6" y="2" width="312" height="137" viewBox="${col * 480} ${row * 270} 480 240" preserveAspectRatio="none" overflow="hidden">
        <use xlink:href="#screens"/>
      </svg>
    </g>
  </g>`
})
const svg = `<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="1656" height="546" viewBox="0 0 1656 546">
  <title>CrossPad LCD previews on the LILYGO T-Dongle-S3</title>
  <desc>Simulated screens for waiting, pairing, mixed XInput, and Switch 2 Pro output. Product photograph by LILYGO, ${url}</desc>
  <defs>
    <clipPath id="front-edge">
      <path d="M203 223 C202 157 254 104 317 103 C384 102 439 151 440 220 L441 353 L438 356 L441 361 L439 775 Q439 803 433 815 C419 865 374 896 318 896 C254 896 206 849 201 793 L202 363 L205 358 L203 353 Z"/>
    </clipPath>
    <g id="front" transform="translate(908 -190) rotate(90)">
      <image clip-path="url(#front-edge)" width="1000" height="1000" xlink:href="data:image/jpeg;base64,${source.toString('base64')}"/>
    </g>
    <image id="screens" width="960" height="510" xlink:href="data:image/png;base64,${lcd.toString('base64')}"/>
  </defs>
${panels.join('\n')}
</svg>
`
await writeFile(new URL('board-previews.svg', dir), svg)
