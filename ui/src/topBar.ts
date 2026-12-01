import { send } from './bridge';
import { button, el, iconButton } from './dom';
import { icon, logo } from './icons';
import { clipActions } from './actions';
import { showShortcuts } from './shortcutList';
import { redraw, view } from './view';

function menu(trigger: string | HTMLElement, items: [string, () => void][], className = 'menu') {
  const list = el('div', { className: 'menu-items' },
    ...items.map(([text, run]) => button(text, () => { run(); (document.activeElement as HTMLElement)?.blur(); })));
  return el('div', { className }, typeof trigger === 'string' ? button(trigger, () => {}) : trigger, list);
}

// click to rename. A song that was never saved has no name yet, so clicking saves it.
function songName(saved: boolean, label: string) {
  const name = view.song.name;
  if (!saved) return button(label, () => send('saveAs'), { className: 'song-name', title: 'Save the song to name it' });
  const input = el('input', { className: 'track-name', value: name, title: 'Click to rename the song' });
  input.onkeydown = e => {
    if (e.key === 'Escape') input.value = name;
    if (e.key === 'Enter' || e.key === 'Escape') input.blur();
  };
  input.onchange = () => send('renameSong', { name: input.value });
  return el('div', { className: 'song-name' }, input);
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
      ['Save as template…', () => send('saveTemplate')],
      ['Import MIDI…', () => send('importMidi')],
      ['Import audio…', () => send('importAudio', { track: view.trackId, start: view.beat })],
    ]),
    menu('Edit', [
      ['Undo  (Ctrl+Z)', () => send('undo')],
      ['Redo  (Ctrl+Y)', () => send('redo')],
      ['Cut clips  (Ctrl+X)', clipActions.cut],
      ['Copy clips  (Ctrl+C)', clipActions.copy],
      ['Paste clips  (Ctrl+V)', clipActions.paste],
      ['Duplicate clips  (Ctrl+D)', clipActions.duplicate],
      ['Split clip at playhead  (S)', clipActions.split],
      ['Join clips  (J)', clipActions.join],
      ['Select all clips  (Ctrl+A)', () => { clipActions.selectAll(); redraw(); }],
      ['Delete  (Del)', clipActions.remove],
      ['Keyboard shortcuts', showShortcuts],
    ]),
    menu('Settings', [
      ['Use Windows default audio', () => send('useDefaultAudio')],
      ['Audio…', () => send('audioSettings')],
      ['Calibrate microphone…', () => send('calibrateMic')],
      [`Count-in before recording: ${['off', '1 bar', '2 bars'][song.countIn]}  (click to change)`,
        () => send('setSong', { countIn: (song.countIn + 1) % 3 })],
      ['Instruments folder', () => send('openInstruments')],
      ['Scan for plugins', () => send('scanPlugins')],
      ['Plugins folder', () => send('openPluginsFolder')],
    ]),
    button('Hear note', () => send('hearNote')),     // opens or closes the popup that names the note you hum
    iconButton(icon('undo'), 'Undo (Ctrl+Z)', () => send('undo'), { disabled: !song.canUndo }),
    iconButton(icon('redo'), 'Redo (Ctrl+Y)', () => send('redo'), { disabled: !song.canRedo }),
    songName(song.saved, song.name + (song.unsaved ? ' •' : '')),
    menu(el('button', { className: 'accent export' }, icon('down'), 'Export'), [
      ['WAV  (full quality)', () => send('exportWav')],
      ['FLAC  (smaller, same quality)', () => send('exportFlac')],
      ['MP3  (smallest, works everywhere)', () => send('exportMp3')],
      ['MIDI  (just the notes)', () => send('exportMidi')],
      ['Stems  (a WAV for every track, in a folder)', () => send('exportStems')],
    ], 'menu more'),
  );
}
