// The list of every keyboard shortcut, opened from the Edit menu or with the ? key.
import { el } from './dom';

const SHORTCUTS: [string, string][] = [
  ['Space', 'Play or stop'], ['Home', 'Back to the start'], ['← →', 'Back or forward a bar'],
  ['Ctrl+Z / Ctrl+Y', 'Undo / redo (Ctrl+Shift+Z redoes too)'], ['Ctrl+S', 'Save'],
  ['Ctrl+X / C / V', 'Cut, copy, paste clips (or notes in the piano roll)'], ['Ctrl+D', 'Duplicate'],
  ['Ctrl+A', 'Select all clips (or notes)'], ['Shift+click, Shift+drag', 'Add to the selection, box select'],
  ['S', 'Split the clip at the play line'], ['J', 'Join the picked clips'], ['Del', 'Delete'], ['Esc', 'Deselect'],
  ['Double-click the ruler', 'Add a section marker (drag to move, double-click to rename)'],
  ['↑ ↓ (Shift for octaves)', 'Move picked notes up or down'], ['← → (piano roll)', 'Nudge picked notes by one grid step'],
  ['Q W E R A S D F', 'Play chords (Chords tab open)'],
  ['A W S E D F T G Y H U J K O L P ;', 'Play notes like a piano (Instrument tab open)'], ['Z / X', 'Octave down / up for the piano keys'],
  ['Wheel / Shift+wheel', 'Move along the song / scroll the tracks'], ['Ctrl+wheel', 'Zoom'],
  ['?', 'Show this list'],
];

// click anywhere to close it
export function showShortcuts() {
  document.querySelector('.cover')?.remove();
  const box = el('div', { className: 'shortcuts' }, el('h3', { textContent: 'Keyboard shortcuts' }),
    ...SHORTCUTS.flatMap(([keys, what]) => [el('kbd', { textContent: keys }), el('span', { textContent: what })]));
  const cover = el('div', { className: 'cover', onclick: () => cover.remove() }, box);
  document.body.append(cover);
}
