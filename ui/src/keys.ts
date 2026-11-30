// The key (C major, A minor...) shared by the chord pads and "snap to key".
import { el } from './dom';
import { NAMES } from './theory';
import { redraw, view } from './view';

export function keyPicker() {
  const root = el('select', { title: 'Key' }, ...NAMES.map((n, i) => el('option', { textContent: n, value: String(i) })));
  const scale = el('select', { title: 'Scale' },
    el('option', { textContent: 'major', value: '' }), el('option', { textContent: 'minor', value: 'minor' }));
  root.value = String(view.keyRoot);
  scale.value = view.minor ? 'minor' : '';
  root.onchange = () => { view.keyRoot = Number(root.value); redraw(); };
  scale.onchange = () => { view.minor = scale.value === 'minor'; redraw(); };
  return el('span', { className: 'key-picker' }, root, scale);
}
