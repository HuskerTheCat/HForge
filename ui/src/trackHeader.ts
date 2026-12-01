import { send } from './bridge';
import { button, el, iconButton, knob, slider } from './dom';
import { icon } from './icons';
import { meter } from './meters';
import type { Instrument, Track } from './types';
import { isDrums, redraw, view, type Panel } from './view';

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

// the standard kit is number 0 in the drum bank
export const addDrums = () => adder('+ Add drums', view.song.instruments.find(i => i.bank === 128 && i.number === 0));

function open(track: Track, panel: Panel) {
  view.trackId = track.id;
  view.panel = panel;
  redraw();
}

function moreMenu(track: Track) {
  const item = (label: string, run: () => void) =>
    button(label, () => { (document.activeElement as HTMLElement)?.blur(); run(); });
  return el('div', { className: 'menu more' },
    iconButton(icon('more'), 'Track menu', () => {}),
    el('div', { className: 'menu-items' },
      ...(track.audio ? [] : [item('Change instrument', () => open(track, 'instrument'))]),
      item('Effects', () => open(track, 'effects')),
      item('Delete track', () => send('removeTrack', { track: track.id }))));
}

const panText = (pan: number) =>
  Math.abs(pan) < 0.005 ? 'centre' : `${Math.round(Math.abs(pan) * 100)}% ${pan < 0 ? 'left' : 'right'}`;

// shows its level in dB while you hover or drag, double-click puts it back to 0 dB
export function volumeSlider(value: number, commit: (v: number) => void, name = 'Volume') {
  const input = slider(-60, 6, 0.5, value, '', commit);
  const label = () => { input.title = `${name}: ${Number(input.value).toFixed(1)} dB (double-click for 0 dB)`; };
  label();
  input.addEventListener('input', label);
  input.ondblclick = () => commit(0);
  return input;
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

  const header = el('div', { className: 'track-header' + (view.trackId === track.id ? ' selected' : '') },
    meter(track.id),
    badge,
    el('div', { className: 'track-main' },
      el('div', { className: 'row' }, name, moreMenu(track)),
      el('div', { className: 'row' },
        toggle('mute', 'Mute', track.mute, () => set({ mute: !track.mute })),
        toggle('solo', 'Solo', track.solo, () => set({ solo: !track.solo })),
        toggle('line', 'Automation', view.lanesOpen.has(track.id), lanes),
        volumeSlider(track.volume, volume => set({ volume })),
        knob(-1, 1, track.pan, `Pan: ${panText(track.pan)} (double-click to centre)`, pan => set({ pan })))),
  );
  return header;
}
