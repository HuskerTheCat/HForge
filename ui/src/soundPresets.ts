// Saved sounds: an instrument and where its knobs sit, under a name of your own. Kept in the web view's own storage.
import { preview, send } from './bridge';
import { button, el } from './dom';
import type { Track } from './types';
import { redraw } from './view';

interface Sound { name: string; instrument: string; knobs: Record<string, number> }

const KEY = 'hforge.sounds';

function load(): Sound[] {
  const saved = localStorage.getItem(KEY);
  return saved ? JSON.parse(saved) : [];
}

function store(sounds: Sound[]) {
  localStorage.setItem(KEY, JSON.stringify(sounds));
  redraw();
}

function apply(track: Track, s: Sound) {
  send('batch', { commands: [
    { command: 'setTrack', args: { track: track.id, instrument: s.instrument } },
    ...(Object.keys(s.knobs).length ? [{ command: 'setSound', args: { track: track.id, ...s.knobs } }] : []),
  ] });
  preview(track.id, [60, 64, 67]);
}

export function soundBar(track: Track) {
  const name = el('input', { type: 'text', placeholder: 'Name this sound to save it' });
  const save = () => {
    const title = name.value.trim();
    if (title === '') return;
    store([...load().filter(s => s.name !== title), { name: title, instrument: track.instrument, knobs: { ...track.sound } }]);
  };
  name.onkeydown = e => { if (e.key === 'Enter') save(); };

  return el('div', { className: 'presets-bar' },
    name,
    button('Save sound', save, { title: 'Save this instrument and its knobs' }),
    ...load().map(s => el('span', { className: 'saved' },
      button(s.name, () => apply(track, s), { title: 'Put this sound on the track' }),
      button('×', () => store(load().filter(x => x.name !== s.name)), { title: 'Delete this saved sound' }))));
}
