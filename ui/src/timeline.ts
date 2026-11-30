import { send } from './bridge';
import { automationRows } from './automation';
import { drag, el, iconButton } from './dom';
import { icon } from './icons';
import { scrub, seek } from './playhead';
import { addAudio, addDrums, addTrack, trackHeader } from './trackHeader';
import type { Clip, Track } from './types';
import { redraw, selectClip, snapped, trackColor, view } from './view';

function beatsShown() {
  const { song } = view;
  const end = Math.max(0, ...song.tracks.flatMap(t => t.clips.map(c => c.start + c.length)));
  return Math.max(end + 16 * song.beatsPerBar, 64 * song.beatsPerBar);
}

// The thin strip on top of the ruler: drag along it to set what loops.
function loopStrip() {
  const { song, pxPerBeat } = view;
  const bar = song.beatsPerBar;
  const region = el('div', {
    className: 'loop-region' + (song.loopOn ? ' on' : ''),
    style: `left:${song.loopStart * pxPerBeat}px;width:${(song.loopEnd - song.loopStart) * pxPerBeat}px`,
  });
  const strip = el('div', { className: 'loop-strip', title: 'Drag here to set the loop' }, region);

  strip.onpointerdown = e => {
    if (e.button !== 0) return;
    const from = (e.clientX - strip.getBoundingClientRect().left) / pxPerBeat;
    const range = (dx: number) => [from, from + dx / pxPerBeat].sort((x, y) => x - y)
      .map(v => Math.max(0, Math.round(v / bar) * bar));

    drag(e, dx => {
      const [a, b] = range(dx);
      region.style.left = `${a * pxPerBeat}px`;
      region.style.width = `${(b - a) * pxPerBeat}px`;
    }, dx => {
      const [a, b] = range(dx);
      if (Math.abs(dx) >= 4 && b > a) send('setSong', { loopStart: a, loopEnd: b, loopOn: true });
      else redraw();
    });
  };
  return strip;
}

function ruler(width: number) {
  const { song, pxPerBeat } = view;
  const bar = song.beatsPerBar;
  const bars = el('div', { className: 'bars', title: 'Click or drag to move the play line' });

  const step = pxPerBeat * bar < 40 ? 4 : 1;
  for (let b = 0; b * bar * pxPerBeat < width; b += step)
    bars.append(el('span', { textContent: String(b + 1), style: `left:${b * bar * pxPerBeat}px` }));

  bars.append(el('div', { id: 'ruler-head' }));
  scrub(bars, x => x / view.pxPerBeat);
  return el('div', { className: 'ruler', style: `width:${width}px` }, loopStrip(), bars);
}

// The little note picture inside a clip, repeated for each loop.
function preview(clip: Clip) {
  const box = el('div', { className: 'preview' });
  const pitches = clip.notes.map(n => n.pitch);
  const low = Math.min(...pitches) - 1, span = Math.max(...pitches) + 2 - low;
  const period = clip.loop || clip.length + clip.offset;

  for (let from = -clip.offset; from < clip.length; from += period) {
    if (from > -clip.offset)
      box.append(el('i', { className: 'seam', style: `left:${from * view.pxPerBeat}px` }));
    for (const n of clip.notes) {
      const at = from + n.start;
      if (at < 0 || at >= clip.length || n.start >= period) continue;
      box.append(el('i', { style: `left:${at * view.pxPerBeat}px;width:${Math.max(2, n.length * view.pxPerBeat - 1)}px;` +
        `top:${(1 - (n.pitch - low) / span) * 100}%` }));
    }
  }
  return box;
}

// The loudness picture of a sound file clip, one line per pixel.
function waveform(clip: Clip) {
  const { peaks, from, to, error } = clip.audio!;
  if (error) return el('div', { className: 'preview error', textContent: error });

  const box = el('div', { className: 'preview' });
  const canvas = el('canvas', { width: Math.max(1, Math.round(clip.length * view.pxPerBeat)), height: 40 });
  const paint = canvas.getContext('2d')!;
  paint.fillStyle = '#000a';

  for (let x = 0; x < canvas.width; x++) {
    const first = Math.floor((from + (to - from) * x / canvas.width) * peaks.length);
    const last = Math.max(first + 1, Math.floor((from + (to - from) * (x + 1) / canvas.width) * peaks.length));
    const level = Math.max(...peaks.slice(first, last), 0) * canvas.height / 100;
    paint.fillRect(x, (canvas.height - level) / 2, 1, Math.max(1, level));
  }

  box.append(canvas);
  return box;
}

