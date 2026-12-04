// The note grid: drawing, picking, moving and resizing notes with the mouse.
import { drag, el } from './dom';
import { ghostNotes, rollSpan } from './layers';
import { addNotes, changePicked, contentLength, hear, minLength, noteKey, pick, pickedNotes, removeNotes } from './notes';
import { drawPlayhead, scrub } from './playhead';
import { rollTools } from './rollTools';
import { NAMES, noteName } from './theory';
import type { Clip, Note } from './types';
import { barNumber, barStart, nextBar, redraw, snapped, view } from './view';

const ROW = 16;
const isBlack = (pitch: number) => NAMES[pitch % 12].includes('#');
const top = (pitch: number) => (127 - pitch) * ROW;
const clamp = (v: number, low: number, high: number) => Math.max(low, Math.min(high, v));

// pixels from the left of the grid to beat 0 of the clip you're editing; more than 0 when a layer starts earlier
let lead = 0;
const noteX = (beat: number) => lead + beat * view.rollZoom;

function place(node: HTMLElement, n: Note) {
  node.style.left = `${noteX(n.start)}px`;
  node.style.width = `${Math.max(3, n.length * view.rollZoom - 1)}px`;
  node.style.top = `${top(n.pitch)}px`;
}

// How the picked notes look part way through a drag, given how far the mouse went.
function dragged(clip: Clip, grabbed: Note, notes: Note[], mode: 'move' | 'left' | 'right', dx: number, dy: number) {
  const beats = dx / view.rollZoom;

  if (mode === 'move') {
    const shift = clamp(snapped(grabbed.start + beats, view.snapSize) - grabbed.start,
      -Math.min(...notes.map(n => n.start)),
      Math.max(0, contentLength(clip) - Math.max(...notes.map(n => n.start + n.length))));    // one already past the end can still go up and down
    const steps = clamp(-Math.round(dy / ROW),
      -Math.min(...notes.map(n => n.pitch)), 127 - Math.max(...notes.map(n => n.pitch)));
    return notes.map(n => ({ ...n, start: n.start + shift, pitch: n.pitch + steps }));
  }

  if (mode === 'right') {
    const end = grabbed.start + grabbed.length;
    const change = snapped(end + beats, view.snapSize) - end;
    return notes.map(n => ({ ...n, length: clamp(n.length + change, minLength(), contentLength(clip) - n.start) }));
  }

  const change = snapped(grabbed.start + beats, view.snapSize) - grabbed.start;
  return notes.map(n => {
    const end = n.start + n.length;
    const start = clamp(n.start + change, 0, end - minLength());
    return { ...n, start, length: end - start };
  });
}

// Erase tool: every note the mouse passes over while held down goes when it's let go.
function eraseSweep(clip: Clip, e: PointerEvent) {
  const hit = new Set<HTMLElement>();
  const touch = (x: number, y: number) => {
    const node = document.elementFromPoint(x, y)?.closest<HTMLElement>('.note');
    if (node) { hit.add(node); node.style.opacity = '0.15'; }
  };
  touch(e.clientX, e.clientY);
  const move = (m: PointerEvent) => touch(m.clientX, m.clientY);
  window.addEventListener('pointermove', move);
  drag(e, () => {}, () => {
    window.removeEventListener('pointermove', move);
    const keys = new Set([...hit].map(node => node.dataset.key));
    removeNotes(clip.notes.flatMap((n, i) => keys.has(noteKey(n)) ? [i] : []));
    view.picked.clear();
  });
}

// Velocity tool: drag a note up for harder, down for softer. Picked notes all change together.
function setVelocity(clip: Clip, note: Note, e: PointerEvent) {
  if (!view.picked.has(noteKey(note))) pick([note]);
  const picked = pickedNotes(clip);
  const change = (dy: number) => Math.round(-dy * 0.6);
  const find = (selector: string, n: Note) => document.querySelector<HTMLElement>(`${selector}[data-key="${noteKey(n)}"]`)!;
  const nodes = picked.map(n => find('.note', n)), bars = picked.map(n => find('.vel-lane i', n));
  drag(e, (_, dy) => picked.forEach((n, i) => {
      const velocity = clamp(n.velocity + change(dy), 1, 127);
      nodes[i].style.opacity = String(0.45 + 0.55 * velocity / 127);
      bars[i].style.height = `${velocity / 127 * 100}%`;
    }),
    (_, dy) => {
      if (!change(dy)) { redraw(); return; }
      changePicked(n => ({ velocity: clamp(n.velocity + change(dy), 1, 127) }));
    });
}

