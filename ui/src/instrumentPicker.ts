import { preview, send } from './bridge';
import { button, el, slider } from './dom';
import { isFavorite, star } from './favorites';
import { instrumentIcon } from './icons';
import { octaveLabel } from './pianoKeys';
import { soundBar } from './soundPresets';
import type { Instrument } from './types';
import { redraw, selectedTrack, view } from './view';

// the standard order every .sf2 "General MIDI" set follows, 8 sounds each, folded into
// the categories you'd look for (strings and choirs together, all the synths together...)
const FAMILIES = ['Piano', 'Mallets', 'Organ', 'Guitar', 'Bass', 'Strings', 'Strings', 'Brass',
  'Woodwind', 'Woodwind', 'Synth', 'Synth', 'Synth', 'World', 'Drums', 'Sound effects'];

// the order the categories show on the left
const CATEGORIES = ['Favorites', 'Piano', 'Mallets', 'Organ', 'Guitar', 'Bass', 'Strings', 'Brass', 'Woodwind', 'Synth',
  'World', 'Drums', 'Sound effects', 'More variations', 'My samples', 'VST3 plugins'];

// the sound knobs an instrument can have, in the order they show: name, label, the top of the slider, what it does
const KNOBS: [string, string, number, string][] = [
  ['attack', 'Attack', 2, 'How slowly each note fades in (seconds)'],
  ['decay', 'Decay', 4, 'How long it takes to settle down to the sustain level (seconds)'],
  ['sustain', 'Sustain', 1, 'How loud it stays while you hold the note'],
  ['release', 'Release', 4, 'How slowly the sound fades out after the note ends (seconds)'],
  ['brightness', 'Brightness', 1, 'All the way right is open, left is duller'],
  ['resonance', 'Resonance', 1, 'Makes the sound ring around the brightness setting'],
];
const WAVES = ['Sine', 'Saw', 'Square', 'Triangle'];

// single instrument files don't follow the General MIDI order, so say what they are
const FONT_CATEGORY: Record<string, string> = {
  'SpanishClassicalGuitar-20190618.sf2': 'Guitar',
  'Clarinet-20190818.sf2': 'Woodwind',
};

function family(i: Instrument) {
  if (i.font === 'VST3') return 'VST3 plugins';
  if (i.font === 'Samples') return 'My samples';
  if (i.font === 'Built-in') return 'Synth';
  if (i.font in FONT_CATEGORY) return FONT_CATEGORY[i.font];
  return i.bank === 128 ? 'Drums' : i.bank === 0 ? FAMILIES[Math.floor(i.number / 8)] : 'More variations';
}

// the names a kit file can have, same as the engine's list
const DRUM_ROWS = ['kick', 'snare', 'rim', 'clap', 'closed hat', 'open hat', 'low tom', 'mid tom', 'high tom', 'crash', 'ride'];

export function instrumentPicker() {
  const track = selectedTrack();
  if (!track) return el('p', { textContent: 'Pick a track first.' });

  // only say which .sf2 a sound is from when there's more than one
  const fonts = new Set(view.song.instruments.filter(i => i.font !== 'VST3' && i.font !== 'Samples' && i.font !== 'Built-in').map(i => i.font));
  const fontTag = (i: Instrument) =>
    fonts.size > 1 && fonts.has(i.font) ? el('small', { textContent: i.font.replace(/\.sf2$/i, '') }) : '';

  const groups = new Map<string, Instrument[]>(CATEGORIES.map(name => [name, []]));
  for (const i of view.song.instruments) {
    groups.get(family(i))!.push(i);
    if (isFavorite(i.id)) groups.get('Favorites')!.push(i);
  }
  for (const [name, items] of groups) if (items.length === 0) groups.delete(name);

  // open on the picked category, else the one the track's sound is in
  const current = view.song.instruments.find(i => i.id === track.instrument);
  const open = groups.has(view.family) ? view.family : current ? family(current) : [...groups.keys()][0];

  const categories = el('div', { id: 'instrument-categories', className: 'categories' }, ...[...groups.keys()].map(name =>
    el('button', { onclick: () => { view.family = name; view.search = ''; redraw(); }, className: name === open ? 'on' : '' },
      name === 'Favorites' ? el('span', { className: 'icon', textContent: '★' }) : instrumentIcon(name), name)));

  const list = el('div', { id: 'instrument-list' }, ...[...groups].map(([name, items]) =>
    el('div', { className: 'family' }, el('h4', { textContent: name }),
      el('div', { className: 'presets' }, ...items.map(i => el('button', {
        className: track.instrument === i.id ? 'on' : '',
        onclick: () => {
          send('setTrack', { track: track.id, instrument: i.id });
          preview(track.id, i.bank === 128 ? [36, 42] : [60, 64, 67]);
        },
      }, i.name, fontTag(i), star(i.id)))))));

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
      // a favorite is already listed in its own category, so a search skips the Favorites copy
      family.hidden = want === '' ? name !== open : !any || name === 'Favorites';
    }
  };
  search.oninput = () => { view.search = search.value; filter(); };
  filter();

  // shape the sound with whichever knobs the instrument has. Each change plays a chord so you hear it.
  const sound = track.sound;
  const change = (name: string, value: number) => {
    send('setSound', { track: track.id, [name]: value });
    preview(track.id, [60, 64, 67]);
  };
  const waves = sound && 'wave' in sound
    ? [el('label', { className: 'shape' }, 'Wave',
        el('select', { onchange: (e: Event) => change('wave', Number((e.target as HTMLSelectElement).value)) },
          ...WAVES.map((name, i) => el('option', { value: String(i), textContent: name, selected: sound.wave === i }))))]
    : [];
  const knobs = sound
    ? KNOBS.filter(([name]) => name in sound).map(([name, label, max, tip]) =>
        el('label', { className: 'shape' }, label, slider(0, max, 0.01, sound[name], tip, v => change(name, v))))
    : [];

  const soundRow = el('select', {},
    el('option', { value: '', textContent: 'Whole keyboard' }),
    ...DRUM_ROWS.map(row => el('option', { value: row, textContent: 'Drum: ' + row })));

  picker.append(
    ...(sound ? [el('div', { className: 'row' }, ...waves, ...knobs)] : []),
    el('div', { className: 'row' },
      search,
      el('small', { textContent: `Play with your keyboard: A to ; (Z and X change octave, now ${octaveLabel()})` }),
      ...(track.plugin
        ? [button('Open plugin window', () => send('openPlugin', { plugin: track.plugin }), { className: 'accent' })]
        : []),
      button('Open instruments folder', () => send('openInstruments'),
        { className: 'quiet', title: 'Drop .sf2 files in there, then restart HForge' }),
      el('label', { className: 'shape' }, 'Plays on',
        soundRow,
        button('Add sound…', () => send('addSound', { row: soundRow.value }),
          { className: 'quiet', title: 'Pick a .wav or .mp3 to play from the keyboard or a drum pad' })),
      button('Open samples folder', () => send('openSamples'),
        { className: 'quiet', title: 'Drop .wav or .mp3 files in there, or a folder of drum sounds named kick, snare...' }),
      button('Scan for plugins', () => send('scanPlugins'), { className: 'quiet', title: 'Look for VST3 plugins' }),
      button('Plugins folder', () => send('openPluginsFolder'),
        { className: 'quiet', title: 'Drop .vst3 files in there, then scan' })),
    soundBar(track),
    el('div', { className: 'picker-body' }, categories, list));
  return picker;
}
