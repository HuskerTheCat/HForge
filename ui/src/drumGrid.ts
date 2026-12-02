// The click-to-fill grid shown instead of the piano roll on drum tracks.
import { button, drag, el, slider } from './dom';
import { addNotes, changePicked, contentLength, hear, pick, removeNotes, tool } from './notes';
import { rollRuler } from './pianoRoll';
import { drawPlayhead } from './playhead';
import type { Clip, Note } from './types';
import { barStart, redraw, view } from './view';

const CELL = 28;

// General MIDI drum numbers, which every kit follows
const DRUMS: [number, string][] = [[49, 'Crash'], [51, 'Ride'], [46, 'Open hat'], [42, 'Closed hat'],
  [50, 'High tom'], [47, 'Mid tom'], [45, 'Low tom'], [39, 'Clap'], [37, 'Rim'], [38, 'Snare'], [36, 'Kick']];

const STEPS: [string, number][] = [['1/8', 0.5], ['1/16', 0.25], ['1/32', 0.125], ['1/8 triplet', 1 / 3]];

// the usual drums, plus anything else an imported clip happens to use
function rows(clip: Clip): [number, string][] {
  const extra = [...new Set(clip.notes.map(n => n.pitch))].filter(p => !DRUMS.some(d => d[0] === p));
  return [...extra.sort((a, b) => b - a).map((p): [number, string] => [p, `Drum ${p}`]), ...DRUMS];
}

function drumRow(clip: Clip, pitch: number, columns: number) {
  const step = view.drumStep;
  // a note belongs to the nearest step, so humanized hits stay put
  const column = (n: Note) => Math.min(columns - 1, Math.round(n.start / step));
  const hits = Array.from({ length: columns }, (): Note[] => []);
  for (const n of clip.notes)
    if (n.pitch === pitch) hits[column(n)]?.push(n);

  const cells = hits.map((notes, i) => {
    const beat = i * step;
    const onBeat = Math.abs(beat - Math.round(beat)) < 0.001;
    const at = clip.start - clip.offset + beat;     // where this step is in the song, a trimmed clip starts part way in
    const onBar = onBeat && Math.abs(barStart(at) - at) < 0.001;
    const cell = el('div', {
      className: 'cell' + (Math.floor(beat + 0.001) % 2 ? ' shade' : '') + (onBar ? ' bar' : onBeat ? ' beat' : '')
        + (notes.length ? ' hit' : ''),
    });
    if (notes.length) cell.style.setProperty('--strength', String(0.35 + 0.65 * Math.max(...notes.map(n => n.velocity)) / 127));
    return cell;
  });
  const row = el('div', { className: 'drum-row' }, ...cells);

  // press to fill or clear, drag sideways to do a run of them. Right button always clears.
  row.onpointerdown = e => {
    if (e.button !== 0 && e.button !== 2) return;
    const left = row.getBoundingClientRect().left;
    const at = (x: number) => Math.max(0, Math.min(columns - 1, Math.floor((x - left) / CELL)));
    const from = at(e.clientX);

    // shift+drag a hit up or down to change how hard it is
    if (e.shiftKey && e.button === 0 && hits[from].length) {
      const base = Math.max(...hits[from].map(n => n.velocity));
      const next = (dy: number) => Math.max(1, Math.min(127, base + Math.round(-dy * 0.6)));
      drag(e, (_, dy) => cells[from].style.setProperty('--strength', String(0.35 + 0.65 * next(dy) / 127)), (_, dy) => {
        if (next(dy) === base) { redraw(); return; }
        pick(hits[from]);
        changePicked(() => ({ velocity: next(dy) }));
      });
      return;
    }
    const erase = e.button === 2 || hits[from].length > 0;
    const was = cells.map(c => c.classList.contains('hit'));
    let low = from, high = from;

    const show = (dx: number) => {
      [low, high] = [from, at(e.clientX + dx)].sort((a, b) => a - b);
      cells.forEach((c, i) => c.classList.toggle('hit', i >= low && i <= high ? !erase : was[i]));
    };
    show(0);
    if (!erase) hear(pitch);

    drag(e, show, () => {
      if (erase) {
        removeNotes(clip.notes.flatMap((n, i) => n.pitch === pitch && column(n) >= low && column(n) <= high ? [i] : []));
        return;
      }
      const empty = hits.flatMap((notes, i) => i >= low && i <= high && !notes.length ? [i] : []);
      if (empty.length)
        addNotes(empty.map(i => ({ pitch, start: i * step, length: step, velocity: view.drumVelocity })));
    });
  };
  return row;
}

const SWINGS: [string, number][] = [['Light', 0.2], ['Medium', 0.33], ['Hard', 0.4]];   // under half a step, so a late hit stays in its own square
let swingAmount = 0.33;

// Every second step gets pushed late, measured from the step itself so pressing it twice changes nothing more.
function swing(clip: Clip) {
  const step = view.drumStep;
  pick(clip.notes.filter(n => Math.round(n.start / step) % 2 === 1));
  changePicked(n => ({ start: Math.round(n.start / step) * step + swingAmount * step }));
}

function toolbar(clip: Clip) {
  const step = el('select', {}, ...STEPS.map(([label, v]) => el('option', { textContent: label, value: String(v) })));
  step.value = String(view.drumStep);
  step.onchange = () => { view.drumStep = Number(step.value); redraw(); };

  return el('div', { className: 'drum-tools row' },
    'Step', step,
    'Hit strength', slider(1, 127, 1, view.drumVelocity, 'How hard new hits are', v => { view.drumVelocity = v; }),
    button('Humanize', () => tool('humanize'), { title: 'Nudge timing and strength a little' }),
    swingPicker(clip),
    el('span', { className: 'hint', textContent:
      'Click to add or remove a hit, drag along a row to fill it. Shift+drag a hit up or down to change its strength.' }));
}

function swingPicker(clip: Clip) {
  const amount = el('select', { title: 'How late the off-beat hits land' },
    ...SWINGS.map(([label, v]) => el('option', { textContent: label, value: String(v) })));
  amount.value = String(swingAmount);
  amount.onchange = () => { swingAmount = Number(amount.value); };
  return el('span', { className: 'row' }, amount, button('Swing', () => swing(clip), { title: 'Push every second step late' }));
}

export function drumGrid(clip: Clip) {
  const columns = Math.ceil(contentLength(clip) / view.drumStep - 0.001);
  const zoom = CELL / view.drumStep;
  const drums = rows(clip);

  const names = el('div', { className: 'drum-names' }, ...drums.map(([pitch, name]) =>
    el('div', { textContent: name, onpointerdown: () => hear(pitch) })));

  const playhead = el('div', { id: 'roll-playhead' });
  playhead.dataset.px = String(zoom);
  const grid = el('div', { className: 'drum-grid' }, ...drums.map(([pitch]) => drumRow(clip, pitch, columns)), playhead);
  grid.oncontextmenu = e => e.preventDefault();

  queueMicrotask(drawPlayhead);
  return el('div', { className: 'drums' },
    toolbar(clip),
    el('div', { id: 'roll-scroll' },
      el('div', { className: 'roll-top' }, el('div', { className: 'drum-corner' }),
        rollRuler(clip, columns * CELL, zoom)),
      el('div', { className: 'roll-body' }, names, grid)));
}
