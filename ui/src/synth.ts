// The synth maker's own window: one track's synth with big dials, the shape of its volume envelope,
// a line showing what it plays, and a few keys to hear it. It only draws, the engine keeps the sound.
import { listen, preview, send } from './bridge';
import { button, drag, el } from './dom';
import { NAMES, noteName } from './theory';
import type { SynthState } from './types';

const root = document.getElementById('synth')!;
let state: SynthState | undefined;      // the last thing the engine said, nothing is drawn before it

// what each knob is called and does, and how its number reads
const INFO: Record<string, [label: string, tip: string]> = {
  mix2: ['Osc 2', 'How much of the second oscillator you hear. All the way left turns it off'],
  detune: ['Detune', 'How far the second oscillator is tuned up, a little makes it fat'],
  sub: ['Sub', 'A soft sine an octave down for weight'],
  attack: ['Attack', 'How slowly each note fades in'],
  decay: ['Decay', 'How long it takes to settle down to the sustain level'],
  sustain: ['Sustain', 'How loud it stays while you hold the note'],
  release: ['Release', 'How slowly the sound fades out after the note ends'],
  brightness: ['Brightness', 'All the way right is open, left is duller'],
  resonance: ['Resonance', 'Makes the sound ring around the brightness setting'],
  filterEnv: ['Sweep', 'How far each note opens the filter before it closes again'],
  filterDecay: ['Sweep time', 'How long the filter takes to close again'],
  lfoRate: ['Speed', 'How fast it wobbles'],
  lfoDepth: ['Wobble', 'How much it wobbles. All the way left turns it off'],
};

const SECONDS = ['attack', 'decay', 'release', 'filterDecay'];

function reading(name: string, value: number) {
  if (SECONDS.includes(name)) return `${value.toFixed(2)} s`;
  if (name === 'detune') return `${Math.round(value)} cents`;
  if (name === 'lfoRate') return `${value.toFixed(1)} Hz`;
  return `${Math.round(value * 100)}%`;
}

// ---- changing the sound ----

// one change goes to the engine, which says back what the knobs are now. A chord plays so you hear it.
function commit(name: string, value: number) {
  send('setSound', { track: state!.track, [name]: value });
  preview(state!.track, [60, 64, 67]);
}

// ---- the dials ----

const START = -135, SWEEP = 270;        // a dial runs from 7:30 round to 4:30, in degrees from straight up
const point = (r: number, deg: number) => [28 + r * Math.sin(deg * Math.PI / 180), 28 - r * Math.cos(deg * Math.PI / 180)];
const arc = (from: number, to: number) => {
  const [x1, y1] = point(22, from), [x2, y2] = point(22, to);
  return `M${x1} ${y1} A22 22 0 ${to - from > 180 ? 1 : 0} 1 ${x2} ${y2}`;
};

const redraws: ((s: SynthState) => void)[] = [];     // each thing on screen, told when the engine says new knobs

// drag up and down to turn it, double-click to put it back to where it starts
function dial(name: string) {
  const { min, max, start } = state!.ranges[name];
  const [label, tip] = INFO[name];
  const face = el('div', {});
  face.innerHTML = '<svg viewBox="0 0 56 56"><path class="back"/><path class="fill"/><circle class="hub" cx="28" cy="28" r="14"/><line class="needle"/></svg>';
  const fill = face.querySelector('.fill')!, needle = face.querySelector('.needle')!;
  (face.querySelector('.back') as Element).setAttribute('d', arc(START, START + SWEEP));
  const out = el('small', {});
  const node = el('div', { className: 'dial', title: tip }, face, el('b', { textContent: label }), out);

  let value = start, turning = false;
  const show = (v: number) => {
    const turn = START + SWEEP * (v - min) / (max - min);
    const [x1, y1] = point(4, turn), [x2, y2] = point(12, turn);
    fill.setAttribute('d', v > min ? arc(START, turn) : '');
    needle.setAttribute('x1', String(x1)); needle.setAttribute('y1', String(y1));
    needle.setAttribute('x2', String(x2)); needle.setAttribute('y2', String(y2));
    out.textContent = reading(name, v);
    value = v;
  };

  node.onpointerdown = e => {
    const from = value;
    let turned = from;
    turning = true;
    drag(e, (_, dy) => { turned = Math.max(min, Math.min(max, from - dy * (max - min) / 150)); show(turned); },
      (_, dy) => { turning = false; if (dy) commit(name, turned); });
  };
  node.ondblclick = () => commit(name, start);

  redraws.push(s => { if (!turning) show(s.knobs[name]); });
  show(state!.knobs[name]);
  return node;
}

