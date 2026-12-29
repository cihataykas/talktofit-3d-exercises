import { ExercisePlayer, type Mistake, type Sex } from './player'
import { picker } from './picker'
import { canDo, gearPicker, type Gear } from './gear'

interface Exercise {
  id: string
  name: string
  fps: number
  frames: number
  /** In the order of the clip. The hardest working muscle has a share of 1. */
  muscles: { name: string; share: number }[]
  mistakes: (Mistake & { label: string })[]
}

const $ = <T extends HTMLElement>(id: string) => document.getElementById(id) as T
const time = $<HTMLInputElement>('time')
const search = $<HTMLInputElement>('search')
const message = $('message')

let exercises: Exercise[] = []
let shown: Exercise[] = []
let current: Exercise | undefined
let sex: Sex = 'male'
let muscle = 0
/** The muscles chosen in the picker. None means all. */
let wanted = new Set<string>()
let mistake: Mistake | null = null
let wrong = false
let gear: Gear = { on: false, have: [] }

const player = new ExercisePlayer($<HTMLCanvasElement>('stage'), {
  data: import.meta.env.BASE_URL,
  onFrame(frame) {
    time.value = String(frame)
    time.style.setProperty('--at', `${(100 * frame) / Math.max(1, player.frames - 1)}%`)
    $('frame').textContent = `${frame + 1} / ${player.frames}`
  },
  onMuscle: (hit) => pickMuscle(hit === muscle ? 0 : hit),
})

function say(text: string) {
  message.textContent = text
  message.hidden = !text
}

function chip(text: string, onclick: () => void) {
  const button = document.createElement('button')
  button.textContent = text
  button.onclick = onclick
  return button
}

function pickMuscle(index: number) {
  muscle = index
  player.select(index)
  press()
}

/** Shows a mistake, or the good form at the same place. Without a mistake the whole body is shown. */
function show(next: Mistake | null, bad: boolean) {
  mistake = next
  wrong = Boolean(next) && bad
  player.compare(mistake, wrong)
  press()
}

function press() {
  ;[...$('muscles').children].forEach((b, i) => b.setAttribute('aria-pressed', String(muscle === i + 1)))
  ;[...$('mistakes').children].forEach((b, i) => {
    b.setAttribute('aria-pressed', String(mistake?.id === current!.mistakes[i].id))
    b.classList.toggle('good', !wrong)
  })
  for (const b of document.querySelectorAll<HTMLElement>('[data-form]')) {
    b.setAttribute('aria-pressed', String((b.dataset.form === 'wrong') === wrong))
  }
  for (const b of document.querySelectorAll<HTMLElement>('[data-sex]')) {
    b.setAttribute('aria-pressed', String(b.dataset.sex === sex))
  }
  $('play').textContent = player.playing ? 'Pause' : 'Play'
}

async function open() {
  const [id, body] = location.hash.slice(1).split('/')
  const next = exercises.find((e) => e.id === id) ?? exercises[0]
  sex = body === 'female' ? 'female' : 'male'
  current = next
  muscle = 0
  mistake = null
  wrong = false
  $('forms').hidden = !next.mistakes.length
  document.title = `${next.name} · TalktoFit 3D Exercises`
  $('name').textContent = next.name
  $('muscles').replaceChildren(...next.muscles.map((m, i) => chip(m.name, () => pickMuscle(muscle === i + 1 ? 0 : i + 1))))
  $('mistakes').replaceChildren(...next.mistakes.map((m) => chip(m.label, () => (mistake?.id === m.id && wrong ? show(null, false) : show(m, true)))))
  time.max = String(next.frames - 1)
  mark()
  press()
  say('')
  try {
    await player.load(next.id, sex, next.muscles.map((m) => m.share))
  } catch (error) {
    if (current !== next || (error instanceof DOMException && error.name === 'AbortError')) return
    console.error(error)
    say('This exercise could not be loaded. Check your connection and try again.')
  }
}

function go(id: string) {
  location.hash = `${id}/${sex}`
}

function mark() {
  $('list').querySelector('[aria-current]')?.removeAttribute('aria-current')
  const link = $('list').querySelector(`[data-id="${current?.id}"]`)
  link?.setAttribute('aria-current', 'true')
  link?.scrollIntoView({ block: 'nearest' })
}

