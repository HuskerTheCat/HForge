// Things you can do from both a menu and the keyboard.
import { send } from './bridge';
import { deletePicked } from './notes';
import { clipTrack, isDrums, selectedClip, view } from './view';

// true when the note editor has notes picked, so keys should act on those
export const editingNotes = () =>
  view.panel === 'roll' && !!selectedClip() && !isDrums(clipTrack()) && view.picked.size > 0;

export const clipActions = {
  split() {
    if (selectedClip()) send('splitClip', { clip: view.clipId, beat: view.snap ? Math.round(view.beat) : view.beat });
  },
  duplicate() {
    if (selectedClip()) send('duplicateClip', { clip: view.clipId });
  },
  remove() {
    if (!selectedClip()) return;
    if (editingNotes()) deletePicked();
    else if (view.panel !== 'roll') send('removeClip', { clip: view.clipId });
  },
};
