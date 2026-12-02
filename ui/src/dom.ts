type Props = Record<string, unknown> & { style?: string };

export function el<K extends keyof HTMLElementTagNameMap>(
  tag: K, props: Props = {}, ...children: (Node | string)[]
): HTMLElementTagNameMap[K] {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(props)) {
    if (key === 'style') node.style.cssText = value as string;
    else (node as any)[key] = value;
  }
  node.append(...children);
  return node;
}

export function button(label: string, onclick: (e: MouseEvent) => void, props: Props = {}) {
  return el('button', { textContent: label, onclick, ...props });
}

// A right-click menu at the mouse. Picking something, clicking anywhere else or Esc closes it.
export function contextMenu(at: MouseEvent, items: [string, () => void][]) {
  at.preventDefault();
  document.querySelector('.context-menu')?.remove();
  const close = () => {
    list.remove();
    window.removeEventListener('pointerdown', outside, true);
    window.removeEventListener('keydown', escape, true);
  };
  const outside = (e: PointerEvent) => { if (!list.contains(e.target as Node)) close(); };
  const escape = (e: KeyboardEvent) => { if (e.key === 'Escape') close(); };
  const list = el('div', { className: 'menu-items context-menu', style: `left:${at.clientX}px;top:${at.clientY}px` },
    ...items.map(([text, run]) => button(text, () => { close(); run(); })));

  window.addEventListener('pointerdown', outside, true);
  window.addEventListener('keydown', escape, true);
  document.body.append(list);

  // keep it on screen near the edges
  const box = list.getBoundingClientRect();
  if (box.right > innerWidth) list.style.left = `${innerWidth - box.width - 4}px`;
  if (box.bottom > innerHeight) list.style.top = `${innerHeight - box.height - 4}px`;
}

export function slider(min: number, max: number, step: number, value: number, title: string,
                       commit: (v: number) => void) {
  const input = el('input', { type: 'range', min, max, step, title });
  input.value = String(value);
  input.onchange = () => commit(Number(input.value));
  return input;
}

export function iconButton(picture: Node, title: string, onclick: (e: MouseEvent) => void, props: Props = {}) {
  return el('button', { title, ariaLabel: title, onclick, ...props }, picture);
}

// Drag up or down to turn it, double-click to put it back in the middle.
// double-click puts it back to reset, the middle unless said
export function knob(min: number, max: number, value: number, title: string, commit: (v: number) => void,
                     reset = (min + max) / 2) {
  const node = el('div', { className: 'knob', title });
  const turn = (v: number) => { node.style.setProperty('--turn', `${((v - min) / (max - min) - 0.5) * 270}deg`); };
  turn(value);

  node.onpointerdown = e => {
    const at = (dy: number) => Math.max(min, Math.min(max, value - dy * (max - min) / 150));
    drag(e, (_, dy) => turn(at(dy)), (_, dy) => { if (dy) commit(at(dy)); });
  };
  node.ondblclick = () => commit(reset);
  return node;
}

// Follows the mouse until the button is let go.
export function drag(start: PointerEvent, move: (dx: number, dy: number) => void,
                     end: (dx: number, dy: number, e: PointerEvent) => void) {
  start.preventDefault();
  // that also stops the focus moving, so a track header focused earlier would take the Delete meant for a clip
  (document.activeElement as HTMLElement | null)?.blur();
  const onMove = (e: PointerEvent) => move(e.clientX - start.clientX, e.clientY - start.clientY);
  const onUp = (e: PointerEvent) => {
    window.removeEventListener('pointermove', onMove);
    window.removeEventListener('pointerup', onUp);
    end(e.clientX - start.clientX, e.clientY - start.clientY, e);
  };
  window.addEventListener('pointermove', onMove);
  window.addEventListener('pointerup', onUp);
}
