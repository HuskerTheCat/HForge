
// Things you can do from both a menu and the keyboard.
import { send } from './bridge';
import { deletePicked } from './notes';
import { clipTrack, isDrums, pickedClips, selectClip, selectedClip, view } from './view';

// true when the note editor has notes picked, so keys should act on those
export const editingNotes = () =>
  view.panel === 'roll' && !!selectedClip() && !isDrums(clipTrack()) && view.picked.size > 0;

// where the next copies will land, so they get picked and the next Ctrl+D goes after them
let pickClipsAt: { track: string; start: number }[] = [];
let copiedClips: string[] = [];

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
  split() {
    if (selectedClip()) send('splitClip', { clip: view.clipId, beat: view.snap ? Math.round(view.beat) : view.beat });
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
  copy() {
    if (view.clipIds.size) copiedClips = [...view.clipIds];
  },
  // the copied clips keep their spacing and land at the play line. Clips from one track go to the
  // picked track, clips from several tracks go back to their own tracks so notes don't end up on the wrong sound
  paste() {
    const copied = view.song.tracks.flatMap((track, index) =>
      track.clips.filter(c => copiedClips.includes(c.id)).map(clip => ({ clip, index })));
    const picked = view.song.tracks.findIndex(t => t.id === view.trackId);
    if (!copied.length || picked < 0) return;

    const first = Math.min(...copied.map(c => c.clip.start));
    const top = Math.min(...copied.map(c => c.index)), bottom = Math.max(...copied.map(c => c.index));
    const down = top === bottom ? picked - top : 0;
    const at = view.snap ? Math.round(view.beat) : view.beat;

    pasteAll(copied.map(c => ({ clip: c.clip.id, track: view.song.tracks[c.index + down].id, start: at + c.clip.start - first })));
  },
  selectAll() {
    const all = view.song.tracks.flatMap(t => t.clips);
    if (!all.length) return;
    selectClip(all[0].id);
    for (const clip of all) view.clipIds.add(clip.id);
  },
  remove() {
    if (!selectedClip()) return;
    if (editingNotes()) deletePicked();
    else if (view.panel !== 'roll') send('removeClips', { clips: [...view.clipIds].map(clip => ({ clip })) });
  },
};
