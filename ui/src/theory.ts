// Just enough music theory for the chord pads and key tools.
export const NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];

export const noteName = (pitch: number) => `${NAMES[pitch % 12]}${Math.floor(pitch / 12) - 1}`;

export interface Chord { name: string; pitches: number[] }

const SHAPES = {
  '': [0, 4, 7], m: [0, 3, 7], dim: [0, 3, 6], '7': [0, 4, 7, 10],
} as const;

// the eight pads: the seven chords of the key, plus one with some pull to it
export function chordsInKey(root: number, minor: boolean): Chord[] {
  const chords: [number, keyof typeof SHAPES][] = minor
    ? [[0, 'm'], [2, 'dim'], [3, ''], [5, 'm'], [7, 'm'], [8, ''], [10, ''], [7, '']]
    : [[0, ''], [2, 'm'], [4, 'm'], [5, ''], [7, ''], [9, 'm'], [11, 'dim'], [0, '7']];

  return chords.map(([step, shape]) => ({
    name: NAMES[(root + step) % 12] + shape,
    pitches: SHAPES[shape].map(i => 60 + (root + step) % 12 + i),
  }));
}

type Hit = { start: number; length: number; pitches: number[] };

const hits = (chord: number[], starts: number[], length: number): Hit[] =>
  starts.map(start => ({ start, length, pitches: chord }));

// How one bar of a chord gets played.
export const STYLES: Record<string, (chord: number[], beats: number) => Hit[]> = {
  'Full Chord': (c, beats) => hits(c, [0], beats),
  'On One': c => hits(c, [0], 1),
  'On Air': (c, beats) => hits(c, [...Array(beats).keys()].map(b => b + 0.5), 0.5),
  'One and Three': (c, beats) => hits(c, [0, 2].filter(b => b < beats), 1),
  'All Four': (c, beats) => hits(c, [...Array(beats).keys()], 0.75),
  'Eighths': (c, beats) => hits(c, [...Array(beats * 2).keys()].map(b => b / 2), 0.4),
  'Arpeggio': (c, beats) => [...Array(beats * 2).keys()]
    .map(i => ({ start: i / 2, length: 0.5, pitches: [c[i % c.length]] })),
  'Strum': (c, beats) => c.map((p, i) => ({ start: i * 0.06, length: beats - i * 0.06, pitches: [p] })),
};

export function chordNotes(chord: Chord, style: string, beats: number) {
  return STYLES[style](chord.pitches, beats).flatMap(hit =>
    hit.pitches.map(pitch => ({ pitch, start: hit.start, length: hit.length, velocity: 95 })));
}
