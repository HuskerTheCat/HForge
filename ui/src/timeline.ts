import { clipActions } from './actions';
import { send } from './bridge';
import { automationRows, masterRows } from './automation';
import { contextMenu, drag, el, iconButton } from './dom';
import { addFolder, folderRow, hidden } from './folders';
import { icon } from './icons';
import { HEADER_WIDTH, scrub, seek } from './playhead';
import { addAudio, addTrack, trackHeader } from './trackHeader';
import type { Clip, Track } from './types';
import { barNumber, barStart, clipStep, nearestBar, nextBar, pickedClips, redraw, selectClip, snapped, snapToGrid, toggleClip, view } from './view';

// what the timeline can snap to, in beats (0 = a whole bar)
const GRIDS: [string, number][] = [['Bar', 0], ['1/4', 1], ['1/8', 0.5], ['1/16', 0.25], ['1/32', 0.125]];

function gridPicker() {
  const node = el('select', { title: 'Snap grid' }, ...GRIDS.map(([label, v]) => el('option', { textContent: label, value: String(v) })));
  node.value = String(view.clipGrid);
  node.onchange = () => { view.clipGrid = Number(node.value); redraw(); };
  return node;
}

function beatsShown() {
  const { song } = view;
  const end = Math.max(0, ...song.tracks.flatMap(t => t.clips.map(c => c.start + c.length)));
  return Math.max(end + 16 * song.beatsPerBar, 64 * song.beatsPerBar);
}

