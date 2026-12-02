// The keys for every shortcut you can change. This is the only place they live: the key handler
// asks it which action a key press means, and the shortcuts list draws its rows from it.
// Changes are kept in the web view's own storage, which sticks between runs.

export const ACTIONS = [
  { id: 'play', label: 'Play or stop', key: 'space' },
  { id: 'start', label: 'Back to the start', key: 'home' },
  { id: 'left', label: 'Back a bar (piano roll: nudge picked notes earlier)', key: 'arrowleft' },
  { id: 'right', label: 'Forward a bar (piano roll: nudge picked notes later)', key: 'arrowright' },
  { id: 'up', label: 'Piano roll: move picked notes up', key: 'arrowup' },
  { id: 'down', label: 'Piano roll: move picked notes down', key: 'arrowdown' },
  { id: 'octaveUp', label: 'Piano roll: move picked notes up an octave', key: 'shift+arrowup' },
  { id: 'octaveDown', label: 'Piano roll: move picked notes down an octave', key: 'shift+arrowdown' },
  { id: 'undo', label: 'Undo', key: 'ctrl+z' },
  { id: 'redo', label: 'Redo', key: 'ctrl+y' },
  { id: 'redoAlt', label: 'Redo (second key)', key: 'ctrl+shift+z' },
  { id: 'save', label: 'Save', key: 'ctrl+s' },
  { id: 'cut', label: 'Cut clips (or notes in the piano roll)', key: 'ctrl+x' },
  { id: 'copy', label: 'Copy clips (or notes in the piano roll)', key: 'ctrl+c' },
  { id: 'paste', label: 'Paste clips (or notes in the piano roll)', key: 'ctrl+v' },
  { id: 'duplicate', label: 'Duplicate', key: 'ctrl+d' },
  { id: 'selectAll', label: 'Select all clips (or notes)', key: 'ctrl+a' },
  { id: 'split', label: 'Split the clip at the play line', key: 's' },
  { id: 'join', label: 'Join the picked clips', key: 'j' },
  { id: 'delete', label: 'Delete', key: 'delete' },
  { id: 'deleteAlt', label: 'Delete (second key)', key: 'backspace' },
  { id: 'deselect', label: 'Deselect', key: 'escape' },
  { id: 'help', label: 'Show the shortcuts list', key: '?' },
] as const;

type Action = typeof ACTIONS[number];

const STORAGE_KEY = 'hforge.shortcuts';

function changed(): Record<string, string> {
  const saved = localStorage.getItem(STORAGE_KEY);
  return saved ? JSON.parse(saved) : {};
}

export function keyOf(action: Action) {
  return changed()[action.id] ?? action.key;
}

export function isChanged(action: Action) {
  return keyOf(action) !== action.key;
}

// the key press as text, like "ctrl+shift+z". Shift only counts for letters and named keys,
// because "?" already means shift was held.
export function comboOf(e: KeyboardEvent) {
  const key = e.key === ' ' ? 'space' : e.key.toLowerCase();
  const typed = key.length === 1 && key === key.toUpperCase();
  return [
    (e.ctrlKey || e.metaKey) && 'ctrl', e.altKey && 'alt', e.shiftKey && !typed && 'shift', key,
  ].filter(Boolean).join('+');
}

export function actionFor(combo: string) {
  return ACTIONS.find(a => keyOf(a) === combo);
}

export function setKey(action: Action, combo: string) {
  const all = changed();
  if (combo === action.key) delete all[action.id]; else all[action.id] = combo;
  localStorage.setItem(STORAGE_KEY, JSON.stringify(all));
}

const NAMES: Record<string, string> = {
  arrowleft: '←', arrowright: '→', arrowup: '↑', arrowdown: '↓', escape: 'Esc', delete: 'Del',
};

// "ctrl+shift+z" -> "Ctrl+Shift+Z"
export function showCombo(combo: string) {
  return combo.split('+').map(p => NAMES[p] ?? p[0].toUpperCase() + p.slice(1)).join('+');
}
