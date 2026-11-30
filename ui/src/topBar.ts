import { send } from './bridge';
import { button, el, iconButton } from './dom';
import { icon } from './icons';
import { clipActions } from './actions';
import { view } from './view';

function menu(label: string, items: [string, () => void][]) {
  const list = el('div', { className: 'menu-items' },
    ...items.map(([text, run]) => button(text, () => { run(); (document.activeElement as HTMLElement)?.blur(); })));
  return el('div', { className: 'menu' }, button(label, () => {}), list);
}

export function topBar() {
  const { song } = view;
  return el('header', {},
    el('strong', { className: 'logo', textContent: 'HForge' }),
    button('Home', () => { view.home = true; send('listSongs'); }),
    menu('File', [
      ['New', () => send('newSong')],
      ['Open…', () => send('open')],
      ['Save  (Ctrl+S)', () => send('save')],
      ['Save as…', () => send('saveAs')],
      ['Import MIDI…', () => send('importMidi')],
      ['Import audio…', () => send('importAudio', { track: view.trackId, start: view.beat })],
      ['Export WAV…', () => send('exportWav')],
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
    el('button', { className: 'accent export', onclick: () => send('exportWav') }, icon('down'), 'Export'),
  );
}