// ---- pick one of a few ----

// a tiny drawing of each wave, in a 30 x 18 box
const WAVES = [
  'M1 9 C6 -4 10 -4 15 9 S24 22 29 9',
  'M1 15 L15 3 V15 L29 3',
  'M2 15 V3 H15 V15 H28 V3',
  'M1 9 L8 2 L22 16 L29 9',
];

function pick(name: string, options: Node[], titles: string[]) {
  const buttons = options.map((option, i) =>
    el('button', { title: titles[i], onclick: () => commit(name, i) }, option));
  redraws.push(s => buttons.forEach((b, i) => b.classList.toggle('on', s.knobs[name] === i)));
  return el('div', { className: 'shapes' }, ...buttons);
}

function waves(name: string) {
  const drawings = WAVES.map(path => {
    const holder = el('span', {});
    holder.innerHTML = `<svg viewBox="0 0 30 18"><path d="${path}"/></svg>`;
    return holder;
  });
  return pick(name, drawings, ['Sine', 'Saw', 'Square', 'Triangle']);
}

// ---- the volume envelope, drawn from its four dials ----

function envelope() {
  const svg = el('div', { className: 'synth-envelope' });
  svg.innerHTML = '<svg viewBox="0 0 240 76" width="100%" height="100%" preserveAspectRatio="none"><path class="area"/><path class="line"/></svg>';
  const area = svg.querySelector('.area')!, line = svg.querySelector('.line')!;

  redraws.push(s => {
    // a long time gets less room than it deserves, so a short one can still be seen
    const room = (name: string) => 10 + 50 * Math.sqrt(s.knobs[name] / s.ranges[name].max);
    const a = room('attack'), d = a + room('decay'), hold = d + 50, end = hold + room('release');
    const top = 6, bottom = 70, level = bottom - s.knobs.sustain * (bottom - top);
    const shape = `M0 ${bottom} L${a} ${top} L${d} ${level} L${hold} ${level} L${end} ${bottom}`;
    line.setAttribute('d', shape);
    area.setAttribute('d', `${shape} Z`);
  });
  return svg;
}

// ---- the line: what the synth just played ----

const scope = el('canvas', { id: 'scope', width: 1020, height: 340, title: 'What the synth is playing' });

function drawScope(samples: number[]) {
  const pen = scope.getContext('2d')!;
  const { width, height } = scope;
  pen.fillStyle = 'rgba(17, 17, 19, 0.45)';       // the old line fades instead of vanishing
  pen.fillRect(0, 0, width, height);
  pen.strokeStyle = '#2a2a2e';
  pen.lineWidth = 1;
  pen.beginPath();
  for (const y of [0.25, 0.5, 0.75]) { pen.moveTo(0, height * y); pen.lineTo(width, height * y); }
  pen.stroke();

  // start on a rising crossing so the wave holds still
  const half = samples.length / 2;
  let from = 0;
  for (let i = 1; i < half; i++) if (samples[i - 1] < 0 && samples[i] >= 0) { from = i; break; }
  const shown = samples.slice(from, from + half);
  const loudest = Math.max(0.05, ...shown.map(Math.abs));     // so a quiet note still fills the screen

  pen.strokeStyle = '#ff8a1f';
  pen.lineWidth = 3;
  pen.shadowColor = '#ff8a1f';
  pen.shadowBlur = 10;
  pen.beginPath();
  shown.forEach((s, i) => {
    const x = i / (shown.length - 1) * width, y = height / 2 - s / loudest * height * 0.42;
    if (i === 0) pen.moveTo(x, y); else pen.lineTo(x, y);
  });
  pen.stroke();
  pen.shadowBlur = 0;
}

