import { chordsPanel } from './chords';
import { button, drag, el, iconButton } from './dom';
import { drumGrid } from './drumGrid';
import { effectsRack } from './effects';
import { icon } from './icons';
import { instrumentPicker } from './instrumentPicker';
import { pianoRoll } from './pianoRoll';
import { clipTrack, isDrums, redraw, selectedClip, selectedTrack, view, type Panel } from './view';

function roll() {
  const clip = selectedClip();
  if (!clip) return el('p', { textContent: 'Double-click a clip to edit its notes.' });
  return isDrums(clipTrack()) ? drumGrid(clip) : pianoRoll(clip);
}

const content = { instrument: instrumentPicker, chords: chordsPanel, effects: effectsRack, roll };

export function panel(shown: Exclude<Panel, ''>) {
  const track = view.panel === 'roll' ? clipTrack() : selectedTrack();
  // an audio track has no instrument, notes or chords, only effects
  const audio = !!track?.audio;
  const active = audio ? 'effects' : shown;

  const tab = (id: Panel, label: string) =>
    button(label, () => { view.panel = id; redraw(); }, { className: active === id ? 'tab on' : 'tab' });

  const node = el('section', { id: 'panel', style: `height:${view.panelHeight}px` });

  // drag the top edge to make the panel taller or shorter
  const grip = el('div', { className: 'grip' });
  grip.onpointerdown = e => {
    const from = view.panelHeight;
    drag(e, (_, dy) => {
      view.panelHeight = Math.max(160, Math.min(window.innerHeight - 200, from - dy));
      node.style.height = `${view.panelHeight}px`;
    }, () => {});
  };

  node.append(grip,
    el('nav', {},
      iconButton(icon('close'), 'Close', () => { view.panel = ''; redraw(); }),
      el('strong', { textContent: track?.name ?? '' }),
      ...(audio ? [] : [
        tab('instrument', 'Instrument'),
        tab('chords', 'Chords'),
        tab('roll', isDrums(clipTrack()) ? 'Drum Grid' : 'Piano Roll')]),
      tab('effects', 'Effects'),
      el('span', {})),
    content[active]());
  return node;
}
