import { clipActions, editingNotes } from './actions';
import { send } from './bridge';
import { chordKey } from './chords';
import { changePicked, copyPicked, duplicatePicked, paste, pickAll } from './notes';
import { seek } from './playhead';
import { clipTrack, isDrums, redraw, selectedClip, view } from './view';

// keys that only mean something while the note editor is open
function noteShortcut(key: string, ctrl: boolean, shift: boolean) {
  if (view.panel !== 'roll' || !selectedClip() || isDrums(clipTrack())) return undefined;
  const octave = shift ? 12 : 1;

  if (ctrl && key === 'a') return pickAll;
  if (ctrl && key === 'v') return paste;
  if (!editingNotes()) return undefined;
  if (ctrl && key === 'c') return copyPicked;
  if (ctrl && key === 'x') return () => { copyPicked(); clipActions.remove(); };
  if (ctrl && key === 'd') return duplicatePicked;
  if (key === 'escape') return () => { view.picked.clear(); redraw(); };
  if (key === 'arrowup') return () => changePicked(n => ({ pitch: n.pitch + octave }));
  if (key === 'arrowdown') return () => changePicked(n => ({ pitch: n.pitch - octave }));
  if (key === 'arrowleft') return () => changePicked(n => ({ start: n.start - view.snapSize }));
  if (key === 'arrowright') return () => changePicked(n => ({ start: n.start + view.snapSize }));
  return undefined;
}

function songShortcut(key: string, ctrl: boolean) {
  const bar = view.song.beatsPerBar;
  if (key === ' ') return () => send(view.playing ? 'stop' : 'play');
  if (key === 'delete' || key === 'backspace') return clipActions.remove;
  if (key === 'home') return () => seek(0);
  if (key === 'arrowleft') return () => seek((Math.ceil(view.beat / bar - 0.001) - 1) * bar);
  if (key === 'arrowright') return () => seek((Math.floor(view.beat / bar + 0.001) + 1) * bar);
  if (ctrl && key === 'z') return () => send('undo');
  if (ctrl && key === 'y') return () => send('redo');
  if (ctrl && key === 's') return () => send('save');
  if (ctrl && key === 'd') return clipActions.duplicate;
  if (!ctrl && key === 's') return clipActions.split;
  return undefined;
}

export function onKey(e: KeyboardEvent) {
  if ((e.target as HTMLElement).matches('input:not([type=range]), select')) return;
  const ctrl = e.ctrlKey || e.metaKey;
  const key = e.key.toLowerCase();

  if (!ctrl && chordKey(key)) { e.preventDefault(); return; }

  const run = noteShortcut(key, ctrl, e.shiftKey) ?? songShortcut(key, ctrl);
  if (run) { e.preventDefault(); run(); }
}
