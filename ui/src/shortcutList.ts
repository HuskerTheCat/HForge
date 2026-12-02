// The list of every keyboard shortcut, opened from the Edit menu or with the ? key.
// Click a key to give that shortcut new keys.
import { ACTIONS, comboOf, isChanged, keyOf, setKey, showCombo } from './bindings';
import { button, el } from './dom';

// the ones that are not a single key press, so they can't be changed
const FIXED: [string, string][] = [
  ['Shift+click, Shift+drag', 'Add to the selection, box select'],
  ['Double-click the ruler', 'Add a section marker (drag to move, double-click to rename)'],
  ['Q W E R A S D F', 'Play chords (Chords tab open)'],
  ['A W S E D F T G Y H U J K O L P ;', 'Play notes like a piano (Instrument tab open)'], ['Z / X', 'Octave down / up for the piano keys'],
  ['Wheel / Shift+wheel', 'Move along the song / scroll the tracks'], ['Ctrl+wheel', 'Zoom'],
];

const HINT = 'Click a key to change it, then press the new keys. Esc cancels.';
const MODIFIERS = ['control', 'shift', 'alt', 'meta'];

// click outside the list to close it
export function showShortcuts() {
  document.querySelector('.cover')?.remove();
  let message = HINT;
  let waiting = '';
  let stopListening = () => {};

  const close = () => { stopListening(); cover.remove(); };

  // the next key press becomes the new key for this shortcut
  function listenFor(action: typeof ACTIONS[number]) {
    stopListening();
    waiting = action.id;
    const onKey = (e: KeyboardEvent) => {
      e.preventDefault();
      e.stopImmediatePropagation();
      if (MODIFIERS.includes(e.key.toLowerCase())) return;
      stopListening();
      message = HINT;
      if (e.key !== 'Escape') {
        const combo = comboOf(e);
        const other = ACTIONS.find(a => a.id !== action.id && keyOf(a) === combo);
        if (other) message = `${showCombo(combo)} is already used for "${other.label}". Change that one first.`;
        else setKey(action, combo);
      }
      draw();
    };
    window.addEventListener('keydown', onKey, true);
    stopListening = () => { window.removeEventListener('keydown', onKey, true); waiting = ''; stopListening = () => {}; };
    draw();
  }

  function row(action: typeof ACTIONS[number]) {
    const keys = button(waiting === action.id ? 'Press the new keys' : showCombo(keyOf(action)), () => listenFor(action),
      { className: waiting === action.id ? 'keycap waiting' : 'keycap' });
    const reset = isChanged(action)
      ? button('Reset', () => {
        stopListening();
        // its old keys may have been given to another shortcut since
        const other = ACTIONS.find(a => a.id !== action.id && keyOf(a) === action.key);
        message = other ? `${showCombo(action.key)} is now used for "${other.label}". Change that one first.` : HINT;
        if (!other) setKey(action, action.key);
        draw();
      }, { className: 'reset', title: `Back to ${showCombo(action.key)}` })
      : '';
    return [keys, el('span', {}, action.label, reset)];
  }

  function draw() {
    box.replaceChildren(el('h3', { textContent: 'Keyboard shortcuts' }), el('p', { className: 'hint', textContent: message }),
      ...ACTIONS.flatMap(row),
      ...FIXED.flatMap(([keys, what]) => [el('kbd', { textContent: keys }), el('span', { textContent: what })]));
  }

  const box = el('div', { className: 'shortcuts' });
  const cover = el('div', { className: 'cover', onclick: (e: Event) => { if (e.target === cover) close(); } }, box);
  draw();
  document.body.append(cover);
}
