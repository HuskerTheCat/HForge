// The mixer: one strip per track and one for the master, each with a fader, a level meter and, on tracks, pan, mute and solo.
import { send } from './bridge';
import { el, iconButton, knob } from './dom';
import { icon } from './icons';
import { meter, spectrum } from './meters';
import { panText, volumeSlider } from './trackHeader';
import type { Track } from './types';
import { redraw, view } from './view';

const BUSES = ['Reverb', 'Delay'];       // the engine's send buses, in order

const dbText = (db: number) => `${db > 0 ? '+' : ''}${db.toFixed(1)} dB`;

// the fader and the meter side by side, with the level written under them
function levels(key: string, volume: number, name: string, commit: (v: number) => void) {
  const fader = volumeSlider(volume, commit, name);
  fader.classList.add('fader');
  const level = meter(key);
  level.classList.add('tall');
  const readout = el('span', { className: 'readout', textContent: dbText(volume) });
  fader.addEventListener('input', () => { readout.textContent = dbText(Number(fader.value)); });
  return [el('div', { className: 'faders' }, fader, level), readout];
}

function trackStrip(track: Track) {
  const set = (change: object) => send('setTrack', { track: track.id, ...change });
  const toggle = (picture: Parameters<typeof icon>[0], title: string, on: boolean, run: () => void) =>
    iconButton(icon(picture), title, run, { className: on ? 'on' : '' });

  const name = el('button', { className: 'strip-name', textContent: track.name, title: track.name,
    onclick: () => { view.trackId = track.id; redraw(); } });
  name.style.borderTopColor = track.color;

  // how much of the track goes to each shared bus, a bus's own track doesn't send
  const sends = track.isReturn ? [] : BUSES.map((bus, i) =>
    el('label', { className: 'send' },
      knob(0, 1, track.sends[i], `${bus} send: ${Math.round(track.sends[i] * 100)}% (drag up or down, double-click for none)`,
        amount => send('setSend', { track: track.id, bus: i, amount }), 0),
      el('small', { textContent: bus.slice(0, 3) })));

  return el('div', { className: 'strip' + (view.trackId === track.id ? ' selected' : '') },
    name,
    knob(-1, 1, track.pan, `Pan: ${panText(track.pan)} (double-click to centre)`, pan => set({ pan })),
    ...sends,
    ...levels(track.id, track.volume, 'Volume', volume => set({ volume })),
    el('div', { className: 'row' },
      toggle('mute', 'Mute', track.mute, () => set({ mute: !track.mute })),
      toggle('solo', 'Solo', track.solo, () => set({ solo: !track.solo }))));
}

export function mixer() {
  const { song } = view;
  const master = el('div', { className: 'strip master-strip' },
    el('span', { className: 'strip-name', textContent: 'Master' }),
    ...levels('master', song.masterVolume, 'Master volume', masterVolume => send('setSong', { masterVolume })));

  return el('div', { id: 'mixer' }, ...song.tracks.map(trackStrip), master, spectrum());
}
