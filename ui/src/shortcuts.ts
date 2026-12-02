import { clipActions, editingNotes, lastCopy, notesCopied } from './actions';
import { send } from './bridge';
import { actionFor, comboOf } from './bindings';
import { chordKey } from './chords';
import { pianoKey } from './pianoKeys';
import { changePicked, copyPicked, duplicatePicked, paste, pickAll } from './notes';
import { seek, stop } from './playhead';
import { showShortcuts } from './shortcutList';
import { clipTrack, isDrums, nextBar, prevBar, redraw, selectedClip, view } from './view';

// keys that only mean something while the note editor is open
function noteShortcut(id: string | undefined) {
  if (view.panel !== 'roll' || !selectedClip() || isDrums(clipTrack())) return undefined;

  if (id === 'selectAll') return pickAll;
  if (id === 'paste' && lastCopy === 'notes') return paste;
  if (!editingNotes()) return undefined;
  if (id === 'copy') return () => { copyPicked(); notesCopied(); };
  if (id === 'cut') return () => { copyPicked(); notesCopied(); clipActions.remove(); };
  if (id === 'duplicate') return duplicatePicked;
  if (id === 'deselect') return () => { view.picked.clear(); redraw(); };
  if (id === 'up') return () => changePicked(n => ({ pitch: n.pitch + 1 }));
  if (id === 'down') return () => changePicked(n => ({ pitch: n.pitch - 1 }));
  if (id === 'octaveUp') return () => changePicked(n => ({ pitch: n.pitch + 12 }));
  if (id === 'octaveDown') return () => changePicked(n => ({ pitch: n.pitch - 12 }));
  if (id === 'left') return () => changePicked(n => ({ start: n.start - view.snapSize }));
  if (id === 'right') return () => changePicked(n => ({ start: n.start + view.snapSize }));
  return undefined;
}

function songShortcut(id: string | undefined) {
  if (id === 'play') return () => view.playing ? stop() : send('play');
  if (id === 'help') return showShortcuts;
  if (id === 'delete' || id === 'deleteAlt') return clipActions.remove;
  if (id === 'start') return () => seek(0);
  if (id === 'left') return () => seek(prevBar(view.beat));
  if (id === 'right') return () => seek(nextBar(view.beat));
  if (id === 'undo') return () => send('undo');
  if (id === 'redo' || id === 'redoAlt') return () => send('redo');
  if (id === 'deselect' && view.panel !== 'roll') return () => { clipActions.deselect(); redraw(); };
  if (id === 'cut') return clipActions.cut;
  if (id === 'save') return () => send('save');
  if (id === 'selectAll') return () => { clipActions.selectAll(); redraw(); };
  if (id === 'duplicate') return clipActions.duplicate;
  if (id === 'copy') return clipActions.copy;
  if (id === 'paste') return clipActions.paste;
  if (id === 'split') return clipActions.split;
  if (id === 'join') return clipActions.join;
  return undefined;
}

export function onKey(e: KeyboardEvent) {
  // a box is open over the screen: Esc closes it, and keys don't reach the song behind it
  const cover = document.querySelector<HTMLElement>('.cover');
  if (cover) { if (e.key === 'Escape') cover.click(); return; }
  if ((e.target as HTMLElement).matches('input:not([type=range]), select')) return;
  const ctrl = e.ctrlKey || e.metaKey;
  const key = e.key.toLowerCase();
  // arrows on a slider move the slider, not the play line too
  if ((e.target as HTMLElement).matches('input[type=range]') && key.startsWith('arrow')) return;

  if (!ctrl && chordKey(key, e.repeat)) { e.preventDefault(); return; }
  if (!ctrl && pianoKey(key, e.repeat)) { e.preventDefault(); return; }

  // Delete or Backspace with a track header focused removes that track (Ctrl+Z brings it back)
  const header = (e.target as HTMLElement).closest<HTMLElement>('.track-header');
  if (header && header === e.target && !ctrl && (key === 'delete' || key === 'backspace')) {
    e.preventDefault();
    return send('removeTrack', { track: header.dataset.track });
  }

  const id = actionFor(comboOf(e))?.id;
  const run = noteShortcut(id) ?? songShortcut(id);
  if (run) { e.preventDefault(); run(); }
}
