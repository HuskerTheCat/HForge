// What you see while recording: the count-in numbers, then a red block growing along the track
// with the microphone's loudness drawn inside it.
import { el } from './dom';
import { view } from './view';

const FLOOR = -60;      // dB at the bottom of the block

// 4, 3, 2, 1 over the timeline until the take starts, one number per beat at the song's tempo
function drawCountIn() {
  let node = document.getElementById('count-in');
  const left = view.recordFrom - view.beat;

  if (!view.recording || left <= 0.001) { node?.remove(); return; }

  if (!node) {
    node = el('div', { id: 'count-in' });
    document.body.append(node);
  }
  node.textContent = String(Math.min(view.song.beatsPerBar, Math.ceil(left)));
}

function drawTake() {
  const lane = document.querySelector<HTMLElement>(`.lane[data-track="${view.recording}"]`);
  if (!lane || view.beat <= view.recordFrom) return;

  let block = lane.querySelector<HTMLElement>('.take');
  if (!block) {
    block = el('div', { className: 'take' }, el('canvas'), el('span', { textContent: 'Recording…' }));
    lane.append(block);
  }

  const width = Math.ceil((view.beat - view.recordFrom) * view.pxPerBeat);
  const canvas = block.querySelector('canvas')!;
  block.style.left = `${view.recordFrom * view.pxPerBeat}px`;
  block.style.width = `${width}px`;
  canvas.width = width;
  canvas.height = lane.clientHeight;

  const paint = canvas.getContext('2d')!;
  paint.fillStyle = '#ffffffcc';
  for (const { beat, level } of view.take) {
    const height = Math.max(1, Math.min(1, (level - FLOOR) / -FLOOR) * canvas.height * 0.9);
    paint.fillRect((beat - view.recordFrom) * view.pxPerBeat, (canvas.height - height) / 2, 2, height);
  }
}

// called with every transport update
export function drawRecording(micLevel: number) {
  if (view.recording && view.beat > view.recordFrom) view.take.push({ beat: view.beat, level: micLevel });
  drawCountIn();
  if (view.recording) drawTake();
}

// the take starts where the playhead is, so the count-in plays just before it
export function startTake() {
  view.recordFrom = view.beat;
  view.take = [];
}
