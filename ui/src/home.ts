// The start screen: make a new song or pick one from Music\HForge.
import { send } from './bridge';
import { button, el } from './dom';
import { icon } from './icons';
import type { SavedSong } from './types';
import { view } from './view';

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

export function home() {
  const { songs } = view;
  const list = songs.length
    ? [
        el('h2', { textContent: 'Recent' }),
        el('div', { className: 'recent' }, ...songs.slice(0, 3).map(s => songButton(s, 'song-card'))),
        el('h2', { textContent: 'All songs' }),
        el('div', { className: 'song-list' }, ...songs.map(s => songButton(s, 'song-row'))),
      ]
    : [el('p', { className: 'empty', textContent: 'No songs yet. Make a new one and save it, it shows up here.' })];

  return el('main', { id: 'home' },
    el('div', { className: 'home-top' },
      el('strong', { className: 'logo', textContent: 'HForge' }),
      el('h1', { textContent: 'Songs' }),
      button('Open other file…', () => leave('open')),
      button('+ New song', () => leave('newSong'), { className: 'accent' })),
    ...list);
}
