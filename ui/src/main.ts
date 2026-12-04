import { pickPendingClips } from './actions';
import { listen, send } from './bridge';
import { el } from './dom';
import { effectsLibrary } from './effects';
import { home } from './home';
import { drawMeters } from './meters';
import { activeTab, panel } from './panel';
import { rollSpan } from './layers';
import { homeScroll } from './pianoRoll';
import { drawPlayhead, follow } from './playhead';
import { sideRail } from './sideRail';
import { drawRecording } from './take';
import { onKey } from './shortcuts';
import { timeline } from './timeline';
import { topBar } from './topBar';
import { newTrackPicked, pickNewTrack } from './trackHeader';
import { transportBar } from './transportBar';
import { clipTrack, isDrums, onRedraw, redraw, selectedClip, view } from './view';

const root = document.getElementById('app')!;
const banner = el('div', { id: 'error', hidden: true, onclick: () => { banner.hidden = true; } });
document.body.append(banner);

let rollClip = '';      // which clip the piano roll was last drawn for
let rollOrigin = 0;     // and the song beat at its left edge

const scrollOf = (id: string) => {
  const node = document.getElementById(id);
  return { x: node?.scrollLeft ?? 0, y: node?.scrollTop ?? 0 };
};

function restore(id: string, to: { x: number; y: number }) {
  const node = document.getElementById(id);
  if (node) { node.scrollLeft = to.x; node.scrollTop = to.y; }
}

// Rebuilds the whole screen but keeps scroll positions.
function draw() {
  if (view.home) { root.replaceChildren(home()); return; }

  const timelineAt = scrollOf('timeline'), rollAt = scrollOf('roll-scroll'), listAt = scrollOf('instrument-list');
  const categoriesAt = scrollOf('instrument-categories'), loopListAt = scrollOf('loop-list');
  const effectsAt = scrollOf('effects'), libraryAt = scrollOf('library-list');
  const toolsAt = document.querySelector('.roll-tools')?.scrollTop ?? 0;

  const middle = el('div', { id: 'middle' }, timeline(), sideRail());
  const workspace = el('div', { id: 'workspace' }, middle, ...(view.panel ? [panel(view.panel)] : []));
  const shown = view.panel && activeTab(view.panel);
  const library = (shown === 'effects' || shown === 'master') && view.libraryOpen ? [effectsLibrary()] : [];
  root.replaceChildren(topBar(), el('div', { id: 'body' }, workspace, ...library), transportBar());
  for (const warning of [view.song.audioError, view.song.instrumentError])
    if (warning) root.prepend(el('div', { className: 'warning', textContent: warning }));

  restore('timeline', timelineAt);
  restore('instrument-list', listAt);
  restore('instrument-categories', categoriesAt);
  restore('loop-list', loopListAt);
  restore('effects', effectsAt);
  restore('library-list', libraryAt);
  const tools = document.querySelector('.roll-tools');
  if (tools) tools.scrollTop = toolsAt;

  const clip = selectedClip();
  const rollShown = !!document.getElementById('roll-scroll') && !!clip;
  if (rollShown) {
    const drums = isDrums(clipTrack()), own = clip!.start - clip!.offset;
    const origin = drums ? own : rollSpan(clip!).origin;     // layers can move the left edge, keep the same spot in view
    restore('roll-scroll', rollClip === clip!.id ? { x: rollAt.x + (rollOrigin - origin) * view.rollZoom, y: rollAt.y }
      : { x: (own - origin) * view.rollZoom, y: drums ? 0 : homeScroll(clip!) });
    rollOrigin = origin;
  }
  rollClip = rollShown ? clip!.id : '';
  drawPlayhead();
}

listen('state', song => {
  // Another song: ids start over in every song, so what was picked, folded or resized means nothing now
  if (view.song && song.loaded !== view.song.loaded) {
    view.clipId = view.trackId = view.armed = '';
    for (const set of [view.clipIds, view.picked, view.collapsed, view.lanesOpen]) set.clear();
    view.trackHeights.clear();
    view.extraLanes.clear();
  }
  // clips that are gone (undone, deleted) can't stay picked, or Del and Cut would fail on them
  const ids = new Set(song.tracks.flatMap(t => t.clips.map(c => c.id)));
  for (const id of view.clipIds) if (!ids.has(id)) view.clipIds.delete(id);

  view.song = song;
  if (pickNewTrack && song.tracks.length) {
    newTrackPicked();
    const added = song.tracks[song.tracks.length - 1];
    view.trackId = added.id;
    if (!added.audio) view.panel = 'instrument';
  }
  pickPendingClips();
  draw();
});

listen('transport', t => {
  if (!view.song) { send('ready'); return; }     // first state may have been sent too early
  view.beat = t.beat;
  view.playing = t.playing;

  if (t.recording !== view.recording) {      // the record button lights up on the track
    view.recording = t.recording;
    redraw();
  }

  const clock = document.getElementById('clock');
  if (clock)
    clock.textContent = `${String(Math.floor(t.seconds / 60)).padStart(2, '0')}:${(t.seconds % 60).toFixed(1).padStart(4, '0')}`;
  follow();
  drawPlayhead();
  drawMeters(t.levels);
  drawRecording(t.micLevel);
});

// hummed notes go into the selected track, in the song's key
listen('humNotes', hummed => send('addHummed', { ...hummed, track: view.trackId, root: view.keyRoot, minor: view.minor }));

listen('songs', ({ folders, songs, templates }) => {
  view.templates = templates;
  view.songFolders = folders;
  view.songs = songs;
  if (!folders.includes(view.songFolder)) view.songFolder = '';     // the open folder was deleted
  draw();
});

// a song was picked with Open other file, so the song picker can go
listen('opened', () => { view.home = false; draw(); });

// errors go away by themselves after a while, or right away when clicked
let bannerTimer = 0;
listen('error', message => {
  banner.textContent = `${message}  (click to close)`;
  banner.hidden = false;
  clearTimeout(bannerTimer);
  bannerTimer = window.setTimeout(() => { banner.hidden = true; }, 8000);
});

window.addEventListener('keydown', e => { if (!view.home) onKey(e); });   // no editing keys on the song picker

onRedraw(draw);
send('ready');
send('listSongs');
