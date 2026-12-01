// Folder rows on the timeline: a header that groups the tracks under it, and collapses them.
import { send } from './bridge';
import { button, el, iconButton } from './dom';
import { icon } from './icons';
import type { Folder, Track } from './types';
import { redraw, view } from './view';

export const addFolder = () => button('+ Add folder', () => send('addFolder'), { className: 'add-track' });

export const tracksIn = (folder: Folder) => view.song.tracks.filter(t => t.folder === folder.id);

// hidden when its folder is collapsed
export const hidden = (track: Track) => !!track.folder && view.collapsed.has(track.folder);

function folderMenu(folder: Folder) {
  const item = (label: string, run: () => void) =>
    button(label, () => { (document.activeElement as HTMLElement)?.blur(); run(); });
  return el('div', { className: 'menu more' },
    iconButton(icon('more'), 'Folder menu', () => {}),
    el('div', { className: 'menu-items' },
      item('Delete folder, keep its tracks', () => send('removeFolder', { folder: folder.id, keepTracks: true })),
      item('Delete folder and its tracks', () => send('removeFolder', { folder: folder.id, keepTracks: false }))));
}

function folderHeader(folder: Folder) {
  const set = (change: object) => send('setFolder', { folder: folder.id, ...change });
  const open = !view.collapsed.has(folder.id);
  const toggle = () => {
    if (!view.collapsed.delete(folder.id)) view.collapsed.add(folder.id);
    redraw();
  };
  const name = el('input', { className: 'track-name', value: folder.name, title: 'Folder name' });
  name.onchange = () => set({ name: name.value });

  return el('div', { className: 'folder-header' },
    button(open ? '▾' : '▸', toggle, { className: 'fold', title: open ? 'Collapse' : 'Expand' }),
    name,
    iconButton(icon('mute'), 'Mute everything in the folder', () => set({ mute: !folder.mute }), { className: folder.mute ? 'on' : '' }),
    iconButton(icon('solo'), 'Solo the folder', () => set({ solo: !folder.solo }), { className: folder.solo ? 'on' : '' }),
    folderMenu(folder));
}

// collapsed: a thin picture of every clip inside, in its track's colour
function summary(folder: Folder, width: number) {
  const lane = el('div', { className: 'folder-lane', style: `width:${width}px` });
  if (view.collapsed.has(folder.id))
    for (const track of tracksIn(folder))
      for (const clip of track.clips)
        lane.append(el('i', { style: `left:${clip.start * view.pxPerBeat}px;width:${clip.length * view.pxPerBeat}px;background:${track.color}` }));
  return lane;
}

export function folderRow(folder: Folder, width: number) {
  const row = el('div', { className: 'line folder-line' }, folderHeader(folder), summary(folder, width));
  row.dataset.folder = folder.id;
  return row;
}
