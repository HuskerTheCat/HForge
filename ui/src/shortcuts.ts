import { clipActions, editingNotes, lastCopy, notesCopied } from './actions';
import { send } from './bridge';
import { chordKey } from './chords';
import { pianoKey } from './pianoKeys';
import { changePicked, copyPicked, duplicatePicked, paste, pickAll } from './notes';
import { seek, stop } from './playhead';
import { showShortcuts } from './shortcutList';
import { clipTrack, isDrums, redraw, selectedClip, view } from './view';

// keys that only mean something while the note editor is open
function noteShortcut(key: string, ctrl: boolean, shift: boolean) {
  if (view.panel !== 'roll' || !selectedClip() || isDrums(clipTrack())) return undefined;
  const octave = shift ? 12 : 1;

  if (ctrl && key === 'a') return pickAll;
  if (ctrl && key === 'v' && lastCopy === 'notes') return paste;
  if (!editingNotes()) return undefined;
  if (ctrl && key === 'c') return () => { copyPicked(); notesCopied(); };
  if (ctrl && key === 'x') return () => { copyPicked(); notesCopied(); clipActions.remove(); };
  if (ctrl && key === 'd') return duplicatePicked;
  if (key === 'escape') return () => { view.picked.clear(); redraw(); };
  if (key === 'arrowup') return () => changePicked(n => ({ pitch: n.pitch + octave }));
  if (key === 'arrowdown') return () => changePicked(n => ({ pitch: n.pitch - octave }));
  if (key === 'arrowleft') return () => changePicked(n => ({ start: n.start - view.snapSize }));
  if (key === 'arrowright') return () => changePicked(n => ({ start: n.start + view.snapSize }));
  return undefined;
}

function songShortcut(key: string, ctrl: boolean, shift: boolean) {
  const bar = view.song.beatsPerBar;
  if (key === ' ') return () => view.playing ? stop() : send('play');
  if (key === '?') return showShortcuts;
  if (key === 'delete' || key === 'backspace') return clipActions.remove;
  if (key === 'home') return () => seek(0);
  if (key === 'arrowleft') return () => seek((Math.ceil(view.beat / bar - 0.001) - 1) * bar);
  if (key === 'arrowright') return () => seek((Math.floor(view.beat / bar + 0.001) + 1) * bar);
  if (ctrl && shift && key === 'z') return () => send('redo');
  if (ctrl && key === 'z') return () => send('undo');
  if (ctrl && key === 'y') return () => send('redo');
  if (key === 'escape' && view.panel !== 'roll') return () => { clipActions.deselect(); redraw(); };
  if (ctrl && key === 'x') return clipActions.cut;
  if (ctrl && key === 's') return () => send('save');
  if (ctrl && key === 'a') return () => { clipActions.selectAll(); redraw(); };
  if (ctrl && key === 'd') return clipActions.duplicate;
  if (ctrl && key === 'c') return clipActions.copy;
  if (ctrl && key === 'v') return clipActions.paste;
  if (!ctrl && key === 's') return clipActions.split;
  if (!ctrl && key === 'j') return clipActions.join;
  return undefined;
}

export function onKey(e: KeyboardEvent) {
  if ((e.target as HTMLElement).matches('input:not([type=range]), select')) return;
  const ctrl = e.ctrlKey || e.metaKey;
  const key = e.key.toLowerCase();
  // arrows on a slider move the slider, not the play line too
  if ((e.target as HTMLElement).matches('input[type=range]') && key.startsWith('arrow')) return;

  if (!ctrl && chordKey(key)) { e.preventDefault(); return; }
  if (!ctrl && !e.repeat && pianoKey(key)) { e.preventDefault(); return; }

  // Delete or Backspace with a track header focused removes that track (Ctrl+Z brings it back)
  const header = (e.target as HTMLElement).closest<HTMLElement>('.track-header');
  if (header && header === e.target && !ctrl && (key === 'delete' || key === 'backspace')) {
    e.preventDefault();
    return send('removeTrack', { track: header.dataset.track });
  }

  const run = noteShortcut(key, ctrl, e.shiftKey) ?? songShortcut(key, ctrl, e.shiftKey);
  if (run) { e.preventDefault(); run(); }
}
