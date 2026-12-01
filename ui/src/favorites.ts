// Starred sounds and effects. The ids never overlap (sounds and effect types have different names),
// so one list does for both. Kept in the web view's own storage, which sticks between runs.
import { el } from './dom';
import { redraw } from './view';

const KEY = 'hforge.favorites';

function load(): string[] {
  const saved = localStorage.getItem(KEY);
  return saved ? JSON.parse(saved) : [];
}

export function isFavorite(id: string) {
  return load().includes(id);
}

// the little star on a sound or effect
export function star(id: string) {
  const on = isFavorite(id);
  return el('span', {
    className: on ? 'star on' : 'star',
    textContent: on ? '★' : '☆',
    title: on ? 'Remove from favorites' : 'Add to favorites',
    onclick: (e: Event) => {
      e.stopPropagation();
      const rest = load().filter(f => f !== id);
      localStorage.setItem(KEY, JSON.stringify(on ? rest : [...rest, id]));
      redraw();
    },
  });
}
