import { send } from './bridge';
import { button, el, iconButton } from './dom';
import { icon, logo } from './icons';
import { clipActions } from './actions';
import { view } from './view';

function menu(trigger: string | HTMLElement, items: [string, () => void][], className = 'menu') {
  const list = el('div', { className: 'menu-items' },
    ...items.map(([text, run]) => button(text, () => { run(); (document.activeElement as HTMLElement)?.blur(); })));
  return el('div', { className }, typeof trigger === 'string' ? button(trigger, () => {}) : trigger, list);
}

export function topBar() {
  const { song } = view;
  return el('header', {},
    logo(),
    button('Home', () => { view.home = true; send('listSongs'); }),
    menu('File', [
      ['New', () => send('newSong')],
      ['Open…', () => send('open')],
      ['Save  (Ctrl+S)', () => send('save')],
      ['Save as…', () => send('saveAs')],
      ['Import MIDI…', () => send('importMidi')],
      ['Import audio…', () => send('importAudio', { track: view.trackId, start: view.beat })],
      ['Export WAV…', () => send('exportWav')],
      ['Export FLAC…', () => send('exportFlac')],
      ['Export MP3…', () => send('exportMp3')],
    ]),
    menu('Edit', [
      ['Split clip at playhead  (S)', clipActions.split],
      ['Duplicate clip  (Ctrl+D)', clipActions.duplicate],
      ['Delete  (Del)', clipActions.remove],
    ]),
    menu('Settings', [
      ['Audio…', () => send('audioSettings')],
      ['Instruments folder', () => send('openInstruments')],
      ['Scan for plugins', () => send('scanPlugins')],
      ['Plugins folder', () => send('openPluginsFolder')],
    ]),
    iconButton(icon('undo'), 'Undo (Ctrl+Z)', () => send('undo'), { disabled: !song.canUndo }),
    iconButton(icon('redo'), 'Redo (Ctrl+Y)', () => send('redo'), { disabled: !song.canRedo }),
    el('span', { className: 'song-name', textContent: song.name + (song.unsaved ? ' •' : '') }),
    menu(el('button', { className: 'accent export' }, icon('down'), 'Export'), [
      ['WAV  (full quality)', () => send('exportWav')],
      ['FLAC  (smaller, same quality)', () => send('exportFlac')],
      ['MP3  (smallest, works everywhere)', () => send('exportMp3')],
    ], 'menu more'),
  );
}