// The thin strip on top of the ruler: drag along it to set what loops.
function loopStrip() {
  const { song, pxPerBeat } = view;
  const removeLoop = () => send('setSong', { loopOn: false });
  const remove = el('button', { title: 'Remove the loop', onclick: removeLoop }, icon('close'));
  remove.onpointerdown = e => e.stopPropagation();
  // only shown while looping, so turning the loop off is how it goes away
  const region = el('div', {
    className: 'loop-region' + (song.loopOn ? ' on' : ''),
    style: `left:${song.loopStart * pxPerBeat}px;width:${(song.loopEnd - song.loopStart) * pxPerBeat}px`,
  }, el('span', { textContent: `Loop  ${barNumber(song.loopStart)} to ${barNumber(song.loopEnd) - 1}` }), remove);
  const strip = el('div', { className: 'loop-strip', title: 'Drag here to set the loop, right-click to remove it' }, region,
    ...(song.loopOn ? [] : [el('em', { textContent: 'Loop: drag here to set' })]));
  strip.oncontextmenu = e => contextMenu(e, [['Remove loop', removeLoop]]);

  strip.onpointerdown = e => {
    if (e.button !== 0) return;
    const from = (e.clientX - strip.getBoundingClientRect().left) / pxPerBeat;
    const range = (dx: number) => [from, from + dx / pxPerBeat].sort((x, y) => x - y)
      .map(v => Math.max(0, nearestBar(v)));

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

// new markers get the next name in a usual song shape
const SECTIONS = ['Intro', 'Verse', 'Chorus', 'Verse', 'Chorus', 'Bridge', 'Chorus', 'Outro'];
const nextSection = () => SECTIONS[view.song.markers.length % SECTIONS.length];

// The strip under the loop strip with the song's sections. Double-click empty space to add one,
// click a marker to jump there, drag it to move it, double-click its name to rename it.
function markerStrip() {
  const { song, pxPerBeat } = view;
  const strip = el('div', { className: 'marker-strip', title: 'Double-click to add a section marker' },
    ...(song.markers.length ? [] : [el('em', { textContent: 'Sections: double-click to add' })]));

  song.markers.forEach((m, index) => {
    const label = el('span', { textContent: m.name });
    const remove = el('button', { title: 'Remove marker',
      onclick: () => send('removeMarker', { marker: index }) }, icon('close'));
    remove.onpointerdown = e => e.stopPropagation();
    const flag = el('div', { className: 'marker', style: `left:${m.beat * pxPerBeat}px`,
      title: 'Click to jump here, drag to move, double-click to rename' }, label, remove);

    flag.onpointerdown = e => {
      if (e.button !== 0) return;
      const at = (dx: number) => Math.max(0, snapToGrid(m.beat + dx / pxPerBeat));
      drag(e, dx => { flag.style.left = `${at(dx) * pxPerBeat}px`; }, dx => {
        if (Math.abs(dx) < 4) seek(m.beat);
        else send('setMarker', { marker: index, beat: at(dx) });
      });
    };
    const renameIt = () => rename(label, m.name, name => send('setMarker', { marker: index, name }));
    flag.ondblclick = e => { e.stopPropagation(); renameIt(); };
    flag.oncontextmenu = e => {
      e.stopPropagation();
      contextMenu(e, [
        ['Jump here', () => seek(m.beat)],
        ['Rename', renameIt],
        ['Delete', () => send('removeMarker', { marker: index })],
      ]);
    };
    strip.append(flag);
  });

  const beatAt = (e: MouseEvent) => Math.max(0, snapToGrid((e.clientX - strip.getBoundingClientRect().left) / pxPerBeat));
  const addAt = (beat: number) => send('addMarker', { beat, name: nextSection() });
  strip.ondblclick = e => addAt(beatAt(e));
  strip.oncontextmenu = e => {
    const beat = beatAt(e);
    contextMenu(e, [['Add section marker here', () => addAt(beat)]]);
  };
  return strip;
}

// Tempo and time signature changes along the song. Right-click or double-click empty space to add one,
// double-click a flag to change it, drag a tempo flag to move it. The first of each is the song's own.
function tempoStrip() {
  const { song, pxPerBeat } = view;
  const strip = el('div', { className: 'tempo-strip', title: 'Double-click to add a tempo change' });

  const flag = (kind: string, beat: number, text: string, first: boolean, change: (value: number) => void, remove: () => void,
    more: [string, () => void][] = []) => {
    const label = el('span', { textContent: text });
    const close = el('button', { title: 'Remove it', onclick: remove }, icon('close'));
    close.onpointerdown = e => e.stopPropagation();
    const node = el('div', { className: `tempo-flag ${kind}`, style: `left:${beat * pxPerBeat}px` }, label, ...(first ? [] : [close]));
    const edit = () => rename(label, text.replace(/\D*(\d+).*/, '$1'), value => {
      const n = Number(value.replace(/\D*(\d+).*/, '$1'));
      if (n > 0) change(n);
      else redraw();
    });
    node.ondblclick = e => { e.stopPropagation(); edit(); };
    node.oncontextmenu = e => {
      e.stopPropagation();
      contextMenu(e, [['Change', edit], ...more, ...(first ? [] : [['Remove', remove] as [string, () => void]])]);
    };
    return node;
  };

  song.tempos.forEach((t, i) => {
    const node = flag('tempo', t.beat, `♩ = ${Math.round(t.bpm)}${t.ramp ? ' ↗' : ''}`, i === 0,
      bpm => send(i === 0 ? 'setSong' : 'setTempo', i === 0 ? { bpm } : { beat: t.beat, bpm }),
      () => send('removeTempo', { beat: t.beat }),
      i + 1 === song.tempos.length ? [] : [[t.ramp ? 'Jump to the next tempo' : 'Slide to the next tempo',
        () => send('setTempo', { beat: t.beat, ramp: !t.ramp })]]);
    if (i > 0)
      node.onpointerdown = e => {
        if (e.button !== 0 || (e.target as HTMLElement).closest('button, input')) return;
        const at = (dx: number) => Math.max(1, snapToGrid(t.beat + dx / pxPerBeat));
        drag(e, dx => { node.style.left = `${at(dx) * pxPerBeat}px`; }, dx => {
          if (Math.abs(dx) < 4) seek(t.beat);
          else send('setTempo', { beat: t.beat, to: at(dx) });
        });
      };
    strip.append(node);
  });

  song.signatures.forEach((s, i) =>
    strip.append(flag(song.tempos.some(t => t.beat === s.beat) ? 'signature beside' : 'signature', s.beat, `${s.numerator}/4`, i === 0,
      numerator => send(i === 0 ? 'setSong' : 'setTimeSig', i === 0 ? { beatsPerBar: numerator } : { beat: s.beat, numerator }),
      () => send('removeTimeSig', { beat: s.beat }))));

  const beatAt = (e: MouseEvent) => (e.clientX - strip.getBoundingClientRect().left) / pxPerBeat;
  const tempoAt = (beat: number) => [...song.tempos].reverse().find(t => t.beat <= beat)?.bpm ?? song.bpm;
  const addTempo = (beat: number) => send('addTempo', { beat, bpm: tempoAt(beat) });
  const addSignature = (beat: number) => send('addTimeSig', { beat, numerator: 3 });
  strip.ondblclick = e => addTempo(Math.max(1, snapToGrid(beatAt(e))));
  strip.oncontextmenu = e => {
    const beat = beatAt(e);
    contextMenu(e, [
      ['Add tempo change here', () => addTempo(Math.max(1, snapToGrid(beat)))],
      ['Add time signature change here', () => addSignature(nearestBar(beat))],
    ]);
  };
  return strip;
}

function ruler(width: number) {
  const { pxPerBeat } = view;
  const bars = el('div', { className: 'bars', title: 'Click or drag to move the play line' });

  for (let beat = 0, number = 1; beat * pxPerBeat < width; beat = nextBar(beat), number++) {
    const step = (nextBar(beat) - beat) * pxPerBeat < 40 ? 4 : 1;
    if ((number - 1) % step === 0)
      bars.append(el('span', { textContent: String(number), style: `left:${beat * pxPerBeat}px` }));
  }

  bars.append(el('div', { id: 'ruler-head' }));
  scrub(bars, x => x / view.pxPerBeat);
  return el('div', { className: 'ruler', style: `width:${width}px` }, loopStrip(), markerStrip(), tempoStrip(), bars);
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
  const { peaks, from, to, error, reversed } = clip.audio!;
  if (error) return el('div', { className: 'preview error', textContent: error });

  const box = el('div', { className: 'preview' });
  const canvas = el('canvas', { width: Math.max(1, Math.round(clip.length * view.pxPerBeat)), height: 40 });
  const paint = canvas.getContext('2d')!;
  paint.fillStyle = '#000a';

  for (let x = 0; x < canvas.width; x++) {
    const at = (px: number) => reversed ? to - (to - from) * px / canvas.width : from + (to - from) * px / canvas.width;
    const first = Math.floor(Math.min(at(x), at(x + 1)) * peaks.length);
    const last = Math.max(first + 1, Math.floor(Math.max(at(x), at(x + 1)) * peaks.length));
    const level = Math.max(...peaks.slice(first, last), 0) * canvas.height / 100;
    paint.fillRect(x, (canvas.height - level) / 2, 1, Math.max(1, level));
  }

  box.append(canvas);
  return box;
}

// double-click a clip's or marker's name to type a new one
function rename(label: HTMLElement, current: string, commit: (name: string) => void) {
  const input = el('input', { value: current, className: 'clip-name' });
  let done = false;
  const finish = (save: boolean) => {
    if (done) return;
    done = true;
    const name = input.value.trim();
    if (save && name && name !== current) commit(name);
    else redraw();
  };
  input.onpointerdown = e => e.stopPropagation();
  input.ondblclick = e => e.stopPropagation();
  input.onkeydown = e => {
    if (e.key === 'Enter') finish(true);
    if (e.key === 'Escape') finish(false);
  };
  input.onblur = () => finish(true);
  label.replaceWith(input);
  input.focus();
  input.select();
}

// A box dragged over empty space with shift held picks every clip it touches.
function boxSelect(start: PointerEvent) {
  const box = el('div', { className: 'select-box' });
  document.body.append(box);
  const area = (dx: number, dy: number) => ({
    left: Math.min(start.clientX, start.clientX + dx), right: Math.max(start.clientX, start.clientX + dx),
    top: Math.min(start.clientY, start.clientY + dy), bottom: Math.max(start.clientY, start.clientY + dy),
  });

  drag(start, (dx, dy) => {
    const a = area(dx, dy);
    box.style.cssText = `left:${a.left}px;top:${a.top}px;width:${a.right - a.left}px;height:${a.bottom - a.top}px`;
  }, (dx, dy) => {
    box.remove();
    const a = area(dx, dy);
    for (const node of document.querySelectorAll<HTMLElement>('.clip')) {
      const b = node.getBoundingClientRect();
      if (b.right > a.left && b.left < a.right && b.bottom > a.top && b.top < a.bottom) {
        view.clipIds.add(node.dataset.id!);
        view.clipId = node.dataset.id!;
      }
    }
    redraw();
  });
}

// The loop button in a clip's top right corner: copies the clip to the end of its track.
function copyButton(clip: Clip) {
  const button = el('button', { className: 'clip-copy', title: 'Copy to the end of the track' }, icon('loop'));
  button.onpointerdown = e => e.stopPropagation();    // not the start of a clip drag
  button.ondblclick = e => e.stopPropagation();       // and not the piano roll
  button.onclick = () => {
    if (!view.clipIds.has(clip.id)) selectClip(clip.id);
    clipActions.duplicateToEnd();
  };
  return button;
}

// A clip that was recorded over keeps its older takes: this shows which one plays ("2/3"), a click plays the next.
function takeButton(clip: Clip) {
  const { takes, take } = clip.audio!;
  const button = el('button', { className: 'clip-take', title: 'Take that plays, click for the next one', textContent: `${take + 1}/${takes}` });
  button.onpointerdown = e => e.stopPropagation();
  button.ondblclick = e => e.stopPropagation();
  button.onclick = () => send('setTake', { clip: clip.id, take: (take + 1) % takes });
  return button;
}

// A sound clip's fade in and out: a shaded ramp from each top corner, with a knob to drag it longer or shorter.
function fadeHandles(clip: Clip) {
  const audio = clip.audio!;
  return (['fadeIn', 'fadeOut'] as const).map(which => {
    const width = audio[which] * view.pxPerBeat;
    const side = which === 'fadeIn' ? 'left' : 'right';
    const shade = el('div', { className: `fade ${side}`, style: `width:${width}px` });
    const knob = el('div', { className: `fade-knob ${side}`, style: `${side}:${Math.max(0, width - 5)}px`, title: which === 'fadeIn' ? 'Fade in' : 'Fade out' });
    knob.dataset.fade = which;
    return el('div', { className: 'fades' }, shade, knob);
  });
}

function fadeDrag(start: PointerEvent, clip: Clip, which: 'fadeIn' | 'fadeOut') {
  const box = (start.target as HTMLElement).parentElement!;
  const shade = box.querySelector<HTMLElement>('.fade')!;
  const knob = start.target as HTMLElement;
  const side = which === 'fadeIn' ? 'left' : 'right';
  // a length, so it snaps to the fine grid, not to bar lines counted from the start of the song
  const length = (dx: number) => Math.min(clip.length, Math.max(0,
    snapped(clip.audio![which] + (which === 'fadeIn' ? dx : -dx) / view.pxPerBeat, view.snapSize)));

  drag(start, dx => {
    const width = length(dx) * view.pxPerBeat;
    shade.style.width = `${width}px`;
    knob.style[side] = `${Math.max(0, width - 5)}px`;
  }, dx => send('setClip', { clip: clip.id, [which]: length(dx) }));
}

function clipBox(clip: Clip, track: Track) {
  const { pxPerBeat } = view;
  // too short for the loop button next to the whole name (about 7px a letter): leave the button off (the right-click menu has it)
  const narrow = clip.length * pxPerBeat < clip.name.length * 7 + 44;
  const node = el('div', {
    className: 'clip' + (view.clipIds.has(clip.id) ? ' selected' : '') + (narrow ? ' narrow' : ''),
    style: `left:${clip.start * pxPerBeat}px;width:${clip.length * pxPerBeat}px`,
  }, el('div', { className: 'handle left' }), el('span', { textContent: clip.name }),
  clip.audio ? waveform(clip) : preview(clip), ...(clip.audio ? fadeHandles(clip) : []),
  el('div', { className: 'handle' }), ...(narrow ? [] : [copyButton(clip)]),
  ...(clip.audio && clip.audio.takes > 1 ? [takeButton(clip)] : []));
  node.dataset.id = clip.id;

  node.onpointerdown = e => {
    e.stopPropagation();
    if (e.button !== 0) return;
    view.trackId = track.id;

    if (e.shiftKey) {       // shift-click adds the clip to the selection or takes it out
      toggleClip(clip.id);
      redraw();
      return;
    }

    const fade = (e.target as HTMLElement).dataset.fade;
    if (fade) return fadeDrag(e, clip, fade as 'fadeIn' | 'fadeOut');

    const edge = (e.target as HTMLElement).className;
    const resizing = edge === 'handle', trimming = edge === 'handle left';
    const switched = view.clipId !== clip.id;
    if (view.clipIds.has(clip.id)) view.clipId = clip.id;   // part of a selection: keep it and drag it all
    else selectClip(clip.id);
    document.querySelectorAll<HTMLElement>('.clip').forEach(c =>
      c.classList.toggle('selected', view.clipIds.has(c.dataset.id!)));

    // the clips this drag moves, with the number of the track each one sits on
    const moving = resizing || trimming ? [] : pickedClips();
    const nodeOf = (id: string) => document.querySelector<HTMLElement>(`.clip[data-id="${id}"]`)!;
    const lanes = () => [...document.querySelectorAll<HTMLElement>('.lane')];

    const grid = clipStep();
    const newLength = (dx: number) => Math.max(grid, snapToGrid(clip.start + clip.length + dx / pxPerBeat) - clip.start);   // the end goes on a grid line
    // the left edge can't go past the end. A sound file stops at its start, notes repeat.
    const newTrim = (dx: number) => Math.max(0, clip.audio ? clip.start - clip.offset : 0,
      Math.min(clip.start + clip.length - grid, snapToGrid(clip.start + dx / pxPerBeat)));
    // how far the whole selection moves, in beats and in tracks
    const laneAt = (y: number) => lanes().findIndex(l => {
      const box = l.getBoundingClientRect();
      return y >= box.top && y < box.bottom;
    });
    const shift = (dx: number) => Math.max(snapToGrid(clip.start + dx / pxPerBeat) - clip.start,
      -Math.min(...moving.map(m => m.clip.start)));
    const own = view.song.tracks.indexOf(track);    // now, a new song state mid-drag would make the track unknown
    const tracksDown = (y: number) => {
      const over = laneAt(y);
      if (over < 0) return 0;
      return Math.max(-Math.min(...moving.map(m => m.index)),
        Math.min(over - own, view.song.tracks.length - 1 - Math.max(...moving.map(m => m.index))));
    };

    drag(e, (dx, dy) => {
      if (resizing) node.style.width = `${newLength(dx) * pxPerBeat}px`;
      else if (trimming) {
        const edge = newTrim(dx);
        node.style.left = `${edge * pxPerBeat}px`;
        node.style.width = `${(clip.start + clip.length - edge) * pxPerBeat}px`;
        // the notes or waveform stay where they are, the edge just uncovers or hides them
        node.querySelector<HTMLElement>('.preview')!.style.left = `${(clip.start - edge) * pxPerBeat}px`;
      } else {
        const down = tracksDown(e.clientY + dy);
        document.body.classList.add('moving-clips');    // the clips staying put fade back so the moving ones stand out
        for (const m of moving) {
          const picture = nodeOf(m.clip.id);
          picture.classList.add('dragging');    // drawn over the other rows, in the color of the row it's over
          picture.style.setProperty('--track', view.song.tracks[m.index + down].color);
          picture.style.left = `${(m.clip.start + shift(dx)) * pxPerBeat}px`;
          const to = lanes()[m.index + down];
          picture.style.transform = `translateY(${to.getBoundingClientRect().top - lanes()[m.index].getBoundingClientRect().top}px)`;
        }
      }
    }, (dx, dy, up) => {
      document.body.classList.remove('moving-clips');
      if (Math.abs(dx) < 4 && Math.abs(dy) < 4) {
        for (const m of moving) nodeOf(m.clip.id).style.transform = '';
        if (moving.length > 1) { selectClip(clip.id); redraw(); }   // plain click on one of several: pick just it
        else if (switched && view.panel) redraw();                  // the panel shows the old clip
        return;
      }
      if (resizing) send('resizeClip', { clip: clip.id, length: newLength(dx), repeat: view.repeat });
      else if (trimming) send('trimClip', { clip: clip.id, start: newTrim(dx), repeat: view.repeat });
      else {
        const down = tracksDown(up.clientY);
        send('moveClips', { clips: moving.map(m => ({
          clip: m.clip.id, track: view.song.tracks[m.index + down].id, start: m.clip.start + shift(dx) })) });
      }
    });
  };

  node.oncontextmenu = e => {
    e.stopPropagation();
    view.trackId = track.id;
    const here = snapToGrid(clip.start + (e.clientX - node.getBoundingClientRect().left) / pxPerBeat);
    if (!view.clipIds.has(clip.id)) { selectClip(clip.id); redraw(); }
    const label = () => document.querySelector<HTMLElement>(`.clip[data-id="${clip.id}"] > span`)!;
    contextMenu(e, [
      ...(clip.audio ? [] : [['Open in piano roll', () => { view.panel = 'roll'; redraw(); }] as [string, () => void]]),
      ['Rename', () => rename(label(), clip.name, name => send('setClip', { clip: clip.id, name }))],
      ['Cut  (Ctrl+X)', clipActions.cut],
      ['Copy  (Ctrl+C)', clipActions.copy],
      ['Paste at play line  (Ctrl+V)', clipActions.paste],
      ['Duplicate  (Ctrl+D)', clipActions.duplicate],
      ['Copy to end of track', clipActions.duplicateToEnd],
      ['Split here', () => send('splitClip', { clip: clip.id, beat: here })],
      ...(clip.audio ? [
        [clip.audio.reversed ? 'Play forwards again' : 'Reverse', () => send('setClip', { clip: clip.id, reversed: !clip.audio!.reversed })],
        ['Crossfade with the clip before', () => send('crossfadeClip', { clip: clip.id, length: 0.5 })],
        [clip.audio.followTempo ? 'Stop following the song tempo' : 'Follow the song tempo', () => send('stretchClip', { clip: clip.id, followTempo: !clip.audio!.followTempo })],
        ['Pitch up a semitone', () => send('stretchClip', { clip: clip.id, pitch: clip.audio!.pitch + 1 })],
        ['Pitch down a semitone', () => send('stretchClip', { clip: clip.id, pitch: clip.audio!.pitch - 1 })],
        ...(clip.audio.pitch !== 0 ? [['Reset pitch', () => send('stretchClip', { clip: clip.id, pitch: 0 })] as [string, () => void]] : []),
      ] as [string, () => void][] : []),
      ['Join picked clips  (J)', clipActions.join],
      ['Delete  (Del)', clipActions.removeClips],     // picked from the clip's own menu, so the clip goes even with the piano roll open
    ]);
  };

  node.ondblclick = e => {
    e.stopPropagation();
    if ((e.target as HTMLElement).tagName === 'SPAN')
      return rename(e.target as HTMLElement, clip.name, name => send('setClip', { clip: clip.id, name }));
    if (clip.audio) return;     // nothing to edit inside a sound file yet
    view.panel = 'roll';
    redraw();
  };
  return node;
}

// a bar line behind a run of bars of one length, from this signature to the next
function barGrid(index: number) {
  const { signatures } = view.song;
  const from = signatures[index].beat, to = signatures[index + 1]?.beat;
  const px = view.pxPerBeat;
  return el('i', { className: 'bar-grid', style: `left:${from * px}px;`
    + (to === undefined ? 'right:0;' : `width:${(to - from) * px}px;`)
    + `background-size:${signatures[index].numerator * px}px 100%` });
}

function lane(track: Track, width: number) {
  // faint lines on every snap step when it's finer than a beat and still far enough apart to see
  const fine = clipStep() * view.pxPerBeat >= 6 ? Math.min(1, clipStep()) : 1;
  const node = el('div', {
    className: 'lane' + (track.frozen ? ' frozen' : ''),
    style: `width:${width}px;background-size:${fine * view.pxPerBeat}px 100%`,
    title: track.frozen ? 'Frozen. Unfreeze the track to edit its clips' : 'Click to move the play line, double-click to add a clip',
  }, ...view.song.signatures.map((_, i) => barGrid(i)), ...track.clips.map(c => clipBox(c, track)));

  node.dataset.track = track.id;        // the recording block finds its lane by this

  const beatAt = (e: MouseEvent) => (e.clientX - node.getBoundingClientRect().left) / view.pxPerBeat;

  node.onpointerdown = e => {
    if (e.button !== 0) return;
    if (e.shiftKey) return boxSelect(e);
    seek(snapToGrid(beatAt(e)));
    const switched = view.trackId !== track.id;
    view.trackId = track.id;
    if (switched) {
      document.querySelectorAll('.track-header').forEach((h, i) =>
        h.classList.toggle('selected', view.song.tracks[i].id === track.id));
      if (view.panel && view.panel !== 'roll') redraw();
    }
  };
  const addHere = (e: MouseEvent) => {
    const start = barStart(beatAt(e));
    clipActions.add(track.id, start, 2 * (nextBar(start) - start));
  };
  node.ondblclick = e => {
    if (track.audio || track.frozen) return;    // audio tracks get their clips from File > Import audio
    addHere(e);
  };
  node.oncontextmenu = e => {
    view.trackId = track.id;
    const here = Math.max(0, snapToGrid(beatAt(e)));
    contextMenu(e, [
      ...(track.audio || track.frozen ? [] : [['Add clip here', () => addHere(e)] as [string, () => void]]),
      ['Paste here  (Ctrl+V)', () => { seek(here); clipActions.paste(); }],
      ['Select all clips  (Ctrl+A)', () => { clipActions.selectAll(); redraw(); }],
      ['Add section marker here', () => send('addMarker', { beat: here, name: nextSection() })],
    ]);
  };
  return node;
}

const foldersAt = (index: number, width: number) =>
  view.song.folders.filter(f => f.at === index).map(f => folderRow(f, width));

// the beat under the mouse stays under it, or the one at the left edge for the buttons
export function zoomTimeline(factor: number, mouseX?: number) {
  const node = document.getElementById('timeline');
  const before = view.pxPerBeat;
  view.pxPerBeat = Math.max(4, Math.min(64, before * factor));
  const x = node && mouseX !== undefined ? Math.max(0, mouseX - node.getBoundingClientRect().left - HEADER_WIDTH) : 0;
  const beat = ((node?.scrollLeft ?? 0) + x) / before;
  redraw();
  const after = document.getElementById('timeline');
  if (after) after.scrollLeft = beat * view.pxPerBeat - x;
}

export function timeline() {
  const width = beatsShown() * view.pxPerBeat;

  const node = el('div', { id: 'timeline' },
    el('div', { className: 'line' },
      el('div', { className: 'corner tools' },
        addFolder(),
        iconButton(icon('snap'), 'Snap to the grid', () => { view.snap = !view.snap; redraw(); },
          { className: view.snap ? 'on' : '' }),
        gridPicker(),
        iconButton(icon('repeat'), 'Copy the notes when stretching a clip (off: leave the new part blank)', () => { view.repeat = !view.repeat; redraw(); },
          { className: view.repeat ? 'on' : '' }),
        iconButton(icon('zoomOut'), 'Zoom out (Ctrl+wheel)', () => zoomTimeline(1 / 1.5)),
        iconButton(icon('zoomIn'), 'Zoom in (Ctrl+wheel)', () => zoomTimeline(1.5))),
      ruler(width)),
    ...view.song.tracks.flatMap((t, i) => {
      const main = el('div', { className: 'line track-line' + (t.folder ? ' in-folder' : '') }, trackHeader(t), lane(t, width));
      const height = view.trackHeights.get(t.id);
      if (height) main.style.setProperty('--row', `${height}px`);
      const rows = [main, ...automationRows(t, width)];
      for (const row of rows) {
        row.style.setProperty('--track', t.color);
        // still drawn when folded away, so rows keep lining up with track numbers
        if (hidden(t)) row.classList.add('folded');
      }
      return [...foldersAt(i, width), ...rows];
    }),
    ...foldersAt(view.song.tracks.length, width),
    ...masterRows(width),
    el('div', { className: 'line' }, el('div', { className: 'corner' }, addAudio(), addTrack())),
    el('div', { id: 'playhead' }),
  );
  // the wheel pans along the song, Shift+wheel scrolls the tracks, Ctrl+wheel zooms
  node.onwheel = e => {
    if (e.deltaX) return;     // a touchpad swipe sideways already pans
    if (e.ctrlKey) { e.preventDefault(); return zoomTimeline(e.deltaY < 0 ? 1.25 : 0.8, e.clientX); }
    // over the track headers the wheel scrolls up and down the tracks, the normal way
    if ((e.target as HTMLElement).closest('.track-header, .folder-header, .corner')) return;
    e.preventDefault();
    if (e.shiftKey) node.scrollTop += e.deltaY;
    else node.scrollLeft += e.deltaY;
  };
  return node;
}
