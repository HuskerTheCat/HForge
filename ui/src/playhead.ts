// Moving the playhead, and drawing it wherever it shows up.
import { send } from './bridge';
import { drag } from './dom';
import { snapped, selectedClip, view } from './view';

export const HEADER_WIDTH = 260;

export function seek(beat: number) {
  view.beat = Math.max(0, beat);
  send('seek', { beat: view.beat });
  drawPlayhead();
}

// Stops the song, and finishes the take if one is being recorded.
export const stop = () => send(view.recording ? 'stopRecording' : 'stop');

// Press anywhere on a ruler and drag to move the playhead around.
export function scrub(node: HTMLElement, beatAt: (x: number) => number) {
  node.onpointerdown = e => {
    if (e.button !== 0) return;
    const left = node.getBoundingClientRect().left;
    const go = (x: number) => seek(snapped(beatAt(x - left), view.snapSize));
    go(e.clientX);
    drag(e, dx => go(e.clientX + dx), () => {});
  };
}

// Where the playhead is inside a clip's notes, or -1 when it's outside the clip.
export function beatInClip() {
  const clip = selectedClip();
  if (!clip || view.beat < clip.start || view.beat >= clip.start + clip.length) return -1;
  const at = view.beat - clip.start + clip.offset;
  return clip.loop ? at % clip.loop : at;
}

export function drawPlayhead() {
  const head = document.getElementById('playhead');
  if (head) {
    head.style.left = `${HEADER_WIDTH + view.beat * view.pxPerBeat}px`;
    head.style.height = `${document.getElementById('timeline')!.scrollHeight}px`;
  }
  const rulerHead = document.getElementById('ruler-head');
  if (rulerHead) rulerHead.style.left = `${view.beat * view.pxPerBeat}px`;
  const rollHead = document.getElementById('roll-playhead');
  if (rollHead) {
    const { px, lead, origin, length } = rollHead.dataset;
    let at = beatInClip(), from = Number(lead ?? 0);
    // with layers the roll reaches past the clip, there the line follows the song
    if (at < 0 && origin && view.beat >= Number(origin) && view.beat < Number(origin) + Number(length))
      [at, from] = [view.beat - Number(origin), 0];
    rollHead.hidden = at < 0;
    rollHead.style.left = `${from + at * Number(px)}px`;
  }
  document.getElementById('play')?.classList.toggle('on', view.playing);
}

// Keeps the playhead on screen while the song plays.
export function follow() {
  const box = document.getElementById('timeline');
  if (!box || !view.playing) return;
  const x = view.beat * view.pxPerBeat;
  const width = box.clientWidth - HEADER_WIDTH;
  if (x < box.scrollLeft || x > box.scrollLeft + width - 20) box.scrollLeft = Math.max(0, x - 40);
}
