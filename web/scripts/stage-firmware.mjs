import { createHash } from 'node:crypto'
import { mkdir, readFile, readdir, writeFile } from 'node:fs/promises'
import { release } from '../src/release.js'

const tag = `v${release.version}`
const remote = `https://github.com/Grippy98/CrossPad/releases/download/${tag}/`
const local = new URL('../../dist/tdongle-s3/', import.meta.url)
const output = new URL('../public/firmware/', import.meta.url)

function verify(asset, bytes) {
  if (bytes.length !== asset.size || createHash('sha256').update(bytes).digest('hex') !== asset.sha256) {
    throw new Error(`${asset.name} does not match the pinned CrossPad ${tag} release`)
  }
  return bytes
}

async function download(asset) {
  const response = await fetch(remote + asset.name, { signal: AbortSignal.timeout(60000) })
  if (!response.ok) throw new Error(`Cannot fetch ${tag}/${asset.name} (HTTP ${response.status})`)
  return verify(asset, Buffer.from(await response.arrayBuffer()))
}

// Building a newer development firmware must not silently change what the
// public installer serves. Prefer verified local copies outside of CI.
async function loadRelease() {
  const files = [release.full, release.table]
  if (!process.env.CI) {
    for (const dir of [local, output]) {
      try {
        return await Promise.all(files.map(async file => verify(file, await readFile(new URL(file.name, dir)))))
      } catch (error) {
        if (error.code !== 'ENOENT') console.warn(error.message)
      }
    }
  }
  return Promise.all(files.map(download))
}

const [full, table] = await loadRelease()
if (!table.equals(full.subarray(0x8000, 0x8000 + table.length))) {
  throw new Error('The embedded and standalone partition tables differ')
}
// The update image is exactly the application region. No second large download.
verify(release.apps, full.subarray(0x10000))
for (const [index, mode] of ['HID', 'XINPUT', 'SWITCH2'].entries()) {
  const start = 0x10000 + index * 0x300000
  const slot = full.subarray(start, start + 0x300000)
  const marker = Buffer.from(`TD-S3:XBOX:1:${mode}\0`)
  if (!slot.subarray(0x120, 0x120 + marker.length).equals(marker)) {
    throw new Error(`Invalid ${mode} application tag`)
  }
  // Only the HID app exposes the version in its serial handshake.
  if (mode === 'HID' && !slot.includes(`@H,1,${release.version},`)) {
    throw new Error(`HID firmware does not identify itself as CrossPad ${tag}`)
  }
}

// Vite copies all public files. Reject unexpected entries before staging.
const assets = new Map([[release.full.name, full], [release.table.name, table]])
await mkdir(output, { recursive: true })
for (const entry of await readdir(output, { withFileTypes: true })) {
  if (!entry.isFile() || !assets.has(entry.name)) {
    throw new Error(`Unexpected entry in public/firmware: ${entry.name}`)
  }
}
for (const [name, bytes] of assets) await writeFile(new URL(name, output), bytes)
console.log(`Staged verified CrossPad ${tag}`)
