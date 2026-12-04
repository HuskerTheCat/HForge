// The column of note tools beside the piano roll.
import { button, el, slider } from './dom';
import { keyPicker } from './keys';
import { layerList } from './layers';
import { changePicked, deletePicked, duplicatePicked, minLength, pickedNotes, swingControl, tool } from './notes';
import type { Clip } from './types';
import { redraw, view } from './view';

const SIZES: [string, number][] = [['1/4', 1], ['1/8', 0.5], ['1/16', 0.25], ['1/32', 0.125], ['1/8 triplet', 1 / 3]];

function choose(options: [string, string][], value: string, title: string, change: (v: string) => void) {
  const node = el('select', { title }, ...options.map(([label, v]) => el('option', { textContent: label, value: v })));
  node.value = value;
  node.onchange = () => change(node.value);
  return node;
}

let arpRate = 0.5;
let arpPattern = 'up';

export function rollTools(clip: Clip) {
  const picked = pickedNotes(clip);
  const none = picked.length === 0;
  const row = (...children: (Node | string)[]) => el('div', { className: 'row' }, ...children);
  const title = (text: string) => el('h4', { textContent: text });
  const sizes = SIZES.map(([label, v]): [string, string] => [label, String(v)]);

  const velocity = slider(1, 127, 1, picked[0]?.velocity ?? 100, 'Velocity (how hard the note is hit)',
    v => changePicked(() => ({ velocity: v })));
  velocity.disabled = none;
  const chance = choose([100, 75, 50, 25].map((p): [string, string] => [p === 100 ? 'always' : `${p}% of the time`, String(p)]),
    String(picked[0]?.chance ?? 100), 'How often the picked notes play', v => changePicked(() => ({ chance: Number(v) })));
  chance.disabled = none;

  const section = (name: string, ...rows: HTMLElement[]) => el('section', { className: 'group' }, title(name), ...rows);
  const tools: [typeof view.rollTool, string, string][] = [
    ['select', '⬚ Select', 'Drag a box to pick notes, then drag them together'],
    ['draw', '✎ Draw', 'Click or drag empty space to make a note'],
    ['velocity', '◢ Velocity', 'Drag a note up or down to set how hard it is hit'],
    ['erase', '⌫ Erase', 'Click or drag across notes to delete them'],
  ];
  const hints = {
    select: 'Drag a box to pick notes. Drag a picked note to move them all, Ctrl+drag to copy.',
    draw: 'Click or drag empty space to draw. Drag a note to move it, drag either end to resize. Shift+drag boxes notes.',
    velocity: 'Drag a note up to hit harder, down for softer. Picked notes change together.',
    erase: 'Click or drag across notes to delete them. Right-click deletes in any tool.',
  };

  return el('aside', { className: 'roll-tools' },
    el('div', { className: 'tool-switch' }, ...tools.map(([id, label, hint]) =>
      button(label, () => { view.rollTool = id; redraw(); }, { className: view.rollTool === id ? 'on' : '', title: hint }))),
    el('p', { className: 'hint', textContent: hints[view.rollTool] }),
    ...(view.clipIds.size > 1 ? [el('p', { className: 'hint', textContent:
      `${view.clipIds.size} clips selected: Quantize, Glue, Snap to key, Arpeggiate, Strum and Humanize run on all of them.` })] : []),

    layerList(clip),

    section(none ? 'All notes' : `${picked.length} selected`,
      row('Velocity', velocity),
      row('Plays', chance),
      row('Pitch',
        button('▲', () => changePicked(n => ({ pitch: n.pitch + 1 })), { disabled: none, title: 'Up (↑)' }),
        button('▼', () => changePicked(n => ({ pitch: n.pitch - 1 })), { disabled: none, title: 'Down (↓)' }),
        button('+8ve', () => changePicked(n => ({ pitch: n.pitch + 12 })), { disabled: none, title: 'Shift+↑' }),
        button('−8ve', () => changePicked(n => ({ pitch: n.pitch - 12 })), { disabled: none, title: 'Shift+↓' })),
      row(button('Duplicate', duplicatePicked, { disabled: none, title: 'Ctrl+D' }),
        button('Delete', deletePicked, { disabled: none, title: 'Del' }))),

    section('Timing',
      row('Grid', choose(sizes, String(view.snapSize), 'Grid', v => { view.snapSize = Number(v); redraw(); }),
        button('Snap', () => { view.snap = !view.snap; redraw(); }, { className: view.snap ? 'on' : '' })),
      row(button('Quantize', () => tool('quantize', { grid: view.snapSize }), { title: 'Pull note starts onto the grid' }),
        button('Set length', () => changePicked(() => ({ length: minLength() })),
          { disabled: none, title: 'Make picked notes one grid step long' }),
        button('Glue', () => tool('glue'), { title: 'Join notes of the same pitch' })),
      row(swingControl(view.snapSize, none ? clip.notes : picked))),

    section('Key',
      row(keyPicker(), button('Snap to key', () => tool('snapToKey', { root: view.keyRoot, minor: view.minor })))),

    section('MIDI tools',
      row('Arpeggio', choose(sizes, String(arpRate), 'Arpeggio speed', v => { arpRate = Number(v); }),
        choose([['up', 'up'], ['down', 'down'], ['up and down', 'updown']], arpPattern, 'Arpeggio pattern',
          v => { arpPattern = v; })),
      row(button('Arpeggiate', () => tool('arpeggiate', { rate: arpRate, pattern: arpPattern }))),
      row(button('Strum ↑', () => tool('strum', { down: false })), button('Strum ↓', () => tool('strum', { down: true })),
        button('Humanize', () => tool('humanize'), { title: 'Nudge timing and velocity a little' }))),
  );
}