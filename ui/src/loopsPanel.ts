// The loops from the loops folder: pick a folder on the left, play one to hear it, Add puts it on the
// selected audio track at the play line (or on a new audio track).
import { send } from './bridge';
import { button, el, iconButton } from './dom';
import { icon } from './icons';
import type { Loop } from './types';
import { redraw, view } from './view';

function loopRow(loop: Loop) {
  return el('div', { className: 'loop' },
    iconButton(icon('play'), 'Play it', () => send('previewLoop', { loop: loop.id })),
    el('span', { className: 'name', textContent: loop.name, title: loop.id }),
    el('small', { textContent: loop.bpm > 0 ? `${loop.bpm} BPM` : '' }),
    button('Add', () => send('addLoop', { track: view.trackId, loop: loop.id, start: view.beat }),
      { title: loop.bpm > 0 ? 'Put it on the track, stretched to the song tempo' : 'Put it on the track' }));
}

export function loopsPanel() {
  const header = el('div', { className: 'row' },
    button('Stop', () => send('stopLoopPreview', {}), { className: 'quiet' }),
    button('Open loops folder', () => send('openLoops'),
      { className: 'quiet', title: 'Drop loops in there (.wav, .mp3...), then restart HForge' }));

  if (view.song.loops.length === 0)
    return el('div', { className: 'picker' }, header,
      el('p', { textContent: 'No loops yet. Open the loops folder and put some in, then restart HForge.' }));

  const groups = new Map<string, Loop[]>();
  for (const loop of view.song.loops) groups.set(loop.group, [...(groups.get(loop.group) ?? []), loop]);
  const open = groups.has(view.loopGroup) ? view.loopGroup : [...groups.keys()][0];

  const categories = el('div', { className: 'categories' }, ...[...groups.keys()].map(name =>
    button(name, () => { view.loopGroup = name; redraw(); }, { className: name === open ? 'on' : '' })));

  return el('div', { className: 'picker' }, header,
    el('div', { className: 'picker-body' }, categories,
      el('div', { id: 'loop-list' }, ...groups.get(open)!.map(loopRow))));
}