function noteBox(clip: Clip, note: Note) {
  const node = el('div', {
    className: 'note' + (view.picked.has(noteKey(note)) ? ' selected' : '') + ((note.chance ?? 100) < 100 ? ' maybe' : ''),
    title: `${noteName(note.pitch)}  velocity ${note.velocity}` + ((note.chance ?? 100) < 100 ? `, plays ${note.chance}% of the time` : ''),
  }, el('div', { className: 'edge left' }), el('div', { className: 'edge right' }));
  place(node, note);
  node.style.opacity = String(0.45 + 0.55 * note.velocity / 127);
  node.dataset.key = noteKey(note);

  node.oncontextmenu = e => e.preventDefault();
  node.onpointerdown = e => {
    e.stopPropagation();
    if (e.button === 2) { removeNotes([clip.notes.indexOf(note)]); return; }
    if (e.button !== 0) return;
    if (view.rollTool === 'erase') return eraseSweep(clip, e);
    if (view.rollTool === 'velocity') return setVelocity(clip, note, e);

    if (e.shiftKey) {     // add to or take out of the selection
      if (!view.picked.delete(noteKey(note))) view.picked.add(noteKey(note));
      redraw();
      return;
    }
    if (!view.picked.has(noteKey(note))) pick([note]);
    hear(note.pitch);

    const grid = node.parentElement!;
    const picked = pickedNotes(clip);
    const grabbed = picked.indexOf(note);
    const nodes = picked.map(n => grid.querySelector<HTMLElement>(`.note[data-key="${noteKey(n)}"]`)!);
    grid.querySelectorAll('.note').forEach(other =>
      other.classList.toggle('selected', nodes.includes(other as HTMLElement)));

    const edge = (e.target as HTMLElement).classList;
    const mode = edge.contains('left') ? 'left' : edge.contains('right') ? 'right' : 'move';
    const copy = e.ctrlKey && mode === 'move';
    let heard = note.pitch;

    drag(e, (dx, dy) => {
      const now = dragged(clip, note, picked, mode, dx, dy);
      now.forEach((n, i) => place(nodes[i], n));
      if (now[grabbed].pitch !== heard) hear(heard = now[grabbed].pitch);
    }, (dx, dy) => {
      if (Math.abs(dx) < 3 && Math.abs(dy) < 3) { redraw(); return; }
      const now = dragged(clip, note, picked, mode, dx, dy);
      if (mode !== 'move') view.noteLength = now[grabbed].length;
      if (copy) addNotes(now);
      else {
        const moved = new Map(picked.map((n, i) => [noteKey(n), now[i]]));
        changePicked(n => moved.get(noteKey(n))!);
      }
    });
  };
  return node;
}

// Shift+drag on empty space picks everything the box touches.
function boxSelect(grid: HTMLElement, clip: Clip, e: PointerEvent) {
  const area = grid.getBoundingClientRect();
  const x = e.clientX - area.left, y = e.clientY - area.top;
  const box = el('div', { className: 'marquee' });
  grid.append(box);

  const inside = (dx: number, dy: number) => {
    const [l, r] = [x, x + dx].sort((a, b) => a - b), [t, b] = [y, y + dy].sort((a, c) => a - c);
    Object.assign(box.style, { left: `${l}px`, top: `${t}px`, width: `${r - l}px`, height: `${b - t}px` });
    return clip.notes.filter(n => noteX(n.start) < r && noteX(n.start + n.length) > l
      && top(n.pitch) < b && top(n.pitch) + ROW > t);
  };
  drag(e, (dx, dy) => { inside(dx, dy); }, (dx, dy) => { pick(inside(dx, dy)); redraw(); });
}

// Press on empty space to make a note, keep dragging to set how long it is.
function drawNote(grid: HTMLElement, clip: Clip, e: PointerEvent) {
  const area = grid.getBoundingClientRect();
  const x = (e.clientX - area.left - lead) / view.rollZoom;
  if (x < 0 || x >= contentLength(clip)) return;     // another layer's stretch of the song
  const start = view.snap ? Math.floor(x / view.snapSize) * view.snapSize : x;
  const pitch = 127 - Math.floor((e.clientY - area.top) / ROW);
  const length = (dx: number) => Math.abs(dx) < 4 ? view.noteLength
    : Math.max(minLength(), Math.min(contentLength(clip), snapped(x + dx / view.rollZoom, view.snapSize)) - start);

  const ghost = el('div', { className: 'note selected' });
  place(ghost, { pitch, start, length: view.noteLength, velocity: 100 });
  grid.append(ghost);
  hear(pitch);

  drag(e, dx => place(ghost, { pitch, start, length: length(dx), velocity: 100 }), dx => {
    view.noteLength = length(dx);
    addNotes([{ pitch, start, length: length(dx), velocity: 100 }]);
  });
}

function keyboard() {
  const keys = el('div', { className: 'keys' });
  for (let pitch = 127; pitch >= 0; --pitch)
    keys.append(el('div', {
      className: isBlack(pitch) ? 'black' : '',
      textContent: pitch % 12 === 0 ? noteName(pitch) : '',
      onpointerdown: () => hear(pitch),
    }));
  return keys;
}

