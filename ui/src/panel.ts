import { chordsPanel } from './chords';
import { button, drag, el, iconButton } from './dom';
import { drumGrid } from './drumGrid';
import { effectsRack, masterRack } from './effects';
import { icon } from './icons';
import { instrumentPicker } from './instrumentPicker';
import { loopsPanel } from './loopsPanel';
import { mixer } from './mixer';
import { screenPiano } from './pianoKeys';
import { pianoRoll } from './pianoRoll';
import { clipTrack, isDrums, redraw, selectedClip, selectedTrack, view, type Panel } from './view';

function roll() {
  const clip = selectedClip();
  if (!clip) return el('p', { textContent: 'Double-click a clip to edit its notes.' });
  return isDrums(clipTrack()) ? drumGrid(clip) : pianoRoll(clip);
}

const content = { instrument: instrumentPicker, chords: chordsPanel, effects: effectsRack, roll, master: masterRack, mixer, loops: loopsPanel };

// which tab is really showing: an audio track has no instrument, notes or chords, only effects
export function activeTab(shown: Exclude<Panel, ''>): Exclude<Panel, ''> {
  if (shown === 'master' || shown === 'mixer' || shown === 'loops') return shown;
  const track = shown === 'roll' ? clipTrack() : selectedTrack();
  return track?.audio ? 'effects' : shown;
}

export function panel(shown: Exclude<Panel, ''>) {
  const track = view.panel === 'roll' ? clipTrack() : selectedTrack();
  const audio = !!track?.audio;
  const master = shown === 'master';
  const whole = master || shown === 'mixer' || shown === 'loops';      // about the whole song, not one track
  const active = activeTab(shown);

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
      el('strong', { textContent: master ? 'Master effects (the whole song)' : shown === 'loops' ? 'Loops' : whole ? 'Mixer' : track?.name ?? '' }),
      ...(audio || whole ? [] : [
        tab('instrument', 'Instrument'),
        tab('chords', 'Chords'),
        tab('roll', isDrums(clipTrack()) ? 'Drum Grid' : 'Piano Roll')]),
      ...(whole ? [] : [tab('effects', 'Effects')]),
      el('span', {})),
    content[active](),
    ...(active === 'instrument' && track && !isDrums(track) ? [screenPiano(track)] : []));
  return node;
}
