// The effects tab: the track's chain on the left (sound runs through it left to right)
// and the library on the right. Drag from the library into the chain, or drag cards to reorder.
import { send } from './bridge';
import { button, el, iconButton, slider } from './dom';
import { presetBar } from './effectPresets';
import { isFavorite, star } from './favorites';
import { effectIcon, icon } from './icons';
import { keyPicker } from './keys';
import { NAMES, noteName } from './theory';
import type { Effect, EffectSetting } from './types';
import { redraw, selectedTrack, view } from './view';

function readable(v: number, format: string) {
  if (format === 'percent') return `${Math.round(v * 100)}%`;
  if (format === 'ms') return `${v < 10 ? v.toFixed(1) : Math.round(v)} ms`;
  if (format === 'db') return `${v.toFixed(1)} dB`;
  if (format === 'hz') return v < 100 ? `${v.toFixed(2)} Hz` : `${Math.round(v)} Hz`;
  if (format === 'gain') return `${(20 * Math.log10(v)).toFixed(1)} dB`;
  if (format === 'semi') return `${Math.round(v) > 0 ? '+' : ''}${Math.round(v)}`;
  if (format === 's') return `${v.toFixed(1)} s`;
  if (format === 'count') return String(Math.round(v));
  if (format === 'key') return NAMES[Math.round(v)];
  if (format === 'note') return noteName(Math.round(v));
  if (format === 'scale') return ['Any note', 'Major', 'Minor'][Math.round(v)];
  if (format === 'chord') return ['One note', 'Major', 'Minor'][Math.round(v)];
  if (format === 'speed') return ['1/4', '1/8', '1/16', '1/32'][Math.round(v)];
  if (format === 'pattern') return ['Up', 'Down', 'Up and down', 'Random'][Math.round(v)];
  if (format === 'ratio') return `${(1 / v).toFixed(1)} : 1`;
  return v.toFixed(1);
}

// VST3 effects all share the plug icon, the built in ones each have their own
function iconFor(name: string, isPlugin: boolean) {
  return isPlugin ? icon('plug') : effectIcon(name);
}

function setting(effect: Effect, s: EffectSetting) {
  const value = el('span', { textContent: readable(s.value, s.format) });
  const input = slider(s.min, s.max, (s.max - s.min) / 400, s.value, s.name,
    v => send('setEffect', { effect: effect.id, setting: s.id, value: v }));
  input.oninput = () => { value.textContent = readable(Number(input.value), s.format); };
  return el('label', {}, el('em', { textContent: s.name }), input, value);
}

// a compressor can be squeezed by another track instead of its own sound, like a kick ducking the bass
function duckFrom(effect: Effect) {
  const pick = el('select', { title: 'Squeeze this track whenever the picked track plays' },
    el('option', { value: '', textContent: 'Its own sound' }),
    ...view.song.tracks.filter(t => t.id !== view.trackId).map(t => el('option', { value: t.id, textContent: t.name })));
  pick.value = effect.sidechain;
  pick.onchange = () => send('setEffect', { effect: effect.id, sidechain: pick.value });
  return el('label', {}, el('em', { textContent: 'Duck from' }), pick);
}

function body(effect: Effect) {
  if (effect.error) return [el('p', { textContent: effect.error })];
  if (effect.isPlugin)
    return [button('Open plugin window', () => send('openPlugin', { plugin: effect.id }), { className: 'open' })];
  return [...effect.settings.map(s => setting(effect, s)), ...(effect.canSidechain ? [duckFrom(effect)] : [])];
}

function card(effect: Effect) {
  const node = el('div', { className: 'effect' + (effect.enabled ? '' : ' off') });
  // only the title drags, so the sliders still work
  const title = el('b', { draggable: true, title: 'Drag to move' }, iconFor(effect.name, effect.isPlugin), effect.name);
  title.ondragstart = e => {
    e.dataTransfer!.setData('text/plain', `move:${effect.id}`);
    e.dataTransfer!.setDragImage(node, 20, 20);
  };
  node.append(
    el('div', { className: 'row' },
      button(effect.enabled ? 'On' : 'Off', () => send('setEffect', { effect: effect.id, enabled: !effect.enabled }),
        { className: effect.enabled ? 'on' : '' }),
      title,
      button('✕', () => send('removeEffect', { effect: effect.id }), { title: 'Remove effect' })),
    ...body(effect));
  return node;
}