// ---- keys to hear it with, the same ones as the instrument tab ----

const KEYS = 'awsedftgyhujkolp;';
let octave = 4;
const lowest = () => 12 * (octave + 1);
const keys = el('div', { className: 'synth-keys' });

function drawKeys() {
  keys.replaceChildren(
    el('div', { className: 'screen-piano' },
      button('◀', () => { octave = Math.max(0, octave - 1); drawKeys(); }, { title: 'Octave down (Z)' }),
      ...[...KEYS].map((letter, semitone) => {
        const pitch = lowest() + semitone;
        return el('div', {
          className: NAMES[pitch % 12].includes('#') ? 'black' : '',
          title: noteName(pitch), textContent: letter.toUpperCase(),
          onpointerdown: () => preview(state!.track, [pitch]),
        });
      }),
      button('▶', () => { octave = Math.min(8, octave + 1); drawKeys(); }, { title: 'Octave up (X)' })));
}

window.addEventListener('keydown', e => {
  if (!state || e.repeat || e.ctrlKey || e.metaKey || e.altKey || (e.target as HTMLElement).tagName === 'INPUT') return;
  const key = e.key.toLowerCase();
  if (key === 'z' || key === 'x') { octave = Math.max(0, Math.min(8, octave + (key === 'x' ? 1 : -1))); drawKeys(); return; }
  const semitone = KEYS.indexOf(key);
  if (semitone >= 0) preview(state.track, [lowest() + semitone]);
});

// ---- the whole window, built once the engine has said what the knobs are ----

function build(s: SynthState) {
  const name = el('input', { type: 'text', placeholder: 'Name this synth to save it' });
  const save = () => {
    const title = name.value.trim();
    if (title !== '') send('saveSynth', { track: s.track, name: title });
  };
  name.onkeydown = e => { if (e.key === 'Enter') save(); };

  const heading = el('span', {}), saved = el('span', {});
  redraws.push(now => {
    heading.textContent = now.name;
    saved.textContent = now.instrument === 'synth:basic' ? 'Basic synth' : now.instrument.slice('synth:'.length);
  });

  const box = (title: string, ...rows: Node[]) => el('section', { className: 'synth-box' }, el('h3', { textContent: title }), ...rows);
  const row = (...parts: Node[]) => el('div', { className: 'synth-row' }, ...parts);
  const tag = (text: string) => el('label', { textContent: text });

  root.replaceChildren(
    el('div', { className: 'synth-head' }, el('h1', { textContent: 'Synth maker' }), heading, saved),
    el('div', { className: 'synth-grid' },
      box('Oscillators',
        row(row(tag('Osc 1'), waves('wave')), row(tag('Osc 2'), waves('wave2'))),
        row(dial('mix2'), dial('detune'), dial('sub'))),
      box('Volume', envelope(), row(dial('attack'), dial('decay'), dial('sustain'), dial('release'))),
      box('Filter', row(dial('brightness'), dial('resonance'), dial('filterEnv'), dial('filterDecay'))),
      box('Wobble',
        row(tag('Moves'), pick('lfoTarget', [el('span', { textContent: 'Pitch' }), el('span', { textContent: 'Filter' })],
                               ['The wobble bends the pitch', 'The wobble opens and closes the filter'])),
        row(dial('lfoRate'), dial('lfoDepth')))),
    box('Synth line', scope),
    keys,
    el('div', { className: 'synth-save' }, name, button('Save synth as…', save, { title: 'Keep this synth under My synths' })));
  drawKeys();
}

listen('synth', s => {
  if (!state) { state = s; build(s); } else state = s;
  redraws.forEach(redraw => redraw(s));
});

listen('scope', samples => drawScope(samples));

// errors go away by themselves after a while, or right away when clicked
const banner = el('div', { id: 'error', hidden: true, onclick: () => { banner.hidden = true; } });
document.body.append(banner);
let bannerTimer = 0;
listen('error', message => {
  banner.textContent = `${message}  (click to close)`;
  banner.hidden = false;
  clearTimeout(bannerTimer);
  bannerTimer = window.setTimeout(() => { banner.hidden = true; }, 8000);
});

send('ready');
