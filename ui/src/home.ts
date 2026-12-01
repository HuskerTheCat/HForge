// The start screen: make a new song or pick one from Music\HForge.
import { send } from './bridge';
import { button, contextMenu, el, iconButton } from './dom';
import { icon, logo } from './icons';
import type { SavedSong } from './types';
import { redraw, view } from './view';

// the editor shows up again once the engine sends the new song back
function leave(command: string, args: object = {}) {
  view.home = false;
  send(command, args);
}

const when = (song: SavedSong) =>
  new Date(song.changed).toLocaleString([], { dateStyle: 'medium', timeStyle: 'short' });

function songButton(song: SavedSong, className: string) {
  return el('button', { className, onclick: () => leave('openSong', { path: song.path }) },
    icon('note'),
    el('span', {}, el('strong', { textContent: song.name }), el('small', { textContent: when(song) })));
}

// the song that's open has changes that aren't on disk, which also covers one brought back after a crash
function unsavedSong() {
  const { song } = view;
  return el('button', { className: 'song-card unsaved', onclick: () => { view.home = false; redraw(); } },
    icon('note'),
    el('span', {}, el('strong', { textContent: `Continue ${song.name}` }),
      el('small', { textContent: 'Has changes that aren’t saved yet' })));
}

const moveSong = (path: string, folder: string) => send('moveSong', { path, folder });

// drop a dragged song on the element to put it in that folder ('' takes it out of its folder)
function dropSongsOn(node: HTMLElement, folder: string) {
  node.ondragover = e => { e.preventDefault(); node.classList.add('over'); };
  node.ondragleave = () => node.classList.remove('over');
  node.ondrop = e => {
    e.preventDefault();
    node.classList.remove('over');
    moveSong(e.dataTransfer!.getData('text/plain'), folder);
  };
}

type Format = 'wav' | 'flac' | 'mp3' | 'mid' | 'stems';
const FORMATS: [Format, string][] = [
  ['wav', 'WAV (full quality)'],
  ['flac', 'FLAC (smaller, same quality)'],
  ['mp3', 'MP3 (smallest, works everywhere)'],
  ['mid', 'MIDI (just the notes)'],
  ['stems', 'Stems (a WAV for every track, in a folder)'],
];

// the song being exported from the picker, while its window is up
let exporting: { song: SavedSong; name: string; format: Format } | undefined;

function exportBox(job: NonNullable<typeof exporting>) {
  const close = () => { exporting = undefined; redraw(); };
  const name = el('input', { className: 'folder-name', value: job.name, title: 'File name' });
  name.oninput = () => { job.name = name.value; };
  const cover = el('div', { className: 'cover', onclick: (e: MouseEvent) => { if (e.target === cover) close(); } },
    el('div', { className: 'export-box' },
      el('h3', { textContent: `Export ${job.song.name}` }),
      name,
      el('div', { className: 'formats' }, ...FORMATS.map(([format, label]) =>
        button(label, () => { job.format = format; redraw(); }, { className: job.format === format ? 'on' : '' }))),
      el('div', { className: 'actions' },
        button('Cancel', close),
        button('Export...', () => {
          if (!job.name.trim()) return;
          send('exportSong', { path: job.song.path, name: job.name.trim(), format: job.format });
          close();
        }, { className: 'accent' }))));
  return cover;
}

function songRow(song: SavedSong) {
  const places: [string, () => void][] = [
    ['Export...', () => { exporting = { song, name: song.name, format: 'wav' }; redraw(); }],
    ...view.songFolders
      .filter(f => f !== song.folder)
      .map((f): [string, () => void] => [`Move to ${f}`, () => moveSong(song.path, f)]),
  ];
  if (song.folder) places.push(['Take out of folder', () => moveSong(song.path, '')]);

  const row = el('div', { className: 'song-row', draggable: true }, songButton(song, 'song-open'),
    iconButton(icon('more'), 'Song menu', e => contextMenu(e, places)));
  row.ondragstart = e => e.dataTransfer!.setData('text/plain', song.path);
  return row;
}

