// The level meters. The engine sends how loud each track and the master got, in dB, about 30 times a second.
import { el } from './dom';
import type { Levels } from './types';

const FLOOR = -60;          // dB at the empty end of a meter
const FALL = 3;             // percent a bar can drop per update, so it eases down
const CLIP_HOLD = 1500;     // ms the red outline stays after a clip

const shown = new Map<string, number>();        // percent each meter is showing
const clipUntil = new Map<string, number>();    // when each meter's red outline goes out

// key is a track id, or "master"
export function meter(key: string) {
  const node = el('div', { className: 'meter' }, el('i'));
  node.dataset.key = key;
  return node;
}

function draw(node: HTMLElement, dB: number, now: number) {
  const tall = node.classList.contains('tall');
  const key = node.dataset.key! + (tall ? ' tall' : '');      // a track's two meters ease down on their own
  const target = Math.max(0, Math.min(100, (dB - FLOOR) / -FLOOR * 100));
  const percent = Math.max(target, (shown.get(key) ?? 0) - FALL);
  shown.set(key, percent);
  if (dB >= 0) clipUntil.set(key, now + CLIP_HOLD);

  const hidden = 100 - percent;       // the unlit part, from the right on a bar and from the top on a tall meter
  (node.firstElementChild as HTMLElement).style.clipPath =
    tall ? `inset(${hidden}% 0 0 0)` : `inset(0 ${hidden}% 0 0)`;
  node.classList.toggle('clip', now < (clipUntil.get(key) ?? 0));
}

export function drawMeters(levels: Levels) {
  const now = performance.now();
  const dB = new Map(levels.tracks.map(t => [t.id, t.level]));
  dB.set('master', levels.master);

  for (const node of document.querySelectorAll<HTMLElement>('.meter'))
    draw(node, dB.get(node.dataset.key!) ?? -100, now);
}