function clipBox(clip: Clip, track: Track) {
  const { pxPerBeat } = view;
  const node = el('div', {
    className: 'clip' + (view.clipId === clip.id ? ' selected' : ''),
    style: `left:${clip.start * pxPerBeat}px;width:${clip.length * pxPerBeat}px`,
  }, el('span', { textContent: clip.name }), clip.audio ? waveform(clip) : preview(clip), el('div', { className: 'handle' }));

  node.onpointerdown = e => {
    e.stopPropagation();
    if (e.button !== 0) return;
    const resizing = (e.target as HTMLElement).className === 'handle';
    const switched = view.clipId !== clip.id;
    selectClip(clip.id);
    view.trackId = track.id;
    document.querySelectorAll('.clip.selected').forEach(c => c.classList.remove('selected'));
    node.classList.add('selected');

    const grid = 1;
    const newLength = (dx: number) => Math.max(grid, snapped(clip.length + dx / pxPerBeat, grid));
    const newStart = (dx: number) => Math.max(0, snapped(clip.start + dx / pxPerBeat, grid));
    // which track's lane the mouse is over
    const own = node.parentElement!;
    const laneAt = (y: number) => [...document.querySelectorAll<HTMLElement>('.lane')].findIndex(l => {
      const box = l.getBoundingClientRect();
      return y >= box.top && y < box.bottom;
    });

    drag(e, (dx, dy) => {
      if (resizing) node.style.width = `${newLength(dx) * pxPerBeat}px`;
      else {
        node.style.left = `${newStart(dx) * pxPerBeat}px`;
        const over = document.querySelectorAll<HTMLElement>('.lane')[laneAt(e.clientY + dy)];
        if (over) node.style.transform = `translateY(${over.getBoundingClientRect().top - own.getBoundingClientRect().top}px)`;
      }
    }, (dx, dy, up) => {
      const target = view.song.tracks[laneAt(up.clientY)] ?? track;
      if (Math.abs(dx) < 4 && Math.abs(dy) < 4) {
        node.style.transform = '';
        if (switched && view.panel) redraw();   // the panel shows the old clip
        return;
      }
      if (resizing) send('resizeClip', { clip: clip.id, length: newLength(dx) });
      else send('moveClip', { clip: clip.id, track: target.id, start: newStart(dx) });
    });
  };

  node.ondblclick = e => {
    e.stopPropagation();
    if (clip.audio) return;     // nothing to edit inside a sound file yet
    view.panel = 'roll';
    redraw();
  };
  return node;
}

function lane(track: Track, width: number) {
  const bar = view.song.beatsPerBar;
  const node = el('div', {
    className: 'lane',
    style: `width:${width}px;background-size:${bar * view.pxPerBeat}px 100%, ${view.pxPerBeat}px 100%`,
    title: 'Click to move the play line, double-click to add a clip',
  }, ...track.clips.map(c => clipBox(c, track)));

  const beatAt = (e: MouseEvent) => (e.clientX - node.getBoundingClientRect().left) / view.pxPerBeat;

  node.onpointerdown = e => {
    if (e.button !== 0) return;
    seek(snapped(beatAt(e), 1));
    const switched = view.trackId !== track.id;
    view.trackId = track.id;
    if (switched) {
      document.querySelectorAll('.track-header').forEach((h, i) =>
        h.classList.toggle('selected', view.song.tracks[i].id === track.id));
      if (view.panel && view.panel !== 'roll') redraw();
    }
  };
  node.ondblclick = e => {
    if (track.audio) return;    // audio tracks get their clips from File > Import audio
    send('addClip', { track: track.id, start: Math.floor(beatAt(e) / bar) * bar, length: 2 * bar });
  };
  return node;
}

export function zoomTimeline(factor: number) {
  view.pxPerBeat = Math.max(4, Math.min(64, view.pxPerBeat * factor));
  redraw();
}

export function timeline() {
  const width = beatsShown() * view.pxPerBeat;

  const node = el('div', { id: 'timeline' },
    el('div', { className: 'line' },
      el('div', { className: 'corner tools' },
        iconButton(icon('snap'), 'Snap to the grid', () => { view.snap = !view.snap; redraw(); },
          { className: view.snap ? 'on' : '' }),
        iconButton(icon('zoomOut'), 'Zoom out (Ctrl+wheel)', () => zoomTimeline(1 / 1.5)),
        iconButton(icon('zoomIn'), 'Zoom in (Ctrl+wheel)', () => zoomTimeline(1.5))),
      ruler(width)),
    ...view.song.tracks.flatMap((t, i) => {
      const rows = [el('div', { className: 'line' }, trackHeader(t), lane(t, width)), ...automationRows(t, width)];
      for (const row of rows) row.style.setProperty('--track', trackColor(i));
      return rows;
    }),
    el('div', { className: 'line' }, el('div', { className: 'corner' }, addTrack(), addDrums(), addAudio())),
    el('div', { id: 'playhead' }),
  );
  node.onwheel = e => {
    if (!e.ctrlKey) return;
    e.preventDefault();
    zoomTimeline(e.deltaY < 0 ? 1.25 : 0.8);
  };
  return node;
}
