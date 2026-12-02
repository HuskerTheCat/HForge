// Ready-made drum beats and random variations on the one you have.
import { send } from './bridge';
import { button, el } from './dom';
import { contentLength, pick } from './notes';
import type { Clip, Note } from './types';

const KICK = 36, SNARE = 38, CLAP = 39, HAT = 42, OPEN = 46, RIM = 37;

// one bar of sixteenths per drum: x is a hit, o a soft one
const PATTERNS: Record<string, [number, string][]> = {
  'Rock': [[KICK, 'x.......x.x.....'], [SNARE, '....x.......x...'], [HAT, 'x.o.x.o.x.o.x.o.']],
  'Four on the floor': [[KICK, 'x...x...x...x...'], [CLAP, '....x.......x...'], [OPEN, '..x...x...x...x.']],
  'Hip hop': [[KICK, 'x......x..x.....'], [SNARE, '....x.......x...'], [HAT, 'x.x.x.x.x.x.x.x.']],
  'Trap': [[KICK, 'x.....x...x.....'], [CLAP, '........x.......'], [HAT, 'xoxoxoxoxoxoxxxx']],
  'Funk': [[KICK, 'x.x.......x..x..'], [SNARE, '....x..o.o..x..o'], [HAT, 'xoxoxoxoxoxoxoxo']],
  'Breakbeat': [[KICK, 'x.x.......xx....'], [SNARE, '....x..x.x..x..x'], [HAT, 'x.x.x.x.x.x.x.x.']],
  'Reggaeton': [[KICK, 'x...x...x...x...'], [SNARE, '...x..x....x..x.'], [HAT, 'x.x.x.x.x.x.x.x.']],
  'Half time': [[KICK, 'x.........x.....'], [SNARE, '........x.......'], [HAT, 'x.x.x.x.x.x.x.x.']],
  'Bossa': [[KICK, 'x..xx..xx..xx..x'], [RIM, 'x..x..x...x..x..'], [HAT, 'xoxoxoxoxoxoxoxo']],
};

// swaps every note in the clip for these, as one undo
function replace(clip: Clip, notes: Note[]) {
  pick([]);
  send('batch', { commands: [
    ...(clip.notes.length ? [{ command: 'removeNotes', args: { clip: clip.id, indices: clip.notes.map((_, i) => i) } }] : []),
    { command: 'addNotes', args: { clip: clip.id, notes } },
  ] });
}

// the bar repeated to fill the clip
function fill(clip: Clip, name: string) {
  const notes: Note[] = [];
  for (let bar = 0; bar < contentLength(clip) - 0.001; bar += 4)
    for (const [pitch, steps] of PATTERNS[name])
      [...steps].forEach((s, i) => {
        const start = bar + i / 4;
        if (s !== '.' && start < contentLength(clip) - 0.001) notes.push({ pitch, start, length: 0.25, velocity: s === 'x' ? 105 : 60 });
      });
  replace(clip, notes);
}

// A new take on the beat: strengths wander, some off-beat hits drop out, a few quiet ones appear.
// Hits on a beat stay, so it's still the same groove.
function vary(clip: Clip) {
  const onBeat = (b: number) => Math.abs(b - Math.round(b)) < 0.05;
  const jitter = (v: number) => Math.max(1, Math.min(127, Math.round(v + (Math.random() - 0.5) * 24)));

  const notes = clip.notes
    .filter(n => onBeat(n.start) || Math.random() > 0.15)
    .map(n => ({ ...n, velocity: jitter(n.velocity), pitch: n.pitch === HAT && !onBeat(n.start) && Math.random() < 0.06 ? OPEN : n.pitch }));

  for (let start = 0.25; start < contentLength(clip) - 0.001; start += 0.25) {
    if (onBeat(start) || Math.random() > 0.08) continue;
    const pitch = [KICK, SNARE, HAT][Math.floor(Math.random() * 3)];
    if (!notes.some(n => n.pitch === pitch && Math.abs(n.start - start) < 0.1))
      notes.push({ pitch, start, length: 0.25, velocity: jitter(pitch === KICK ? 85 : 50) });
  }
  replace(clip, notes);
}

export function patternTools(clip: Clip) {
  const list = el('select', { title: 'Fill the clip with a ready-made beat (undo brings yours back)' },
    el('option', { value: '', textContent: 'Pattern…' }), ...Object.keys(PATTERNS).map(n => el('option', { value: n, textContent: n })));
  list.onchange = () => { if (list.value) fill(clip, list.value); };
  return el('span', { className: 'row' }, list,
    button('Vary', () => vary(clip), { title: 'A random variation on this beat. Press again for another, undo to go back' }));
}