// where in the chain a drop at x lands, counting only effect cards
function dropIndex(chain: HTMLElement, x: number) {
  const cards = [...chain.querySelectorAll<HTMLElement>('.effect')];
  const at = cards.findIndex(c => { const r = c.getBoundingClientRect(); return x < r.left + r.width / 2; });
  return at === -1 ? cards.length : at;
}

// a track, or the master (id "master") which has the effects for the whole song
function chainRow(track: { id: string; effects: Effect[] }) {
  const end = el('div', { className: 'drop-here', textContent: 'Drag an effect here' });
  const chain = el('div', { className: 'chain' }, ...track.effects.map(card), end);

  const mark = (index: number) => {
    const slots = [...chain.querySelectorAll<HTMLElement>('.effect'), end];
    slots.forEach((s, i) => s.classList.toggle('drop-before', i === index));
  };
  chain.ondragover = e => { e.preventDefault(); mark(dropIndex(chain, e.clientX)); };
  chain.ondragleave = e => { if (!chain.contains(e.relatedTarget as Node)) mark(-1); };
  chain.ondrop = e => {
    e.preventDefault();
    mark(-1);
    const index = dropIndex(chain, e.clientX);
    const [kind, what] = e.dataTransfer!.getData('text/plain').split(/:(.*)/s);
    if (kind === 'add') send('addEffect', { track: track.id, type: what, index });
    if (kind === 'move') {
      const from = track.effects.findIndex(f => f.id === what);
      const to = index > from ? index - 1 : index;   // it leaves its old spot first
      if (to !== from) send('moveEffect', { effect: what, index: to });
    }
  };
  return chain;
}

// one line on what each built in effect does, shown in the library
const BLURBS: Record<string, string> = {
  'Arpeggiator': 'Plays held notes one at a time, in time.',
  'Limiter': 'Louder, without ever clipping.',
  'Pitch shifter': 'Moves the sound up or down.',
  'Vocal tune': 'Gently pulls singing onto the notes of a key.',
  'Vocoder': 'Your voice playing a synth chord.',
  'Hall reverb': 'Thick, smooth and long.',
  'Reverb': 'Real spaces, tight room to big hall.',
  'Big reverb': 'Huge, lush spaces.',
  'Small room': 'Tight rooms, from closet to hall.',
  'Plate': 'Smooth, bright plate reverb.',
  'Delay': 'Echoes that repeat and fade.',
  'Tape echo': 'Echoes with that old tape feel.',
  'EQ': 'Bass, mids, treble. Adjust all to taste.',
  'Low-pass': 'Cuts the highs for a darker sound.',
  'High-pass': 'Cuts the lows to thin a sound out.',
  'Resonant filter': 'A filter with a ringing peak at the cutoff.',
  'Band filter': 'Cuts lows and highs together, like an old radio.',
  'Tone tilt': 'Tilts the whole sound brighter or darker.',
  'Compressor': 'Evens out loud and quiet parts.',
  'Glue compressor': 'Gentle squeeze that holds a sound together.',
  'Heavy compressor': 'Strong, punchy squeeze.',
  'Pop compressor': 'Fast squeeze that tames sharp pops.',
  'De-esser': 'Softens harsh S sounds in vocals.',
  'Loudener': 'Makes things louder without clipping.',
  'Drum slam': 'Big, punchy squash for drums.',
  'Voice polish': 'Smooth, present voices.',
  'Leveler': 'Smooths out volume jumps.',
  'Chorus': 'Thickens a sound with a little wobble.',
  'Ensemble chorus': 'Rich, lush, many-voices chorus.',
  'Ensemble': 'Thick string-machine ensemble.',
  'Phaser': 'Sweeping, swirling movement.',
  'Vibrato': 'Wobbles the pitch up and down.',
  'Tremolo': 'Wobbles the volume up and down.',
  'Melt': 'Wobbly, melting, seasick pitch.',
  'Tape': 'Warm tape sound with a little wobble.',
  'Tape machine': 'A full tape deck: tone, wobble and drive.',
  'Vinyl': 'Dusty record-player sound.',
  'Saturation': 'Gentle warmth and weight.',
  'Distortion': 'Adds grit, warmth, or bite.',
  'Tube': 'Warm, glowing valve sound.',
  'Analog desk': 'Vintage mixing desk glue and drive.',
  'Crunch': 'Sharp, crunchy edge.',
  'Muscle': 'Adds weight and body.',
  'Fatten': 'Makes thin sounds thicker.',
  'Bass boost': 'Adds deep low end.',
  'Bass amp': 'A bass amp with tone controls.',
  'Bite': 'Adds sharp, clear bite.',
  'Lo-fi': 'Crunchy old-sampler sound.',
  'Widener': 'Makes a sound wider in the speakers.',
  'Distance': 'Pushes a sound further away.',
};

