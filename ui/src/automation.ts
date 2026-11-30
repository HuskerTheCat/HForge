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

// lanes with a line, then ones just added. Volume when there's nothing yet.
function shown(track: Track): Knob[] {
  const keys = new Set([...track.automation.map(a => a.key), ...(view.extraLanes.get(track.id) ?? [])]);
  const found = track.knobs.filter(k => keys.has(k.key));
  return found.length ? found : [track.knobs[0]];
}

function setPoints(track: Track, knob: Knob, points: Point[]) {
  send('setAutomation', { track: track.id, key: knob.key, points: points.map(({ beat, value }) => ({ beat, value })) });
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

  return el('div', { className: 'corner auto-header' },
    el('div', { className: 'auto-box' }, toggle, el('span', { textContent: knob.name, title: knob.name }),
      iconButton(icon('close'), 'Remove line', remove)));
}

function lane(track: Track, knob: Knob, line: Line | undefined, width: number) {
  const px = view.pxPerBeat;
  const points = line?.points ?? [];
  const node = el('div', {
    className: 'auto-lane' + (line?.enabled === false ? ' off' : ''),
    style: `width:${width}px`,
    title: 'Click to add a point, drag to move it, right-click to delete it',
  }, ...track.clips.map(c => el('div', { className: 'ghost', style: `left:${c.start * px}px;width:${c.length * px}px` })));

  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  const path = document.createElementNS(svg.namespaceURI, 'path') as SVGPathElement;
  svg.append(path);

  // flat before the first point and after the last, which is how it plays
  const trace = (list: Point[]) => {
    const sorted = [...list].sort((a, b) => a.beat - b.beat);
    const first = sorted[0]?.value ?? knob.value;
    const last = sorted[sorted.length - 1]?.value ?? knob.value;
    path.setAttribute('d', `M0 ${y(first)} ` + sorted.map(p => `L${p.beat * px} ${y(p.value)} `).join('') + `L${width} ${y(last)}`);
  };
  trace(points);

  const dot = (p: Point) => el('i', { title: p.label ?? '', style: `left:${p.beat * px}px;top:${y(p.value)}px` });
  const dots = points.map(dot);
  node.append(svg, ...dots);

  node.oncontextmenu = e => e.preventDefault();
  node.onpointerdown = e => {
    const area = node.getBoundingClientRect();
    let index = dots.indexOf(e.target as HTMLElement);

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
      next[index] = at(from.beat * px + dx, y(from.value) + dy);
      Object.assign(dots[index].style, { left: `${next[index].beat * px}px`, top: `${y(next[index].value)}px` });
      trace(next);
    };
    drag(e, move, (dx, dy) => { if (added || dx || dy) setPoints(track, knob, next); });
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

// the extra timeline rows for a track, none when its automation is closed
export function automationRows(track: Track, width: number) {
  if (!view.lanesOpen.has(track.id)) return [];

  const rows = shown(track).map(knob => {
    const line = track.automation.find(a => a.key === knob.key);
    return el('div', { className: 'line auto' }, header(track, knob, line), lane(track, knob, line, width));
  });
  return [...rows, el('div', { className: 'line' }, el('div', { className: 'corner' }, adder(track)))];
}
