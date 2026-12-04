// Things that only matter to the screen. The song itself lives in the engine.
import type { Clip, SavedSong, SongState, Track } from './types';

export type Panel = '' | 'instrument' | 'chords' | 'effects' | 'roll' | 'master' | 'mixer' | 'loops';

export const view = {
  song: undefined as unknown as SongState,
  recording: '',              // id of the track being recorded
  recordFrom: 0,              // beat the take starts at, the count-in plays before it
  take: [] as { beat: number; level: number }[],      // how loud the microphone was along the take, in dB
  home: true,                 // showing the song picker instead of the editor
  songs: [] as SavedSong[],   // what the song picker lists
  templates: [] as string[],  // saved setups a new song can start from
  songFolders: [] as string[],// the picker's folders
  songFolder: '',             // the picker folder that's open, '' shows them all
  renaming: '',               // the picker folder being renamed
  pxPerBeat: 16,
  snap: true,
  clipGrid: 1,                // timeline snap step in beats, 0 means one bar
  repeat: false,              // true: stretching a note clip copies its notes into the new part, false: leaves it blank
  snapSize: 0.25,             // beats, used in the piano roll
  rollZoom: 48,               // pixels per beat in the piano roll
  rollTool: 'draw' as 'select' | 'draw' | 'velocity' | 'erase',   // what dragging does in the piano roll
  noteLength: 0.5,            // length of the next note you draw
  drumStep: 0.25,             // beats per square in the drum grid
  drumVelocity: 100,          // how hard new drum hits are
  picked: new Set<string>(),  // selected notes, see noteKey
  clipId: '',                 // the clip you clicked last, the one the piano roll shows
  clipIds: new Set<string>(), // every selected clip, clipId is one of them
  ghosts: new Set<string>(),  // tracks shown dimmed behind the piano roll's notes
  trackId: '',                // selected track
  panel: '' as Panel,
  panelHeight: 380,
  keyRoot: 0,                 // 0 = C
  minor: false,
  chordStyle: 'Full Chord',
  pianoOctave: 4,             // the C that the computer keyboard piano starts on
  search: '',                 // instrument search box
  family: '',                 // instrument category picked on the left
  effectSearch: '',           // effects library search box
  loopGroup: '',              // loops panel folder picked on the left, '' is the first one
  effectCategory: '',         // effects library category chip, '' is All
  libraryOpen: true,          // the effects library on the right side of the screen
  lanesOpen: new Set<string>(),              // tracks showing automation
  extraLanes: new Map<string, string[]>(),   // lanes added but with no line drawn yet
  armed: '',                  // the automation lane ready to record, "track/knob key"
  trackHeights: new Map<string, number>(),   // rows dragged taller or shorter, in pixels
  collapsed: new Set<string>(),              // folders folded shut
  playing: false,
  beat: 0,
};

// the colours offered in a track's menu, the engine hands out the same ones to new tracks
export const TRACK_COLORS = ['#ff8a1f', '#9b6bf2', '#d6458a', '#9fd35c', '#4fc4ae', '#5aa0f0', '#e6c34a', '#ef6a5c'];

export let redraw = () => {};
export function onRedraw(fn: () => void) { redraw = fn; }

export function selectedClip(): Clip | undefined {
  return view.song.tracks.flatMap(t => t.clips).find(c => c.id === view.clipId);
}

export function selectedTrack(): Track | undefined {
  return view.song.tracks.find(t => t.id === view.trackId);
}

// the track the selected clip sits on
export function clipTrack(): Track | undefined {
  return view.song.tracks.find(t => t.clips.some(c => c.id === view.clipId));
}

// bank 128 is where drum kits live
export function isDrums(track: Track | undefined) {
  return view.song.instruments.find(i => i.id === track?.instrument)?.bank === 128;
}

export function selectClip(id: string) {
  if (view.clipId !== id) view.picked.clear();
  view.clipId = id;
  view.clipIds = new Set([id]);
}

// shift-click: add the clip to the selection, or take it out again
export function toggleClip(id: string) {
  if (view.clipIds.delete(id)) {
    if (view.clipId === id) view.clipId = [...view.clipIds].pop() ?? '';
  } else {
    view.picked.clear();
    view.clipIds.add(id);
    view.clipId = id;
  }
}

// every selected clip with the track it sits on, in track order
export function pickedClips() {
  return view.song.tracks.flatMap((track, index) =>
    track.clips.filter(clip => view.clipIds.has(clip.id)).map(clip => ({ clip, track, index })));
}

// how far apart the timeline's snap lines are, in beats
export function clipStep() {
  return view.clipGrid || view.song.beatsPerBar;
}

// the timeline's snap: to the grid step, or to the nearest bar when the grid is "Bar" (bars can differ in length)
export function snapToGrid(value: number) {
  if (!view.snap) return value;
  return view.clipGrid ? Math.round(value / view.clipGrid) * view.clipGrid : nearestBar(value);
}

export function snapped(value: number, step: number) {
  return view.snap ? Math.round(value / step) * step : value;
}

// Bars follow the time signatures: a signature change starts a new run of bars of its own length.
function signatureAt(beat: number) {
  const { signatures } = view.song;
  return [...signatures].reverse().find(s => s.beat <= beat + 0.001) ?? signatures[0];
}

export function barStart(beat: number) {
  const s = signatureAt(beat);
  return s.beat + Math.floor((beat - s.beat) / s.numerator + 0.001) * s.numerator;
}

// the first beat of the bar after the one this beat is in
export function nextBar(beat: number) {
  const start = barStart(beat);
  return start + signatureAt(start).numerator;
}

// the first beat of the bar before this beat (this beat's own bar if it's partway in)
export function prevBar(beat: number) {
  const start = barStart(beat);
  return start < beat - 0.001 ? start : start > 0 ? barStart(start - 0.001) : 0;
}

export function nearestBar(beat: number) {
  const start = barStart(beat), next = nextBar(beat);
  return beat - start < next - beat ? start : next;
}

// bars before this beat, plus one
export function barNumber(beat: number) {
  const { signatures } = view.song;
  let count = 0;
  signatures.forEach((s, i) => {
    const end = Math.min(beat, signatures[i + 1]?.beat ?? Infinity);
    if (end > s.beat) count += Math.floor((end - s.beat) / s.numerator + 0.001);
  });
  return count + 1;
}