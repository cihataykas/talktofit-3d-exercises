import { ExercisePlayer, type Mistake, type Sex } from './player'

type Scope = 'primary' | 'high' | 'all'
type Kind = 'all' | 'compound' | 'isolation'

interface Exercise {
  id: string
  name: string
  fps: number
  frames: number
  set?: string
  /** In the order of the clip. The hardest working muscle has a share of 1. */
  muscles: { name: string; share: number }[]
  mistakes: (Mistake & { label: string })[]
}

const SET_LABELS: Record<string, string> = {
  a_squat: 'Squat',
  b_lunge: 'Lunge',
  c_legs: 'Legs',
  c_pull: 'Pull',
  d_hinge: 'Hinge',
  e_glutes: 'Glutes',
  f_bench: 'Bench',
  g_push: 'Push',
  h_press: 'Press',
  i_raise: 'Raise',
  j_arms: 'Arms',
  k_rows: 'Rows',
  l_pulls: 'Pulls',
  m_core: 'Core',
  n_power: 'Power',
  p_straps: 'Straps',
  q_mobility: 'Mobility',
  r_cardio: 'Cardio',
}

function getEquipment(name: string): string {
  const n = name.toLowerCase()
  if (n.includes('smith machine')) return 'Smith Machine'
  if (n.includes('ez bar') || n.includes('ez-bar')) return 'EZ Bar'
  if (n.includes('trap bar') || n.includes('hex bar')) return 'Trap Bar'
  if (n.includes('kettlebell')) return 'Kettlebell'
  if (n.includes('dumbbell')) return 'Dumbbell'
  if (n.includes('barbell')) return 'Barbell'
  if (n.includes('cable')) return 'Cable'
  if (n.includes('machine') || n.includes('lever ') || n.includes('pec deck') || n.includes('selectorized') || n.includes('pendulum squat')) {
    return 'Machine'
  }
  if (n.includes('band')) return 'Band'
  return 'Bodyweight / Other'
}

function getMovement(exercise: Exercise): string {
  if (!exercise.set) return ''
  return SET_LABELS[exercise.set] ?? exercise.set.replace(/^[a-z]_/, '')
}

function isCompound(exercise: Exercise): boolean {
  return exercise.muscles.filter((m) => m.share >= 0.6).length >= 2
}

const $ = <T extends HTMLElement>(id: string) => document.getElementById(id) as T
const time = $<HTMLInputElement>('time')
const search = $<HTMLInputElement>('search')
const filter = $<HTMLSelectElement>('muscle')
const equipmentFilter = $<HTMLSelectElement>('equipment')
const movementFilter = $<HTMLSelectElement>('movement')
const message = $('message')

let exercises: Exercise[] = []
let shown: Exercise[] = []
let current: Exercise | undefined
let sex: Sex = 'male'
let scope: Scope = 'primary'
let kind: Kind = 'all'
let muscle = 0
let mistake: Mistake | null = null
let wrong = false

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

function matchesScope(exercise: Exercise, muscleName: string, mode: Scope) {
  const entry = exercise.muscles.find((m) => m.name === muscleName)
  if (!entry) return false
  if (mode === 'all') return true
  if (mode === 'high') return entry.share >= 0.8
  const maxShare = Math.max(...exercise.muscles.map((m) => m.share))
  return entry.share === maxShare
}

/** Shows a mistake, or returns to the full good form when cleared. */
function show(next: Mistake | null, bad: boolean) {
  mistake = next
  wrong = Boolean(next) && bad
  player.compare(mistake, wrong)
  press()
}

function press() {
  ;[...$('muscles').children].forEach((b, i) => b.setAttribute('aria-pressed', String(muscle === i + 1)))
  $('mistakes').hidden = !wrong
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
  for (const b of document.querySelectorAll<HTMLElement>('[data-scope]')) {
    b.setAttribute('aria-pressed', String(b.dataset.scope === scope))
  }
  for (const b of document.querySelectorAll<HTMLElement>('[data-kind]')) {
    b.setAttribute('aria-pressed', String(b.dataset.kind === kind))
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
  $('muscles').replaceChildren(
    ...next.muscles.map((m, i) => chip(`${m.name} ${Math.round(m.share * 100)}%`, () => pickMuscle(muscle === i + 1 ? 0 : i + 1))),
  )
  $('kind-badge').textContent = isCompound(next) ? 'Compound' : 'Isolation'
  $('kind-badge').hidden = false
  $('mistakes').replaceChildren(...next.mistakes.map((m) => chip(m.label, () => show(m, true))))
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
  const selectedMuscle = filter.value
  const selectedEquipment = equipmentFilter.value
  const selectedMovement = movementFilter.value
  $('scope').hidden = !selectedMuscle
  shown = exercises.filter((e) => {
    if (!words.every((w) => e.name.toLowerCase().includes(w))) return false
    if (selectedMuscle && !matchesScope(e, selectedMuscle, scope)) return false
    if (selectedEquipment && getEquipment(e.name) !== selectedEquipment) return false
    if (selectedMovement && getMovement(e) !== selectedMovement) return false
    if (kind === 'compound' && !isCompound(e)) return false
    if (kind === 'isolation' && isCompound(e)) return false
    return true
  })
  if (selectedMuscle) {
    shown.sort((a, b) => {
      const shareA = a.muscles.find((m) => m.name === selectedMuscle)?.share ?? 0
      const shareB = b.muscles.find((m) => m.name === selectedMuscle)?.share ?? 0
      return shareB - shareA
    })
  }
  $('count').textContent = shown.length === 1 ? '1 exercise' : `${shown.length} exercises`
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
search.oninput = filter.onchange = equipmentFilter.onchange = movementFilter.onchange = list
for (const b of document.querySelectorAll<HTMLElement>('[data-sex]')) {
  b.onclick = () => (location.hash = `${current?.id}/${b.dataset.sex}`)
}
for (const b of document.querySelectorAll<HTMLElement>('[data-scope]')) {
  b.onclick = () => {
    scope = b.dataset.scope as Scope
    press()
    list()
  }
}
for (const b of document.querySelectorAll<HTMLElement>('[data-kind]')) {
  b.onclick = () => {
    kind = b.dataset.kind as Kind
    press()
    list()
  }
}
for (const b of document.querySelectorAll<HTMLElement>('[data-form]')) {
  b.onclick = () => (b.dataset.form === 'wrong' ? show(mistake ?? current!.mistakes[0], true) : show(null, false))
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
    for (const name of [...new Set(all.flatMap((e) => e.muscles.map((m) => m.name)))].sort()) filter.add(new Option(name))
    for (const eq of [...new Set(all.map((e) => getEquipment(e.name)))].sort()) equipmentFilter.add(new Option(eq))
    for (const mv of [...new Set(all.map(getMovement).filter(Boolean))].sort()) movementFilter.add(new Option(mv))
    list()
    return open()
  })
  .catch((error) => {
    console.error(error)
    say('The exercise list could not be loaded.')
  })
