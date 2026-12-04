// Piano roll layers: other tracks' notes shown dimmed behind the clip you're editing.
import { button, el } from './dom';
import { contentLength } from './notes';
import type { Clip, Track } from './types';
import { isDrums, redraw, selectClip, selectedClip, view } from './view';

// the clip on this track that overlaps the clip you're editing the most, if any
function clipUnder(track: Track, clip: Clip): Clip | undefined {
  const overlap = (c: Clip) => Math.min(c.start + c.length, clip.start + clip.length) - Math.max(c.start, clip.start);
  return track.clips.filter(c => !c.audio && overlap(c) > 0).sort((a, b) => overlap(b) - overlap(a))[0];
}

// switch layers without the roll moving: same pitches, same spot in the song
function switchTo(track: Track, clip: Clip) {
  const old = selectedClip()!, roll = document.getElementById('roll-scroll')!;
  const x = roll.scrollLeft + (old.start - old.offset - (clip.start - clip.offset)) * view.rollZoom, y = roll.scrollTop;
  selectClip(clip.id);
  view.trackId = track.id;
  redraw();
  document.getElementById('roll-scroll')!.scrollTo(x, y);     // the new roll; the browser keeps x in range
}

const layerTracks = () => view.song.tracks.filter(t => !t.audio && !isDrums(t));

// The list of tracks: the eye shows one as a ghost, the name makes it the layer you edit.
export function layerList(active: Clip) {
  const chips = layerTracks().map(track => {
    const here = clipUnder(track, active);
    const isActive = track.clips.includes(active);
    const eye = button(view.ghosts.has(track.id) ? '◉' : '○', () => {
      if (!view.ghosts.delete(track.id)) view.ghosts.add(track.id);
      redraw();
    }, { disabled: isActive, title: 'Show this track behind the notes' });
    const name = button(track.name, () => switchTo(track, here!),
      { disabled: !here, className: isActive ? 'on' : '', title: here ? 'Edit this track' : 'No clip here' });
    name.style.borderLeft = `5px solid ${track.color}`;
    return el('div', { className: 'row layer' }, eye, name);
  });
  return el('section', { className: 'group' }, el('h4', { textContent: 'Layers' }), ...chips);
}

// Dimmed notes for every ghosted track, placed to line up with the clip you're editing.
// Clicking one switches to that track.
export function ghostNotes(active: Clip, top: (pitch: number) => number, rowHeight: number) {
  const first = active.start - active.offset;
  const end = contentLength(active);
  return layerTracks().filter(t => view.ghosts.has(t.id) && !t.clips.includes(active)).flatMap(track =>
    track.clips.filter(c => !c.audio).flatMap(clip => {
      const origin = clip.start - clip.offset;
      return clip.notes.flatMap(n => {
        const beat = origin + n.start;       // where it sits in the song
        if (beat < clip.start || beat >= clip.start + clip.length) return [];     // outside the part of the clip you hear
        const at = beat - first;
        if (at < 0 || at >= end) return [];
        const node = el('div', { className: 'ghost-note', title: `${track.name}: click to edit this track` });
        node.style.cssText = `left:${at * view.rollZoom}px;width:${Math.max(3, n.length * view.rollZoom - 1)}px;`
          + `top:${top(n.pitch)}px;height:${rowHeight - 1}px;background:${track.color}`;
        node.onpointerdown = e => { e.stopPropagation(); switchTo(track, clip); };
        return [node];
      });
    }));
}
