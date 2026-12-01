// The strip down the right side that opens the bottom panels.
import { el, iconButton } from './dom';
import { icon } from './icons';
import { redraw, view, type Panel } from './view';

export function sideRail() {
  const open = (panel: Panel, picture: Node, title: string) =>
    iconButton(picture, title, () => {
      view.panel = view.panel === panel ? '' : panel;
      view.trackId ||= view.song.tracks[0]?.id ?? '';
      redraw();
    }, { className: view.panel === panel ? 'on' : '' });

  return el('nav', { id: 'rail' },
    open('instrument', icon('note'), 'Instruments'),
    open('effects', el('b', { textContent: 'Fx' }), 'Effects'),
    open('chords', icon('keys'), 'Chords'),
    open('mixer', el('b', { textContent: 'Mix' }), 'Mixer'),
    open('loops', icon('loop'), 'Loops'));
}
