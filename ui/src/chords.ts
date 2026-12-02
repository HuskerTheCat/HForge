import { previewNotes, send } from './bridge';
import { button, el } from './dom';
import { keyPicker } from './keys';
import { seek } from './playhead';
import { chordNotes, chordsInKey, STYLES, type Chord } from './theory';
import { barStart, nextBar, redraw, selectedTrack, view } from './view';

const KEYS = ['q', 'w', 'e', 'r', 'a', 's', 'd', 'f'];

// which pads usually follow each one, so there's always a next chord that sounds right in the key
const NEXT = [[3, 4, 5], [4, 6, 3], [5, 3, 1], [0, 4, 1], [0, 5, 3], [3, 1, 4], [0, 2, 5], [0, 3, 5]];
let last = -1;      // the pad played last

function play(chord: Chord) {
  const track = selectedTrack();
  if (track) previewNotes(track.id, chordNotes(chord, view.chordStyle, view.song.beatsPerBar));
}

// Puts one bar of the chord at the play line, then moves on to the next bar.
function add(chord: Chord) {
  const track = selectedTrack()!;
  const start = barStart(view.beat), bar = nextBar(start) - start;     // bars change length with the time signature
  send('addChord', { track: track.id, start, length: bar, notes: chordNotes(chord, view.chordStyle, bar) });
  play(chord);
  seek(start + bar);
}

// true if the key was one of the pads. Held down it doesn't play again and again.
function choose(index: number) {
  last = index;
  play(chordsInKey(view.keyRoot, view.minor)[index]);
  redraw();
}

export function chordKey(key: string, repeat = false) {
  const index = KEYS.indexOf(key);
  if (view.panel !== 'chords' || index < 0) return false;
  if (!repeat) choose(index);
  return true;
}

export function chordsPanel() {
  const track = selectedTrack();
  if (!track) return el('p', { textContent: 'Pick a track first.' });

  const pads = chordsInKey(view.keyRoot, view.minor).map((chord, i) => {
    const next = last >= 0 && NEXT[last].includes(i);
    const pad = el('div', { className: next ? 'pad next' : 'pad', title: next ? 'Sounds good after the last one' : '' },
      el('b', { textContent: chord.name }),
      el('kbd', { textContent: KEYS[i].toUpperCase() }),
      button('+', () => { last = i; add(chord); }, { title: 'Add at the play line', onpointerdown: (e: Event) => e.stopPropagation() }));
    pad.onpointerdown = () => choose(i);
    return pad;
  });

  const styles = Object.keys(STYLES).map(name =>
    button(name, () => { view.chordStyle = name; redraw(); }, { className: view.chordStyle === name ? 'on' : '' }));

  return el('div', { className: 'chords' },
    el('div', {},
      el('div', { className: 'row' }, keyPicker(), el('span', { className: 'hint', textContent: `on ${track.name}` })),
      el('div', { className: 'pads' }, ...pads),
      el('p', { className: 'hint', textContent: last < 0 ? 'Play a chord and the ones that follow it well light up.'
        : `Try next: ${NEXT[last].map(i => chordsInKey(view.keyRoot, view.minor)[i].name).join(', ')}` })),
    el('div', { className: 'styles' }, el('h4', { textContent: 'Playing styles' }), ...styles));
}
