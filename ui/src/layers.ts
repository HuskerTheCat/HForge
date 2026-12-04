// Piano roll layers: other tracks' notes shown dimmed behind the clip you're editing.
import { button, el } from './dom';
import { contentLength } from './notes';
import type { Clip, Track } from './types';
import { clipTrack, isDrums, redraw, selectClip, selectedClip, view } from './view';

// the clip on this track that overlaps the clip you're editing the most, if any
function clipUnder(track: Track, clip: Clip): Clip | undefined {
  const overlap = (c: Clip) => Math.min(c.start + c.length, clip.start + clip.length) - Math.max(c.start, clip.start);
  return track.clips.filter(c => !c.audio && overlap(c) > 0).sort((a, b) => overlap(b) - overlap(a))[0];
}

// switch layers without the roll moving: same pitches, same spot in the song.
// The layer you leave stays shown, so the roll never gets shorter under you.
function switchTo(track: Track, clip: Clip) {
  const roll = document.getElementById('roll-scroll')!, x = roll.scrollLeft, y = roll.scrollTop;
  const origin = rollSpan(selectedClip()!).origin, left = clipTrack()!;
  if (left.id !== track.id) view.ghosts.add(left.id);
  selectClip(clip.id);
  view.trackId = track.id;
  redraw();
  document.getElementById('roll-scroll')!.scrollTo(x + (origin - rollSpan(clip).origin) * view.rollZoom, y);
}

const layerTracks = () => view.song.tracks.filter(t => !t.audio && !isDrums(t));

// the tracks laid over each other in the roll: the ghosted ones plus the one you're editing, or none without ghosts
function overlaid(active: Clip) {
  const tracks = layerTracks();
  if (!tracks.some(t => view.ghosts.has(t.id) && !t.clips.includes(active))) return [];
  return tracks.filter(t => view.ghosts.has(t.id) || t.clips.includes(active));
}

// The stretch of the song the roll covers: the clip you're editing and every clip laid over it.
export function rollSpan(active: Clip) {
  const clips = [active, ...overlaid(active).flatMap(t => t.clips.filter(c => !c.audio))];
  const origin = Math.min(...clips.map(c => c.start - c.offset));
  const length = Math.max(...clips.map(c => c.start - c.offset + contentLength(c))) - origin;
  return { origin, length, layered: clips.length > 1 };
}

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

// Dimmed notes for every layered clip but the one you're editing, where they sit in the song.
// Clicking one switches to its clip.
export function ghostNotes(active: Clip, top: (pitch: number) => number, rowHeight: number) {
  const { origin } = rollSpan(active);
  return overlaid(active).flatMap(track =>
    track.clips.filter(c => !c.audio && c !== active).flatMap(clip =>
      clip.notes.flatMap(n => {
        const beat = clip.start - clip.offset + n.start;       // where it sits in the song
        if (beat < clip.start || beat >= clip.start + clip.length) return [];     // outside the part of the clip you hear
        const at = beat - origin;
        const node = el('div', { className: 'ghost-note', title: `${track.name}: click to edit this track` });
        node.style.cssText = `left:${at * view.rollZoom}px;width:${Math.max(3, n.length * view.rollZoom - 1)}px;`
          + `top:${top(n.pitch)}px;height:${rowHeight - 1}px;background:${track.color}`;
        node.onpointerdown = e => { e.stopPropagation(); switchTo(track, clip); };
        return [node];
      })));
}