function list() {
  const words = search.value.toLowerCase().split(/\s+/)
  shown = exercises.filter(
    (e) => canDo(e.id, gear) && words.every((w) => e.name.toLowerCase().includes(w)) && [...wanted].every((name) => e.muscles.some((m) => m.name === name)),
  )
  // With muscles chosen, the exercises that work them hardest come first. Equal ones keep their order.
  if (wanted.size) {
    // A few exercises name a muscle twice: the higher share counts.
    const score = (e: Exercise) => [...wanted].reduce((sum, name) => sum + Math.max(0, ...e.muscles.filter((m) => m.name === name).map((m) => m.share)), 0)
    shown.sort((a, b) => score(b) - score(a))
  }
  // Say when the gear filter hides exercises, so that a low number is no surprise.
  const of = gear.on ? ` of ${exercises.length}` : ''
  $('count').textContent = `${shown.length}${of} ${shown.length === 1 && !of ? 'exercise' : 'exercises'}${gear.on ? ' · My gear is on' : ''}`
  if (!shown.length && wanted.size > 1) $('count').textContent += '. No exercise works all of these, so remove a muscle.'
  $('list').replaceChildren(
    ...shown.map((e) => {
      const item = document.createElement('li')
      const link = document.createElement('a')
      link.href = `#${e.id}/${sex}`
      link.dataset.id = e.id
      link.textContent = e.name
      link.onclick = (event) => {
        if (event.metaKey || event.ctrlKey) return
        event.preventDefault()
        go(e.id)
      }
      item.append(link)
      return item
    }),
  )
  // The picker says how many are left, as every further muscle takes some away.
  const done = $('body').querySelector('[data-close]')
  if (done) done.textContent = `Show ${shown.length} ${shown.length === 1 ? 'exercise' : 'exercises'}`
  mark()
}

function step(by: number) {
  if (!shown.length) return
  const at = shown.findIndex((e) => e.id === current?.id)
  go(shown[at < 0 ? 0 : (at + by + shown.length) % shown.length].id)
}

function toggle() {
  if (player.playing) player.pause()
  else player.play()
  press()
}

$('previous').onclick = () => step(-1)
$('next').onclick = () => step(1)
$('play').onclick = toggle
time.oninput = () => {
  player.pause()
  player.seek(Number(time.value))
  press()
}
$<HTMLSelectElement>('speed').onchange = (e) => (player.speed = Number((e.target as HTMLSelectElement).value))
search.oninput = list
for (const b of document.querySelectorAll<HTMLElement>('[data-sex]')) {
  b.onclick = () => (location.hash = `${current?.id}/${b.dataset.sex}`)
}
for (const b of document.querySelectorAll<HTMLElement>('[data-form]')) {
  // A second click on the good form goes back to the whole body.
  b.onclick = () => (b.dataset.form === 'wrong' ? show(mistake ?? current!.mistakes[0], true) : show(wrong ? mistake : null, false))
}
addEventListener('hashchange', open)
addEventListener('keydown', (e) => {
  if (e.target !== document.body) return
  if (e.key === ' ') {
    e.preventDefault()
    toggle()
  } else if (e.key === 'ArrowLeft' || e.key === 'ArrowRight') {
    player.pause()
    player.seek(player.frame + (e.key === 'ArrowLeft' ? -1 : 1))
    press()
  }
})

fetch(`${import.meta.env.BASE_URL}catalog.json`)
  .then((r) => (r.ok ? r.json() : Promise.reject(new Error(String(r.status)))))
  .then((all: Exercise[]) => {
    exercises = all
    const works = (name: string) => all.filter((e) => canDo(e.id, gear) && e.muscles.some((m) => m.name === name)).length
    gearPicker($<HTMLDialogElement>('owned'), (next) => {
      gear = next
      $('gear').textContent = gear.on ? `My gear (${gear.have.length})` : 'My gear'
      list()
      // The numbers in the muscle picker follow the gear.
      for (const b of $('body').querySelectorAll<HTMLElement>('.groups button')) b.querySelector('small')!.textContent = String(works(b.dataset.muscle!))
    })
    $('gear').onclick = () => $<HTMLDialogElement>('owned').showModal()
    let changed = false
    picker(
      $<HTMLDialogElement>('body'),
      works,
      (chosen) => {
        wanted = chosen
        changed = true
        search.value = ''
        $('pick').textContent = !chosen.size ? 'Pick muscles on the body' : chosen.size > 2 ? `${chosen.size} muscles chosen` : [...chosen].join(', ')
        list()
        $('list').scrollTop = 0
      },
      () => {
        // With the gear filter on, the chosen muscles may have no exercise left.
        if (changed && shown.length) go(shown[0].id)
        changed = false
      },
    )
    $('pick').onclick = () => $<HTMLDialogElement>('body').showModal()
    return open()
  })
  .catch((error) => {
    console.error(error)
    say('The exercise list could not be loaded.')
  })
