
// Things you can do from both a menu and the keyboard.
import { send } from './bridge';
import { deletePicked } from './notes';
import { clipTrack, isDrums, pickedClips, selectClip, selectedClip, snapToGrid, view } from './view';

// true when the note editor has notes picked, so keys should act on those
export const editingNotes = () =>
  view.panel === 'roll' && !!selectedClip() && !isDrums(clipTrack()) && view.picked.size > 0;

// where the next copies will land, so they get picked and the next Ctrl+D goes after them
let pickClipsAt: { track: string; start: number }[] = [];
// what Ctrl+C or Ctrl+X took, in the order the engine keeps them: the track row and start of each
let copiedClips: { index: number; start: number }[] = [];

// Ctrl+V pastes whatever got copied last, notes or clips
export let lastCopy: 'notes' | 'clips' = 'notes';
export function notesCopied() { lastCopy = 'notes'; }

export function pickPendingClips() {
  if (!pickClipsAt.length) return;
  const landed = pickClipsAt;
  pickClipsAt = [];
  const copies = landed.flatMap(({ track, start }) =>
    view.song.tracks.find(t => t.id === track)?.clips.filter(c => Math.abs(c.start - start) < 0.001) ?? []);
  if (!copies.length) return;
  selectClip(copies[0].id);
  for (const copy of copies) view.clipIds.add(copy.id);
}

function pasteAll(clips: { clip: string; track: string; start: number }[]) {
  pickClipsAt = clips.map(({ track, start }) => ({ track, start }));
  send('pasteClips', { clips });
}

export const clipActions = {
  // a new empty clip, picked once it shows up
  add(track: string, start: number, length: number) {
    pickClipsAt = [{ track, start }];
    send('addClip', { track, start, length });
  },
  split() {
    if (selectedClip()) send('splitClip', { clip: view.clipId, beat: snapToGrid(view.beat) });
  },
  // glues the picked note clips on one track into the first of them, the engine says if it can't
  join() {
    const picked = pickedClips();
    if (!picked.length) return;
    selectClip(picked[0].clip.id);
    send('joinClips', { clips: picked.map(p => ({ clip: p.clip.id })) });
  },
  // the whole selection goes right after itself, keeping the gaps between clips
  duplicate() {
    const picked = pickedClips();
    if (!picked.length) return;
    const span = Math.max(...picked.map(p => p.clip.start + p.clip.length)) - Math.min(...picked.map(p => p.clip.start));
    pasteAll(picked.map(p => ({ clip: p.clip.id, track: p.track.id, start: p.clip.start + span })));
  },
  // the loop button: copies go after everything on their tracks, so pressing it again never stacks them
  duplicateToEnd() {
    const picked = pickedClips();
    if (!picked.length) return;
    const end = Math.max(...picked.flatMap(p => p.track.clips.map(c => c.start + c.length)));
    const first = Math.min(...picked.map(p => p.clip.start));
    pasteAll(picked.map(p => ({ clip: p.clip.id, track: p.track.id, start: end + p.clip.start - first })));
  },
  // the engine keeps a copy, so pasting still works after the clips are deleted
  copy() {
    const picked = pickedClips();
    if (!picked.length) return;
    copiedClips = picked.map(p => ({ index: p.index, start: p.clip.start }));
    lastCopy = 'clips';
    send('copyClips', { clips: picked.map(p => ({ clip: p.clip.id })) });
  },
  cut() {
    clipActions.copy();
    clipActions.removeClips();
  },
  // the copied clips keep their spacing and land at the play line. Clips from one track go to the
  // picked track, clips from several tracks go back to their own tracks so notes don't end up on the wrong sound
  paste() {
    const picked = view.song.tracks.findIndex(t => t.id === view.trackId);
    if (!copiedClips.length || picked < 0) return;

    const first = Math.min(...copiedClips.map(c => c.start));
    const top = Math.min(...copiedClips.map(c => c.index)), bottom = Math.max(...copiedClips.map(c => c.index));
    const down = top === bottom ? picked - top : 0;
    const at = snapToGrid(view.beat);

    // a track row that's gone sends no id, and the engine says so
    const clips = copiedClips.map(c => ({ track: view.song.tracks[c.index + down]?.id ?? '', start: at + c.start - first }));
    pickClipsAt = clips;
    send('pasteCopied', { clips });
  },
  deselect() {
    view.clipIds.clear();
    view.clipId = '';
  },
  selectAll() {
    const all = view.song.tracks.flatMap(t => t.clips);
    if (!all.length) return;
    selectClip(all[0].id);
    for (const clip of all) view.clipIds.add(clip.id);
  },
  // Del: the picked notes while editing them, otherwise the picked clips. With the piano roll showing
  // and no notes picked it does nothing, so a stray Del doesn't throw away the clip being edited.
  remove() {
    if (editingNotes()) return deletePicked();
    if (view.panel === 'roll' && selectedClip() && !clipTrack()?.audio) return;     // an audio clip's panel shows effects
    clipActions.removeClips();
  },
  removeClips() {
    const picked = pickedClips();
    if (picked.length) send('removeClips', { clips: picked.map(p => ({ clip: p.clip.id })) });
  },
};
