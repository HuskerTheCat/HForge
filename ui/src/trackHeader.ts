import { send } from './bridge';
import { button, drag, el, iconButton, knob, slider } from './dom';
import { icon } from './icons';
import { meter } from './meters';
import { stop } from './playhead';
import { startTake } from './take';
import type { Instrument, Track } from './types';
import { isDrums, redraw, TRACK_COLORS, view, type Panel } from './view';

// set after adding a track, so the instrument list opens on it
export let pickNewTrack = false;
export function newTrackPicked() { pickNewTrack = false; }

function adder(label: string, instrument: Instrument | undefined) {
  return button(label, () => {
    pickNewTrack = true;
    send('addTrack', { instrument: instrument!.id });
  }, { className: 'add-track', disabled: !instrument });
}

export const addTrack = () => adder('+ Add track', view.song.instruments[0]);

export const addAudio = () => button('+ Add audio', () => {
  pickNewTrack = true;
  send('addAudioTrack');
}, { className: 'add-track' });

function open(track: Track, panel: Panel) {
  view.trackId = track.id;
  view.panel = panel;
  redraw();
}

const rowOf = (track: Track) => view.song.tracks.indexOf(track);
const moveTo = (track: Track, index: number) => {
  if (index !== rowOf(track)) send('moveTrack', { track: track.id, index });
};

// the palette plus any colour you like
function colorPicker(track: Track, done: () => void) {
  const custom = el('input', { type: 'color', value: track.color, title: 'Any colour' });
  custom.onchange = () => send('setTrack', { track: track.id, color: custom.value });
  return el('div', { className: 'swatches' },
    ...TRACK_COLORS.map(color => button('', () => { done(); send('setTrack', { track: track.id, color }); },
      { className: 'swatch' + (color === track.color ? ' on' : ''), title: color, style: `background:${color}` })),
    custom);
}

function moreMenu(track: Track) {
  const blur = () => (document.activeElement as HTMLElement)?.blur();
  const item = (label: string, run: () => void, disabled = false) =>
    button(label, () => { blur(); run(); }, { disabled });
  const row = rowOf(track), last = view.song.tracks.length - 1;
  return el('div', { className: 'menu more' },
    iconButton(icon('more'), 'Track menu', () => {}),
    el('div', { className: 'menu-items' },
      ...(track.audio ? [] : [item('Change instrument', () => open(track, 'instrument'))]),
      item('Effects', () => open(track, 'effects')),
      item(track.frozen ? 'Unfreeze track' : 'Freeze track', () => send('freezeTrack', { track: track.id, frozen: !track.frozen })),
      item('Delete track', () => send('removeTrack', { track: track.id })),
      item('Duplicate track', () => send('duplicateTrack', { track: track.id })),
      item('Move up', () => moveTo(track, row - 1), row === 0),
      item('Move down', () => moveTo(track, row + 1), row === last),
      ...view.song.folders.filter(f => f.id !== track.folder).map(f =>
        item(`Move to ${f.name}`, () => send('putInFolder', { track: track.id, folder: f.id }))),
      ...(track.folder ? [item('Take out of folder', () => send('putInFolder', { track: track.id, folder: '' }))] : []),
      colorPicker(track, blur)));
}

// Grab the header anywhere that isn't a control and drag it up or down to move the track.
function dragToReorder(header: HTMLElement, track: Track) {
  header.onpointerdown = e => {
    if (e.button !== 0 || (e.target as HTMLElement).closest('button, input, select, .knob, .menu, .row-resize')) return;
    drag(e, (_, dy) => {
      header.classList.add('lifted');
      header.style.transform = `translateY(${dy}px)`;
    }, (_, dy, up) => {
      header.classList.remove('lifted');
      header.style.transform = '';
      if (Math.abs(dy) < 4) return;
      // dropped on a folder's row: in it goes
      const folder = document.elementFromPoint(up.clientX, up.clientY)?.closest<HTMLElement>('.folder-line');
      if (folder) return send('putInFolder', { track: track.id, folder: folder.dataset.folder });
      // it goes right after the last header above the mouse. Folded away headers aren't on screen, so they're skipped.
      const others = [...document.querySelectorAll<HTMLElement>('.track-header')].filter(h => h !== header);
      const above = others.map((h, i) => ({ h, i })).filter(({ h }) => {
        const box = h.getBoundingClientRect();
        return h.offsetParent !== null && box.top + box.height / 2 < up.clientY;
      });
      moveTo(track, above.length ? above[above.length - 1].i + 1 : 0);
    });
    header.focus();     // so Delete removes the track that was just clicked
  };
}

