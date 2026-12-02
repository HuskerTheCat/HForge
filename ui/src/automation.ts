// The automation lanes under a track: lines that move a knob over time.
import { send } from './bridge';
import { button, drag, el, iconButton } from './dom';
import { icon } from './icons';
import type { Knob, Line, Point, Track } from './types';
import { redraw, snapped, view } from './view';

const HEIGHT = 56;
const PAD = 6;
const y = (value: number) => PAD + (1 - value) * (HEIGHT - 2 * PAD);
const clamp = (v: number, low: number, high: number) => Math.max(low, Math.min(high, v));

const MAX_BEND = 0.5;       // how far a segment can curve, 0 is straight

// where a bent segment's pull point sits, worked out the way the engine does it
function bend(a: Point, b: Point) {
  const c = (a.curve ?? 0) * 2;
  const run = b.beat - a.beat, rise = Math.abs(b.value - a.value);
  return { beat: a.beat + run / 2 * (1 + c), value: Math.min(a.value, b.value) + rise / 2 * (1 - c) };
}

// lanes with a line, then ones just added. Volume when there's nothing yet.
function shown(track: Track): Knob[] {
  const keys = new Set([...track.automation.map(a => a.key), ...(view.extraLanes.get(track.id) ?? [])]);
  const found = track.knobs.filter(k => keys.has(k.key));
  return found.length ? found : [track.knobs[0]];
}

// how high a line is at a beat, taking the stretch between two points as straight
function valueAt(points: Point[], beat: number, empty: number) {
  const next = points.findIndex(p => p.beat > beat);
  const a = points[next < 0 ? points.length - 1 : next - 1], b = points[next];
  if (!a) return b?.value ?? empty;
  return b ? a.value + (b.value - a.value) * (beat - a.beat) / (b.beat - a.beat) : a.value;
}

// the line with a recorded stretch put into it, joined to what was there with a step at each end
function spliced(points: Point[], take: Point[], knob: number): Point[] {
  const from = take[0].beat, to = take[take.length - 1].beat;
  return [
    ...points.filter(p => p.beat < from), { beat: from, value: valueAt(points, from, knob) },
    ...take,
    { beat: to, value: valueAt(points, to, knob) }, ...points.filter(p => p.beat > to),
  ];
}

function setPoints(track: Track, knob: Knob, points: Point[]) {
  send('setAutomation', { track: track.id, key: knob.key, points: points.map(({ beat, value, curve }) => ({ beat, value, curve })) });
}

function header(track: Track, knob: Knob, line: Line | undefined) {
  const toggle = button('', () => send('enableAutomation', { track: track.id, key: knob.key, enabled: !line!.enabled }),
    { className: 'switch' + (line?.enabled === false ? '' : ' on'), disabled: !line, title: 'Use this line' });

  const remove = () => {
    const rest = shown(track).filter(k => k.key !== knob.key).map(k => k.key);
    view.extraLanes.set(track.id, rest);
    if (!rest.length) view.lanesOpen.delete(track.id);
    if (line) setPoints(track, knob, []);
    redraw();
  };

  const id = `${track.id}/${knob.key}`;
  const arm = button('●', () => { view.armed = view.armed === id ? '' : id; redraw(); },
    { className: 'arm' + (view.armed === id ? ' on' : ''),
      title: 'Record this knob: while the song plays, hold the mouse in the lane and move up and down' });

  return el('div', { className: 'corner auto-header' },
    el('div', { className: 'auto-box' }, toggle, el('span', { textContent: knob.name, title: knob.name }), arm,
      iconButton(icon('close'), 'Remove line', remove)));
}

