import { send } from './bridge';
import { button, el, iconButton } from './dom';
import { icon } from './icons';
import { keyPicker } from './keys';
import { meter } from './meters';
import { seek, stop } from './playhead';
import { volumeSlider } from './trackHeader';
import { nextBar, prevBar, redraw, view } from './view';

function number(value: number, min: number, max: number, commit: (v: number) => void) {
  const input = el('input', { type: 'number', min, max, value: String(value) });
  // a cleared box would read as 0 and jump to the lowest tempo, put the old value back instead
  input.onchange = () => input.value === '' ? input.value = String(value) : commit(Number(input.value));
  return input;
}

export function transportBar() {
  const { song } = view;
  const set = (change: object) => send('setSong', change);
  const bar = song.beatsPerBar;

  return el('footer', {},
    el('label', { className: 'master' }, 'Master',
      volumeSlider(song.masterVolume, masterVolume => set({ masterVolume }), 'Master volume'),
      meter('master'),
      button('Fx', () => { view.panel = view.panel === 'master' ? '' : 'master'; redraw(); },
        { title: 'Effects on the whole song', className: view.panel === 'master' ? 'on' : '' }),
      button('Auto', () => { view.lanesOpen.has('master') ? view.lanesOpen.delete('master') : view.lanesOpen.add('master'); redraw(); },
        { title: 'Draw the master volume over time', className: view.lanesOpen.has('master') ? 'on' : '' })),
    el('div', { className: 'transport' },
      el('span', { id: 'clock', textContent: '00:00.0' }),
      el('div', { className: 'group' },
        iconButton(icon('play'), 'Play (Space)', () => send('play'), { id: 'play' }),
        iconButton(icon('stop'), 'Stop (Space)', stop),
        iconButton(icon('start'), 'Back to start (Home)', () => seek(0)),
        iconButton(icon('back'), 'Back a bar (←)', () => seek(prevBar(view.beat))),
        iconButton(icon('forward'), 'Forward a bar (→)', () => seek(nextBar(view.beat)))),
      iconButton(icon('loop'), 'Loop', () => set({ loopOn: !song.loopOn }), { className: song.loopOn ? 'on' : '' }),
      keyPicker(),
      el('label', {}, number(Math.round(song.bpm), 20, 300, bpm => set({ bpm })), 'bpm'),
      el('label', {}, number(bar, 1, 16, beatsPerBar => set({ beatsPerBar })), '/ 4'),
      iconButton(icon('metronome'), 'Metronome', () => set({ metronome: !song.metronome }),
        { className: song.metronome ? 'on' : '' })),
    el('span', {}),
  );
}
