// Play the selected track from the computer keyboard while the Instrument tab is open.
// The home row is the white keys and the row above is the black keys, like a piano. Z and X move the octave.
import { preview } from './bridge';
import { isDrums, redraw, selectedTrack, view } from './view';

// the key's distance in semitones from the C on the left
const KEYS = 'awsedftgyhujkolp;';

export function octaveLabel() {
  return `C${view.pianoOctave}`;
}

// A key held down repeats: it's still the piano's (so S doesn't fall through to Split), it just doesn't play again
export function pianoKey(key: string, repeat = false) {
  const track = selectedTrack();
  if (view.panel !== 'instrument' || !track || track.audio || isDrums(track)) return false;
  if (repeat) return key === 'z' || key === 'x' || KEYS.includes(key);

  if (key === 'z' || key === 'x') {
    view.pianoOctave = Math.max(0, Math.min(8, view.pianoOctave + (key === 'x' ? 1 : -1)));
    redraw();
    return true;
  }

  const semitone = KEYS.indexOf(key);
  if (semitone < 0) return false;
  preview(track.id, [12 * (view.pianoOctave + 1) + semitone]);
  return true;
}
