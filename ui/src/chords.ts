import { previewNotes, send } from './bridge';
import { button, el } from './dom';
import { keyPicker } from './keys';
import { seek } from './playhead';
import { chordNotes, chordsInKey, STYLES, type Chord } from './theory';
import { redraw, selectedTrack, view } from './view';

const KEYS = ['q', 'w', 'e', 'r', 'a', 's', 'd', 'f'];

function play(chord: Chord) {
  const track = selectedTrack();
  if (track) previewNotes(track.id, chordNotes(chord, view.chordStyle, view.song.beatsPerBar));
}

// Puts one bar of the chord at the play line, then moves on to the next bar.
function add(chord: Chord) {
  const track = selectedTrack()!;
  const bar = view.song.beatsPerBar;
  const start = Math.floor(view.beat / bar + 0.001) * bar;
  send('addChord', { track: track.id, start, length: bar, notes: chordNotes(chord, view.chordStyle, bar) });
  play(chord);
  seek(start + bar);
}

// true if the key was one of the pads
export function chordKey(key: string) {
  const index = KEYS.indexOf(key);
  if (view.panel !== 'chords' || index < 0) return false;
  play(chordsInKey(view.keyRoot, view.minor)[index]);
  return true;
}

export function chordsPanel() {
  const track = selectedTrack();
  if (!track) return el('p', { textContent: 'Pick a track first.' });

  const pads = chordsInKey(view.keyRoot, view.minor).map((chord, i) => {
    const pad = el('div', { className: 'pad' },
      el('b', { textContent: chord.name }),
      el('kbd', { textContent: KEYS[i].toUpperCase() }),
      button('+', () => add(chord), { title: 'Add at the play line', onpointerdown: (e: Event) => e.stopPropagation() }));
    pad.onpointerdown = () => play(chord);
    return pad;
  });

  const styles = Object.keys(STYLES).map(name =>
    button(name, () => { view.chordStyle = name; redraw(); }, { className: view.chordStyle === name ? 'on' : '' }));

  return el('div', { className: 'chords' },
    el('div', {},
      el('div', { className: 'row' }, keyPicker(), el('span', { className: 'hint', textContent: `on ${track.name}` })),
      el('div', { className: 'pads' }, ...pads)),
    el('div', { className: 'styles' }, el('h4', { textContent: 'Playing styles' }), ...styles));
}