// The bottom edge: drag it to make the row taller or shorter.
function resizer(track: Track) {
  const edge = el('div', { className: 'row-resize', title: 'Drag to make the track taller or shorter' });
  edge.onpointerdown = e => {
    if (e.button !== 0) return;
    e.stopPropagation();
    const line = edge.closest<HTMLElement>('.line')!;
    const from = edge.parentElement!.getBoundingClientRect().height;
    const height = (dy: number) => Math.round(Math.max(56, Math.min(240, from + dy)));
    drag(e, (_, dy) => line.style.setProperty('--row', `${height(dy)}px`), (_, dy) => {
      view.trackHeights.set(track.id, height(dy));
      redraw();
    });
  };
  edge.ondblclick = () => { view.trackHeights.delete(track.id); redraw(); };
  return edge;
}

export const panText = (pan: number) =>
  Math.abs(pan) < 0.005 ? 'centre' : `${Math.round(Math.abs(pan) * 100)}% ${pan < 0 ? 'left' : 'right'}`;

// shows its level in dB while you hover or drag, double-click puts it back to 0 dB
export function volumeSlider(value: number, commit: (v: number) => void, name = 'Volume') {
  // all the way down is off, not just quiet
  const input = slider(-60, 6, 0.5, value, '', v => commit(v <= -60 ? -100 : v));
  const label = () => {
    const db = Number(input.value);
    input.title = `${name}: ${db <= -60 ? 'off' : db.toFixed(1) + ' dB'} (double-click for 0 dB)`;
  };
  label();
  input.addEventListener('input', label);
  input.ondblclick = () => commit(0);
  return input;
}

// records the microphone onto this track from the playhead, click again (or Stop) to end the take
function recordButton(track: Track) {
  const here = view.recording === track.id;
  return iconButton(icon('record'), here ? 'Stop recording' : 'Record from the microphone',
    () => { if (here) return stop(); startTake(); send('record', { track: track.id }); },
    { className: 'record' + (here ? ' on' : '') });
}

export function trackHeader(track: Track) {
  const set = (change: object) => send('setTrack', { track: track.id, ...change });
  const sound = view.song.instruments.find(i => i.id === track.instrument);
  const broken = !track.audio && (!sound || !!track.error);

  const name = el('input', { className: 'track-name', value: track.name,
    title: track.audio ? 'Audio track' : sound?.name ?? 'Instrument missing' });
  name.onchange = () => set({ name: name.value });

  const toggle = (picture: Parameters<typeof icon>[0], title: string, on: boolean, run: () => void) =>
    iconButton(icon(picture), title, run, { className: on ? 'on' : '' });

  const lanes = () => {
    if (!view.lanesOpen.delete(track.id)) view.lanesOpen.add(track.id);
    redraw();
  };

  const badge = iconButton(icon(track.audio ? 'solo' : track.plugin ? 'plug' : isDrums(track) ? 'drum' : 'keys'),
    track.audio ? 'Audio track' : broken ? track.error || 'Instrument missing' : sound!.name,
    () => open(track, track.audio ? 'effects' : 'instrument'),
    { className: 'badge' + (broken ? ' broken' : '') });

  // focusable so Delete or Backspace can remove it once it's clicked
  const header = el('div', { className: 'track-header' + (view.trackId === track.id ? ' selected' : '') + (track.frozen ? ' frozen' : ''), tabIndex: 0 },
    meter(track.id),
    badge,
    el('div', { className: 'track-main' },
      el('div', { className: 'row' }, name,
        ...(track.frozen ? [el('span', { className: 'frozen-tag', textContent: 'Frozen',
          title: 'Rendered to save CPU. Unfreeze it from the track menu to edit it' })] : []),
        moreMenu(track)),
      el('div', { className: 'row' },
        ...(track.audio ? [recordButton(track)] : []),
        ...(track.instrument.startsWith('synth:')
          ? [iconButton(icon('synth'), 'Synth maker', () => send('openSynth', { track: track.id }))] : []),
        toggle('mute', 'Mute', track.mute, () => set({ mute: !track.mute })),
        toggle('solo', 'Solo', track.solo, () => set({ solo: !track.solo })),
        toggle('line', 'Automation', view.lanesOpen.has(track.id), lanes),
        volumeSlider(track.volume, volume => set({ volume })),
        knob(-1, 1, track.pan, `Pan: ${panText(track.pan)} (double-click to centre)`, pan => set({ pan })))),
    resizer(track),
  );
  header.dataset.track = track.id;
  dragToReorder(header, track);
  return header;
}
