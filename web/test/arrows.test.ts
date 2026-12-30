import { readFileSync } from 'node:fs'
import { expect, it } from 'vitest'
import { Asset, readClip, type RigHeader } from '../src/player/asset'
import { measure } from '../src/player/measure'
import { Skin } from '../src/player/skin'

const data = new URL('../../data/', import.meta.url)
const bytes = (path: string) => {
  const file = readFileSync(new URL(path, data))
  return file.buffer.slice(file.byteOffset, file.byteOffset + file.byteLength) as ArrayBuffer
}
const json = (path: string) => JSON.parse(readFileSync(new URL(path, data), 'utf8'))
interface Entry {
  id: string
  mistakes: { id: string; region: string; label: string }[]
}
const catalog: Entry[] = json('catalog.json')
const rigs = new Map<string, Asset<RigHeader>>()
function body(id: string, sex = 'male') {
  const clip = readClip(bytes(`clips/${id}-${sex}.bin`))
  const { rig } = clip.header
  if (!rigs.has(rig)) rigs.set(rig, new Asset(json(`rigs/${rig}.json`) as RigHeader, bytes(`rigs/${rig}.bin`)))
  return new Skin(clip, rigs.get(rig)!)
}
async function arrows(id: string, mistake: string, sex?: string) {
  const found = catalog.find((e) => e.id === id)!.mistakes.find((m) => m.id === mistake)!
  const moves = await measure(body(id, sex), found)
  return moves.map((m) => m.way.reduce((a, b) => (Math.hypot(...b) > Math.hypot(...a) ? b : a)))
}

it.each(['male', 'female'])('points from the wrong place to the right one (%s)', async (sex) => {
  const knees = await arrows('bodyweight-squat', 'knees', sex)
  expect(knees.map(([x]) => Math.sign(x)).sort()).toEqual([-1, 1])
  for (const [, y] of await arrows('push-up', 'sag', sex)) expect(y).toBeGreaterThan(0.03)
  for (const [, y] of await arrows('bodyweight-squat', 'heels', sex)) expect(y).toBeLessThan(-0.03)
  // The back of a bird dog is put right upwards, and that of a bridge downwards.
  for (const [, y] of await arrows('bird-dog', 'arch', sex)) expect(y).toBeGreaterThan(0)
  for (const [, y] of await arrows('glute-bridge', 'arch', sex)) expect(y).toBeLessThan(0)
})

it('turns smoothly and never points against the name of the mistake', { timeout: 120_000 }, async () => {
  const problems: string[] = []
  for (const e of catalog.filter((_, i) => i % 12 === 0)) {
    for (const mistake of e.mistakes.filter((m) => m.id !== 'tempo')) {
      for (const { way, size } of await measure(body(e.id), mistake)) {
        const seen = way.map((v) => Math.hypot(...v) > 0.3 * size)
        way.forEach((a, i) => {
          const j = (i + 1) % way.length
          const b = way[j]
          if (!a.every(Number.isFinite)) problems.push(`${e.id} ${mistake.id}: no number`)
          if (seen[i] && seen[j] && a.reduce((sum, v, c) => sum + v * b[c], 0) < 0.7 * Math.hypot(...a) * Math.hypot(...b)) problems.push(`${e.id} ${mistake.id}: whips round`)
          if (/too shallow|deep enough|too high/i.test(mistake.label) && a[1] > 0) problems.push(`${e.id} ${mistake.id}: points up`)
        })
      }
    }
  }
  expect(problems).toEqual([])
})