// the folder's name as a box, Enter keeps the new name and Esc leaves it
function renameBox(name: string) {
  const input = el('input', { className: 'folder-name', value: name, title: 'Folder name' });
  // A redraw takes the box out of the page, which also counts as it losing focus. By then it's no longer
  // on the page and view.renaming says whether a new box is already in its place, so it's left alone.
  const finish = () => {
    if (!input.isConnected || view.renaming !== name) return;
    view.renaming = '';
    const to = input.value.trim();
    if (to && to !== name) send('renameSongFolder', { from: name, to });
    redraw();
  };
  input.onkeydown = e => {
    if (e.key === 'Enter') finish();
    if (e.key === 'Escape') { view.renaming = ''; redraw(); }
  };
  input.onblur = () => setTimeout(finish);
  setTimeout(() => { input.focus(); input.select(); });
  return el('div', { className: 'song-open' }, icon('folder'), input);
}

function folderRow(name: string) {
  const count = view.songs.filter(s => s.folder === name).length;
  const open = el('button', { className: 'song-open', onclick: () => { view.songFolder = name; redraw(); } },
    icon('folder'),
    el('span', {}, el('strong', { textContent: name }), el('small', { textContent: `${count} ${count === 1 ? 'song' : 'songs'}` })));
  const menu: [string, () => void][] = [
    ['Rename', () => { view.renaming = name; redraw(); }],
    ['Delete folder, keep its songs', () => send('removeSongFolder', { name })],
  ];
  const row = el('div', { className: 'song-row' }, view.renaming === name ? renameBox(name) : open,
    iconButton(icon('more'), 'Folder menu', e => contextMenu(e, menu)));
  dropSongsOn(row, name);
  return row;
}

function addFolder() {
  let name = 'New folder';
  for (let n = 2; view.songFolders.includes(name); n++) name = `New folder ${n}`;
  view.renaming = name;
  send('addSongFolder', { name });
}

function backButton() {
  const back = button('< All songs', () => { view.songFolder = ''; redraw(); });
  dropSongsOn(back, '');
  return back;
}

export function home() {
  const { songs, songFolders, songFolder } = view;
  const inFolder = songs.filter(s => s.folder === songFolder);
  const list = songFolder
    ? [inFolder.length
        ? el('div', { className: 'song-list' }, ...inFolder.map(songRow))
        : el('p', { className: 'empty', textContent: 'Nothing in here yet. Drag a song onto the folder, or use its ... menu.' })]
    : [
        ...(songs.length ? [
          el('h2', { textContent: 'Recent' }),
          el('div', { className: 'recent' }, ...songs.slice(0, 3).map(s => songButton(s, 'song-card'))),
        ] : []),
        ...(songFolders.length ? [
          el('h2', { textContent: 'Folders' }),
          el('div', { className: 'song-list' }, ...songFolders.map(folderRow)),
        ] : []),
        ...(inFolder.length ? [
          el('h2', { textContent: 'Songs' }),
          el('div', { className: 'song-list' }, ...inFolder.map(songRow)),
        ] : []),
        ...(songs.length ? [] : [el('p', { className: 'empty', textContent: 'No songs yet. Make a new one and save it, it shows up here.' })]),
      ];

  return el('main', { id: 'home' },
    el('div', { className: 'home-top' },
      logo(),
      ...(songFolder ? [backButton()] : []),
      el('h1', { textContent: songFolder || 'Songs' }),
      button('Open other file…', () => send('open')),     // the screen only leaves when a song actually opens
      ...(songFolder ? [] : [button('+ Add folder', addFolder)]),
      ...(view.templates.length ? [button('From template', e => contextMenu(e, view.templates.map((name): [string, () => void] =>
        [name, () => leave('newFromTemplate', { name })])))] : []),
      button('+ New song', () => leave('newSong'), { className: 'accent' })),
    ...(view.song?.unsaved ? [unsavedSong()] : []),     // no song yet while the first state is on its way
    ...list,
    ...(exporting ? [exportBox(exporting)] : []));
}
