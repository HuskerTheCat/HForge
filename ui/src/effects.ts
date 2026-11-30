// The effects rack for the selected track. Sound runs through the cards left to right.
import { send } from './bridge';
import { button, el, slider } from './dom';
import type { Effect, EffectSetting, Track } from './types';
import { selectedTrack, view } from './view';

function readable(v: number, format: string) {
  if (format === 'percent') return `${Math.round(v * 100)}%`;
  if (format === 'ms') return `${v < 10 ? v.toFixed(1) : Math.round(v)} ms`;
  if (format === 'db') return `${v.toFixed(1)} dB`;
  if (format === 'hz') return v < 100 ? `${v.toFixed(2)} Hz` : `${Math.round(v)} Hz`;
  if (format === 'gain') return `${(20 * Math.log10(v)).toFixed(1)} dB`;
  if (format === 'ratio') return `${(1 / v).toFixed(1)} : 1`;
  return v.toFixed(1);
}

function setting(effect: Effect, s: EffectSetting) {
  const value = el('span', { textContent: readable(s.value, s.format) });
  const input = slider(s.min, s.max, (s.max - s.min) / 400, s.value, s.name,
    v => send('setEffect', { effect: effect.id, setting: s.id, value: v }));
  input.oninput = () => { value.textContent = readable(Number(input.value), s.format); };
  return el('label', {}, el('em', { textContent: s.name }), input, value);
}

function body(effect: Effect) {
  if (effect.error) return [el('p', { textContent: effect.error })];
  if (effect.isPlugin)
    return [button('Open plugin window', () => send('openPlugin', { plugin: effect.id }), { className: 'open' })];
  return effect.settings.map(s => setting(effect, s));
}

function card(effect: Effect) {
  return el('div', { className: 'effect' + (effect.enabled ? '' : ' off') },
    el('div', { className: 'row' },
      button(effect.enabled ? 'On' : 'Off', () => send('setEffect', { effect: effect.id, enabled: !effect.enabled }),
        { className: effect.enabled ? 'on' : '' }),
      el('b', { textContent: effect.name }),
      button('✕', () => send('removeEffect', { effect: effect.id }), { title: 'Remove effect' })),
    ...body(effect));
}

function adder(track: Track) {
  const types = view.song.effectTypes;
  const groups = [...new Set(types.map(t => t.group))].map(group =>
    el('optgroup', { label: group },
      ...types.filter(t => t.group === group).map(t => el('option', { textContent: t.name, value: t.type }))));
  const select = el('select', {}, el('option', { textContent: '+ Add effect', value: '' }), ...groups);
  select.onchange = () => send('addEffect', { track: track.id, type: select.value });
  return select;
}

export function effectsRack() {
  const track = selectedTrack();
  if (!track) return el('p', { textContent: 'Pick a track first.' });

  return el('div', { id: 'effects' },
    el('div', { className: 'row' }, adder(track), el('span', { className: 'hint', textContent: `on ${track.name}` })),
    el('div', { className: 'rack' }, ...track.effects.map(card)));
}