function blurbFor(name: string, isPlugin: boolean) {
  if (isPlugin) return 'A VST3 plugin on this computer.';
  if (!(name in BLURBS)) throw new Error(`No description for the effect ${name}`);
  return BLURBS[name];
}

// The right side of the screen, top bar to transport bar. Built in main.ts next to the editor.
export function effectsLibrary() {
  const types = view.song.effectTypes;
  const groups = ['Favorites', ...new Set(types.map(t => t.group))];
  const category = groups.includes(view.effectCategory) ? view.effectCategory : '';

  const chips = el('div', { className: 'chips' }, ...['All', ...groups].map(name =>
    button(name, () => { view.effectCategory = name === 'All' ? '' : name; redraw(); },
      { className: (category || 'All') === name ? 'on' : '' })));

  const families = groups.map(group => ({
    group,
    node: el('div', { className: 'family' }, el('h4', { textContent: group }),
      ...types.filter(t => group === 'Favorites' ? isFavorite(t.type) : t.group === group).map(t => {
        const plugin = t.group === 'VST3 plugins';
        const item = el('div', { className: 'library-item', draggable: true },
          el('span', { className: 'tile' }, iconFor(t.name, plugin)),
          el('div', {}, el('b', { textContent: t.name }), el('small', { textContent: blurbFor(t.name, plugin) })),
          star(t.type));
        item.ondragstart = e => e.dataTransfer!.setData('text/plain', `add:${t.type}`);
        return item;
      })),
  }));
  const list = el('div', { id: 'library-list' }, ...families.map(f => f.node));

  const search = el('input', { type: 'text', placeholder: 'Search by name or what it does…', value: view.effectSearch });
  // hide things in place so the box keeps focus while you type
  const filter = () => {
    const want = view.effectSearch.trim().toLowerCase();
    for (const { group, node } of families) {
      let any = false;
      for (const item of node.querySelectorAll<HTMLElement>('.library-item')) {
        item.hidden = !item.textContent!.toLowerCase().includes(want);
        any ||= !item.hidden;
      }
      node.hidden = !any || (category !== '' && group !== category);
    }
  };
  search.oninput = () => { view.effectSearch = search.value; filter(); };
  filter();

  return el('aside', { id: 'library', className: category ? 'single' : '' },
    el('div', { className: 'library-head' },
      el('strong', { textContent: 'Effects library' }),
      iconButton(icon('close'), 'Close the library', () => { view.libraryOpen = false; redraw(); })),
    search, chips, list);
}

const VOCAL_STYLES: [string, string, string][] = [
  ['natural', 'Natural', 'Light tuning, clean and close'],
  ['pop', 'Pop', 'Tighter tuning, punchy, with a little echo'],
  ['airy', 'Airy', 'Soft and bright with a long tail'],
];

// one click for singing: gentle tuning to the key, cleanup, compression and reverb. One undo takes it all off.
function vocalBar(track: string) {
  return el('div', { className: 'presets-bar' },
    el('strong', { textContent: 'Vocal chain' }), keyPicker(),
    ...VOCAL_STYLES.map(([style, label, tip]) =>
      button(label, () => send('vocalChain', { track, style, key: view.keyRoot, minor: view.minor }), { title: tip })));
}

function rack(owner: { id: string; effects: Effect[] }) {
  return el('div', { id: 'effects' },
    ...(view.libraryOpen ? [] : [button('Open effects library', () => { view.libraryOpen = true; redraw(); },
      { className: 'library-open' })]),
    ...(owner.id === 'master' ? [] : [vocalBar(owner.id)]),
    presetBar(owner),
    chainRow(owner));
}

export function effectsRack() {
  const track = selectedTrack();
  if (!track) return el('p', { textContent: 'Pick a track first.' });
  return rack(track);
}

export function masterRack() {
  return rack({ id: 'master', effects: view.song.masterEffects });
}
