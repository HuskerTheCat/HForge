import { preview, send } from './bridge';
import { button, el } from './dom';
import type { Instrument } from './types';
import { redraw, selectedTrack, view } from './view';

// the standard order every .sf2 "General MIDI" set follows, 8 sounds each
const FAMILIES = ['Piano', 'Mallets', 'Organ', 'Guitar', 'Bass', 'Strings', 'Ensemble', 'Brass',
  'Reed', 'Pipe', 'Synth lead', 'Synth pad', 'Synth effects', 'World', 'Percussion', 'Sound effects'];

function family(i: Instrument) {
  if (i.font === 'VST3') return 'VST3 plugins';
  if (i.font === 'Samples') return 'My samples';
  return i.bank === 128 ? 'Drum kits' : i.bank === 0 ? FAMILIES[Math.floor(i.number / 8)] : 'More variations';
}

export function instrumentPicker() {
  const track = selectedTrack();
  if (!track) return el('p', { textContent: 'Pick a track first.' });

  // only say which .sf2 a sound is from when there's more than one
  const fonts = new Set(view.song.instruments.filter(i => i.font !== 'VST3' && i.font !== 'Samples').map(i => i.font));
  const groupName = (i: Instrument) =>
    fonts.size > 1 && i.font !== 'VST3' && i.font !== 'Samples' ? `${family(i)} · ${i.font.replace(/\.sf2$/i, '')}` : family(i);

  const groups = new Map<string, Instrument[]>();
  for (const i of view.song.instruments)
    groups.set(groupName(i), [...(groups.get(groupName(i)) ?? []), i]);

  // open on the picked category, else the one the track's sound is in
  const current = view.song.instruments.find(i => i.id === track.instrument);
  const open = groups.has(view.family) ? view.family : current ? groupName(current) : [...groups.keys()][0];

  const categories = el('div', { className: 'categories' }, ...[...groups.keys()].map(name =>
    button(name, () => { view.family = name; view.search = ''; redraw(); },
      { className: name === open ? 'on' : '' })));

  const list = el('div', { id: 'instrument-list' }, ...[...groups].map(([name, items]) =>
    el('div', { className: 'family' }, el('h4', { textContent: name }),
      el('div', { className: 'presets' }, ...items.map(i => button(i.name, () => {
        send('setTrack', { track: track.id, instrument: i.id });
        preview(track.id, i.bank === 128 ? [36, 42] : [60, 64, 67]);
      }, { className: track.instrument === i.id ? 'on' : '' }))))));

  const picker = el('div', { className: 'picker' });
  const search = el('input', { type: 'text', placeholder: 'Search all sounds…', value: view.search });
  // hide things in place so the box keeps focus while you type
  const filter = () => {
    const want = view.search.trim().toLowerCase();
    picker.classList.toggle('searching', want !== '');
    for (const family of list.querySelectorAll<HTMLElement>('.family')) {
      const name = family.querySelector('h4')!.textContent!;
      const whole = want !== '' && name.toLowerCase().includes(want);
      let any = false;
      for (const b of family.querySelectorAll('button')) {
        b.hidden = want !== '' && !whole && !b.textContent!.toLowerCase().includes(want);
        any ||= !b.hidden;
      }
      family.hidden = want === '' ? name !== open : !any;
    }
  };
  search.oninput = () => { view.search = search.value; filter(); };
  filter();

  picker.append(
    el('div', { className: 'row' },
      search,
      ...(track.plugin
        ? [button('Open plugin window', () => send('openPlugin', { plugin: track.plugin }), { className: 'accent' })]
        : []),
      button('Open instruments folder', () => send('openInstruments'),
        { className: 'quiet', title: 'Drop .sf2 files in there, then restart HForge' }),
      button('Open samples folder', () => send('openSamples'),
        { className: 'quiet', title: 'Drop .wav or .mp3 files in there, or a folder of drum sounds named kick, snare...' }),
      button('Scan for plugins', () => send('scanPlugins'), { className: 'quiet', title: 'Look for VST3 plugins' }),
      button('Plugins folder', () => send('openPluginsFolder'),
        { className: 'quiet', title: 'Drop .vst3 files in there, then scan' })),
    el('div', { className: 'picker-body' }, categories, list));
  return picker;
}
