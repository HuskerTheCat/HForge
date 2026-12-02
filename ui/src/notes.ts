// Which notes are selected, and the things you can do to them.
// Notes are picked by pitch and start, so the selection survives the engine re-sorting them.
import { preview, send } from './bridge';
import { button, el } from './dom';
import { beatInClip } from './playhead';
import type { Clip, Note } from './types';
import { redraw, clipTrack, pickedClips, selectedClip, view } from './view';

export const noteKey = (n: Note) => `${n.pitch}/${n.start.toFixed(3)}`;
export const contentLength = (clip: Clip) => clip.loop || clip.offset + clip.length;
export const minLength = () => view.snap ? view.snapSize : 1 / 16;

export function pickedIndices(clip: Clip) {
  return clip.notes.flatMap((n, i) => view.picked.has(noteKey(n)) ? [i] : []);
}

export const pickedNotes = (clip: Clip) => clip.notes.filter(n => view.picked.has(noteKey(n)));

export function pick(notes: Note[]) {
  view.picked = new Set(notes.map(noteKey));
}

export function hear(pitch: number) {
  const track = clipTrack();
  if (track) preview(track.id, [pitch]);
}

// Keeps a note inside the clip and the keyboard. A note that runs past the end (after a split, or a
// clip made shorter) keeps its start, it isn't pushed earlier.
function fit(clip: Clip, n: Note): Note {
  return {
    pitch: Math.max(0, Math.min(127, n.pitch)),
    start: Math.max(0, Math.min(contentLength(clip) - 1 / 16, n.start)),
    length: Math.max(1 / 16, n.length),
    velocity: n.velocity,
    chance: n.chance ?? 100,
  };
}

// Changes every selected note the same way.
export function changePicked(change: (n: Note) => Partial<Note>) {
  const clip = selectedClip()!;
  const changes = pickedIndices(clip).map(index => ({ index, ...fit(clip, { ...clip.notes[index], ...change(clip.notes[index]) }) }));
  if (!changes.length) return;
  pick(changes);
  send('setNotes', { clip: clip.id, notes: changes });
}

export function addNotes(notes: Note[]) {
  const clip = selectedClip()!;
  const fitted = notes.map(n => fit(clip, n));
  pick(fitted);
  send('addNotes', { clip: clip.id, notes: fitted });
}

export function removeNotes(indices: number[]) {
  if (indices.length) send('removeNotes', { clip: view.clipId, indices });
}

export function deletePicked() {
  removeNotes(pickedIndices(selectedClip()!));
  view.picked.clear();
}

export function pickAll() {
  pick(selectedClip()!.notes);
  redraw();
}

let clipboard: Note[] = [];

export function copyPicked() {
  clipboard = pickedNotes(selectedClip()!).map(n => ({ ...n }));
}

// at the play line if it's inside this clip, otherwise where they came from
export function paste() {
  if (!clipboard.length) return;
  const first = Math.min(...clipboard.map(n => n.start));
  const at = beatInClip();
  const to = at < 0 ? first : view.snap ? Math.round(at / view.snapSize) * view.snapSize : at;
  addNotes(clipboard.map(n => ({ ...n, start: n.start - first + to })));
}

// copies the selection right after itself
export function duplicatePicked() {
  const notes = pickedNotes(selectedClip()!);
  const span = Math.max(...notes.map(n => n.start + n.length)) - Math.min(...notes.map(n => n.start));
  addNotes(notes.map(n => ({ ...n, start: n.start + span })));
}

const SWINGS: [string, number][] = [['Light', 0.2], ['Medium', 0.33], ['Hard', 0.4]];   // under half a step, so a late note stays nearest its own step
let swingAmount = 0.33;

// Every second step gets pushed late, measured from the step itself so pressing it twice changes nothing more.
function swing(step: number, notes: Note[]) {
  pick(notes.filter(n => Math.round(n.start / step) % 2 === 1));
  changePicked(n => ({ start: Math.round(n.start / step) * step + swingAmount * step }));
}

export function swingControl(step: number, notes: Note[]) {
  const amount = el('select', { title: 'How late the off-beat notes land' },
    ...SWINGS.map(([label, v]) => el('option', { textContent: label, value: String(v) })));
  amount.value = String(swingAmount);
  amount.onchange = () => { swingAmount = Number(amount.value); };
  return el('span', { className: 'row' }, amount,
    button('Swing', () => swing(step, notes), { title: 'Push every second grid step late' }));
}

// Runs a MIDI tool on the selection, or on the whole clip if nothing is picked.
// With several clips selected it runs on every note clip, all of its notes.
export function tool(command: string, args: object = {}) {
  const clip = selectedClip()!;
  if (view.clipIds.size > 1)
    send('batch', { commands: pickedClips().filter(p => !p.clip.audio)     // one undo for all of them
      .map(p => ({ command, args: { clip: p.clip.id, indices: [], ...args } })) });
  else send(command, { clip: clip.id, indices: pickedIndices(clip), ...args });
  view.picked.clear();    // the notes moved, the old picks mean nothing now
}
