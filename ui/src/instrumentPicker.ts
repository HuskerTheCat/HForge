import { preview, send } from './bridge';
import { button, el } from './dom';
import type { Instrument } from './types';
import { selectedTrack, view } from './view';

// the standard order every .sf2 "General MIDI" set follows, 8 sounds each
const FAMILIES = ['Piano', 'Mallets', 'Organ', 'Guitar', 'Bass', 'Strings', 'Ensemble', 'Brass',
  'Reed', 'Pipe', 'Synth lead', 'Synth pad', 'Synth effects', 'World', 'Percussion', 'Sound effects'];

function groupName(i: Instrument) {
  if (i.font === 'VST3') return 'VST3 plugins';
  const group = i.bank === 128 ? 'Drum kits' : i.bank === 0 ? FAMILIES[Math.floor(i.number / 8)] : 'More variations';
  return `${group}  —  ${i.font.replace(/\.sf2$/i, '')}`;
}

export function instrumentPicker() {
  const track = selectedTrack();
  if (!track) return el('p', { textContent: 'Pick a track first.' });

  const groups = new Map<string, Instrument[]>();
  for (const i of view.song.instruments)
    groups.set(groupName(i), [...(groups.get(groupName(i)) ?? []), i]);

  const list = el('div', { id: 'instrument-list' }, ...[...groups].map(([name, items]) =>
    el('div', { className: 'family' }, el('h4', { textContent: name }),
      el('div', { className: 'presets' }, ...items.map(i => button(i.name, () => {
        send('setTrack', { track: track.id, instrument: i.id });
        preview(track.id, i.bank === 128 ? [36, 42] : [60, 64, 67]);
      }, { className: track.instrument === i.id ? 'on' : '' }))))));

  const search = el('input', { type: 'text', placeholder: 'Search sounds…', value: view.search });
  // hide things in place so the box keeps focus while you type
  const filter = () => {
    const want = view.search.toLowerCase();
    for (const family of list.querySelectorAll<HTMLElement>('.family')) {
      const whole = family.querySelector('h4')!.textContent!.toLowerCase().includes(want);
      let any = false;
      for (const b of family.querySelectorAll('button')) {
        b.hidden = !whole && !b.textContent!.toLowerCase().includes(want);
        any ||= !b.hidden;
      }
      family.hidden = !any;
    }
  };
  search.oninput = () => { view.search = search.value; filter(); };
  filter();

  return el('div', { className: 'picker' },
    el('div', { className: 'row' },
      search,
      button('Open instruments folder', () => send('openInstruments'),
        { title: 'Drop .sf2 files in there, then restart HForge' }),
      button('Scan for plugins', () => send('scanPlugins'), { title: 'Look for VST3 plugins' }),
      button('Plugins folder', () => send('openPluginsFolder'), { title: 'Drop .vst3 files in there, then scan' }),
      ...(track.plugin
        ? [button('Open plugin window', () => send('openPlugin', { plugin: track.plugin }), { className: 'accent' })]
        : [])),
    list);
}
