// Play the selected track while the Instrument tab is open, with the mouse on the keys at the bottom or from the computer keyboard.
// The home row is the white keys and the row above is the black keys, like a piano. Z and X move the octave.
import { preview } from './bridge';
import { button, el } from './dom';
import { NAMES, noteName } from './theory';
import type { Track } from './types';
import { isDrums, redraw, selectedTrack, view } from './view';

// the key's distance in semitones from the C on the left
const KEYS = 'awsedftgyhujkolp;';

export function octaveLabel() {
  return `C${view.pianoOctave}`;
}

function shift(by: number) {
  view.pianoOctave = Math.max(0, Math.min(8, view.pianoOctave + by));
  redraw();
}

const lowest = () => 12 * (view.pianoOctave + 1);

// the keys on screen, the same ones the computer keyboard plays, each marked with its letter
export function screenPiano(track: Track) {
  return el('div', { className: 'screen-piano' },
    button('◀', () => shift(-1), { title: 'Octave down (Z)' }),
    ...[...KEYS].map((letter, semitone) => {
      const pitch = lowest() + semitone;
      return el('div', {
        className: NAMES[pitch % 12].includes('#') ? 'black' : '',
        title: noteName(pitch), textContent: letter.toUpperCase(),
        onpointerdown: () => preview(track.id, [pitch]),
      });
    }),
    button('▶', () => shift(1), { title: 'Octave up (X)' }));
}

// A key held down repeats: it's still the piano's (so S doesn't fall through to Split), it just doesn't play again
export function pianoKey(key: string, repeat = false) {
  const track = selectedTrack();
  if (view.panel !== 'instrument' || !track || track.audio || isDrums(track)) return false;
  if (repeat) return key === 'z' || key === 'x' || KEYS.includes(key);

  if (key === 'z' || key === 'x') {
    shift(key === 'x' ? 1 : -1);
    return true;
  }

  const semitone = KEYS.indexOf(key);
  if (semitone < 0) return false;
  preview(track.id, [lowest() + semitone]);
  return true;
}