function lane(track: Track, knob: Knob, line: Line | undefined, width: number) {
  const px = view.pxPerBeat;
  const points = line?.points ?? [];
  const armed = view.armed === `${track.id}/${knob.key}`;
  const node = el('div', {
    className: 'auto-lane' + (line?.enabled === false ? ' off' : '') + (armed ? ' armed' : ''),
    style: `width:${width}px`,
    title: 'Click to add a point, drag to move it, right-click to delete it',
  }, ...track.clips.map(c => el('div', { className: 'ghost', style: `left:${c.start * px}px;width:${c.length * px}px` })));

  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  const path = document.createElementNS(svg.namespaceURI, 'path') as SVGPathElement;
  svg.append(path);

  // the diamonds on the middle of each line segment, drag one up or down to bend the segment
  const handles: HTMLElement[] = [];
  const place = (sorted: Point[]) => {
    sorted.slice(0, -1).forEach((a, i) => {
      const b = sorted[i + 1];
      if (!handles[i]) {
        handles[i] = el('b', { title: 'Drag to bend the line, right-click to straighten it' });
        node.append(handles[i]);
      }
      const c = bend(a, b);
      handles[i].hidden = a.value === b.value || a.beat === b.beat;
      Object.assign(handles[i].style, {
        left: `${(a.beat + 2 * c.beat + b.beat) / 4 * px}px`, top: `${y((a.value + 2 * c.value + b.value) / 4)}px` });
    });
    handles.slice(Math.max(sorted.length - 1, 0)).forEach(h => { h.hidden = true; });
  };

  // flat before the first point and after the last, which is how it plays
  const trace = (list: Point[]) => {
    const sorted = [...list].sort((a, b) => a.beat - b.beat);
    const first = sorted[0]?.value ?? knob.value;
    const last = sorted[sorted.length - 1]?.value ?? knob.value;
    let d = `M0 ${y(first)} `;
    sorted.forEach((p, i) => {
      const c = sorted[i - 1]?.curve ? bend(sorted[i - 1], p) : undefined;
      d += `${c ? `Q${c.beat * px} ${y(c.value)}` : 'L'} ${p.beat * px} ${y(p.value)} `;
    });
    path.setAttribute('d', d + `L${width} ${y(last)}`);
    place(sorted);
  };
  trace(points);

  const dot = (p: Point) => el('i', { title: p.label ?? '', style: `left:${p.beat * px}px;top:${y(p.value)}px` });
  const dots = points.map(dot);
  node.append(svg, ...dots);

  node.oncontextmenu = e => e.preventDefault();
  node.onpointerdown = e => {
    if (armed && view.playing && e.button === 0) return record(e);
    const area = node.getBoundingClientRect();
    let index = dots.indexOf(e.target as HTMLElement);

    const segment = handles.indexOf(e.target as HTMLElement);
    if (segment >= 0) return bendSegment(e, segment);

    if (e.button === 2) {
      if (index >= 0) setPoints(track, knob, points.filter((_, i) => i !== index));
      return;
    }
    if (e.button !== 0) return;

    const at = (x: number, top: number): Point => ({
      beat: Math.max(0, snapped(x / px, view.snapSize)),
      value: clamp(1 - (top - PAD) / (HEIGHT - 2 * PAD), 0, 1),
    });
    const next = points.map(p => ({ ...p }));
    const added = index < 0;
    if (added) {
      index = next.push(at(e.clientX - area.left, e.clientY - area.top)) - 1;
      dots.push(dot(next[index]));
      node.append(dots[index]);
      trace(next);
    }

    // keep the point under the mouse the same distance from where it was grabbed
    const from = { ...next[index] };
    const move = (dx: number, dy: number) => {
      next[index] = { ...at(from.beat * px + dx, y(from.value) + dy), curve: from.curve };
      Object.assign(dots[index].style, { left: `${next[index].beat * px}px`, top: `${y(next[index].value)}px` });
      trace(next);
    };
    drag(e, move, (dx, dy) => { if (added || dx || dy) setPoints(track, knob, next); });
  };

  // While the song plays the knob follows the mouse, so you hear it, and what you did becomes the line
  // from where you pressed to where you let go. The rest of the line stays.
  const record = (e: PointerEvent) => {
    const top = node.getBoundingClientRect().top;
    let value = 0;
    const take: Point[] = [];
    const aim = (mouse: number) => { value = clamp(1 - (mouse - top - PAD) / (HEIGHT - 2 * PAD), 0, 1); };
    const hear = (begin: boolean) => send('rideAutomation', { track: track.id, key: knob.key, value, begin });
    const sample = () => {
      const beat = view.beat;
      if (take.length && beat <= take[take.length - 1].beat) return;      // stopped, or the loop went round
      // a knob held still only needs the two ends of the flat stretch
      if (take.length > 1 && take[take.length - 1].value === value && take[take.length - 2].value === value) take.pop();
      take.push({ beat, value });
      trace(spliced(points, take, knob.value));
    };

    aim(e.clientY);
    hear(true);
    sample();
    const timer = window.setInterval(sample, 50);
    drag(e, (_, dy) => { aim(e.clientY + dy); hear(false); sample(); }, () => {
      clearInterval(timer);
      send('recordAutomation', { track: track.id, key: knob.key,
        points: spliced(points, take, knob.value).map(({ beat, value, curve }) => ({ beat, value, curve })) });
    });
  };

  // dragging a diamond moves the middle of the segment up or down, which sets how much it bends
  const bendSegment = (e: PointerEvent, segment: number) => {
    const next = points.map(p => ({ ...p }));
    const [a, b] = [next[segment], next[segment + 1]];
    if (e.button === 2) { a.curve = 0; return setPoints(track, knob, next); }
    if (e.button !== 0) return;

    const rise = Math.abs(b.value - a.value);
    const straight = (a.value + b.value) / 2;
    const from = straight - rise / 2 * (a.curve ?? 0);        // where the middle of the segment is now
    const move = (_: number, dy: number) => {
      a.curve = clamp(2 * (straight - (from - dy / (HEIGHT - 2 * PAD))) / rise, -MAX_BEND, MAX_BEND);
      trace(next);
    };
    drag(e, move, (_, dy) => { if (dy) setPoints(track, knob, next); });
  };
  return node;
}

function adder(track: Track) {
  const used = new Set(shown(track).map(k => k.key));
  const select = el('select', { className: 'add-lane' },
    el('option', { textContent: '+ Automation', value: '' }),
    ...track.knobs.filter(k => !used.has(k.key)).map(k => el('option', { textContent: k.name, value: k.key })));
  select.onchange = () => {
    view.extraLanes.set(track.id, [...shown(track).map(k => k.key), select.value]);
    redraw();
  };
  return select;
}

// the master volume lane, drawn like a track's but with nothing else on it
export function masterRows(width: number) {
  const { knobs, automation } = view.song.masterAutomation;
  const rows = automationRows({ id: 'master', name: 'Master', clips: [], knobs, automation } as unknown as Track, width);
  for (const row of rows) row.style.setProperty('--track', '#9aa0a6');
  return rows;
}

// the extra timeline rows for a track, none when its automation is closed
export function automationRows(track: Track, width: number) {
  if (!view.lanesOpen.has(track.id)) return [];

  const rows = shown(track).map(knob => {
    const line = track.automation.find(a => a.key === knob.key);
    return el('div', { className: 'line auto' }, header(track, knob, line), lane(track, knob, line, width));
  });
  return [...rows, el('div', { className: 'line' }, el('div', { className: 'corner' }, adder(track)))];
}