// where each bar starts inside a clip that starts at this beat and is this long
function barsIn(first: number, length: number) {
  const starts: number[] = [];
  for (let beat = barStart(first) < first - 0.001 ? nextBar(first) : first; beat - first < length; beat = nextBar(beat)) starts.push(beat);
  return starts;
}

// bar numbers match the song, so they line up with the timeline above
export function rollRuler(width: number, zoom: number, first: number, length: number) {
  const node = el('div', { className: 'roll-ruler', style: `width:${width}px` });
  for (const beat of barsIn(first, length))
    node.append(el('span', { textContent: String(barNumber(beat)), style: `left:${(beat - first) * zoom}px` }));
  scrub(node, x => first + x / zoom);
  return node;
}

function noteGrid(clip: Clip, width: number) {
  const zoom = view.rollZoom;
  const line = (every: number, color: string) =>     // counted from the clip's own beat 0, where notes snap
    `repeating-linear-gradient(90deg, ${color} ${lead}px ${lead + 1}px, transparent ${lead + 1}px ${lead + every * zoom}px)`;
  const { origin, length, layered } = rollSpan(clip);
  const grid = el('div', { className: 'grid', style: `width:${width}px;height:${128 * ROW}px` });
  const lines = el('div', {
    className: 'grid-lines',
    style: `background-image:${line(1, '#55555a')},${line(view.snapSize, '#37373b')}`,
  }, ...barsIn(origin, length).map(beat => el('i', { className: 'bar-line', style: `left:${(beat - origin) * zoom}px` })));
  // shade what's outside the clip you're editing, you can't draw there
  const shades = !layered ? [] : [[0, lead], [noteX(contentLength(clip)), width]].map(([from, to]) =>
    el('div', { className: 'outside-clip', style: `left:${from}px;width:${to - from}px` }));

  for (let pitch = 127; pitch >= 0; --pitch)
    grid.append(el('div', { className: 'pitch-row' + (isBlack(pitch) ? ' black' : ''), style: `top:${top(pitch)}px` }));
  const playhead = el('div', { id: 'roll-playhead' });
  Object.assign(playhead.dataset, { px: String(zoom), lead: String(lead) });
  if (layered) Object.assign(playhead.dataset, { origin: String(origin), length: String(length) });
  grid.append(lines, ...shades, ...ghostNotes(clip, top, ROW), ...clip.notes.map(n => noteBox(clip, n)), playhead);

  grid.oncontextmenu = e => e.preventDefault();
  grid.onpointerdown = e => {
    if (e.button !== 0) return;
    if (view.rollTool === 'erase') eraseSweep(clip, e);
    else if (view.rollTool === 'draw' && !e.shiftKey) drawNote(grid, clip, e);
    else boxSelect(grid, clip, e);
  };
  grid.classList.add(`tool-${view.rollTool}`);
  return grid;
}

// The strip under the notes: a bar for each one, as tall as it is hard. Drag a bar up or down.
function velocityLane(clip: Clip, width: number) {
  const bars = clip.notes.map(note => {
    const bar = el('i', {
      className: view.picked.has(noteKey(note)) ? 'selected' : '',
      title: `${noteName(note.pitch)}  velocity ${note.velocity}`,
      style: `left:${noteX(note.start)}px;height:${note.velocity / 127 * 100}%`,
    });
    bar.dataset.key = noteKey(note);
    bar.onpointerdown = e => { if (e.button === 0) setVelocity(clip, note, e); };
    return bar;
  });
  return el('div', { className: 'vel-lane' }, el('div', { className: 'roll-corner', textContent: 'Vel' }),
    el('div', { style: `width:${width}px` }, ...bars));
}

export function zoomRoll(factor: number) {
  view.rollZoom = clamp(view.rollZoom * factor, 12, 192);
  redraw();
}

export function pianoRoll(clip: Clip) {
  const { origin, length } = rollSpan(clip);
  lead = (clip.start - clip.offset - origin) * view.rollZoom;
  const width = length * view.rollZoom;
  const scroll = el('div', { id: 'roll-scroll' },
    el('div', { className: 'roll-top' }, el('div', { className: 'roll-corner' }), rollRuler(width, view.rollZoom, origin, length)),
    el('div', { className: 'roll-body' }, keyboard(), noteGrid(clip, width)),
    velocityLane(clip, width));

  scroll.onwheel = e => {
    if (!e.ctrlKey) return;
    e.preventDefault();
    zoomRoll(e.deltaY < 0 ? 1.25 : 0.8);
  };
  queueMicrotask(drawPlayhead);
  return el('div', { className: 'roll' }, rollTools(clip), scroll);
}

// Where to scroll when a clip is first opened: its notes, or middle C.
export function homeScroll(clip: Clip) {
  const middle = clip.notes.length ? clip.notes.reduce((sum, n) => sum + n.pitch, 0) / clip.notes.length : 60;
  return top(middle) - 100;
}
