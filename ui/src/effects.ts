// The effects tab: the track's chain on the left (sound runs through it left to right)
// and the library on the right. Drag from the library into the chain, or drag cards to reorder.
import { send } from './bridge';
import { button, el, slider } from './dom';
import { effectIcon, icon } from './icons';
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

// VST3 effects all share the plug icon, the built in ones each have their own
function iconFor(name: string, isPlugin: boolean) {
  return isPlugin ? icon('plug') : effectIcon(name);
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
  const node = el('div', { className: 'effect' + (effect.enabled ? '' : ' off') });
  // only the title drags, so the sliders still work
  const title = el('b', { draggable: true, title: 'Drag to move' }, iconFor(effect.name, effect.isPlugin), effect.name);
  title.ondragstart = e => {
    e.dataTransfer!.setData('text/plain', `move:${effect.id}`);
    e.dataTransfer!.setDragImage(node, 20, 20);
  };
  node.append(
    el('div', { className: 'row' },
      button(effect.enabled ? 'On' : 'Off', () => send('setEffect', { effect: effect.id, enabled: !effect.enabled }),
        { className: effect.enabled ? 'on' : '' }),
      title,
      button('✕', () => send('removeEffect', { effect: effect.id }), { title: 'Remove effect' })),
    ...body(effect));
  return node;
}

// where in the chain a drop at x lands, counting only effect cards
function dropIndex(chain: HTMLElement, x: number) {
  const cards = [...chain.querySelectorAll<HTMLElement>('.effect')];
  const at = cards.findIndex(c => { const r = c.getBoundingClientRect(); return x < r.left + r.width / 2; });
  return at === -1 ? cards.length : at;
}

function chainRow(track: Track) {
  const end = el('div', { className: 'drop-here', textContent: 'Drag an effect here' });
  const chain = el('div', { className: 'chain' }, ...track.effects.map(card), end);

  const mark = (index: number) => {
    const slots = [...chain.querySelectorAll<HTMLElement>('.effect'), end];
    slots.forEach((s, i) => s.classList.toggle('drop-before', i === index));
  };
  chain.ondragover = e => { e.preventDefault(); mark(dropIndex(chain, e.clientX)); };
  chain.ondragleave = e => { if (!chain.contains(e.relatedTarget as Node)) mark(-1); };
  chain.ondrop = e => {
    e.preventDefault();
    mark(-1);
    const index = dropIndex(chain, e.clientX);
    const [kind, what] = e.dataTransfer!.getData('text/plain').split(/:(.*)/s);
    if (kind === 'add') send('addEffect', { track: track.id, type: what, index });
    if (kind === 'move') {
      const from = track.effects.findIndex(f => f.id === what);
      const to = index > from ? index - 1 : index;   // it leaves its old spot first
      if (to !== from) send('moveEffect', { effect: what, index: to });
    }
  };
  return chain;
}

function library() {
  const types = view.song.effectTypes;
  const list = el('div', { className: 'library-list' }, ...[...new Set(types.map(t => t.group))].map(group =>
    el('div', { className: 'family' }, el('h4', { textContent: group }),
      ...types.filter(t => t.group === group).map(t => {
        const item = el('div', { className: 'library-item', draggable: true },
          iconFor(t.name, t.group === 'VST3 plugins'), el('span', { textContent: t.name }));
        item.ondragstart = e => e.dataTransfer!.setData('text/plain', `add:${t.type}`);
        return item;
      }))));

  const search = el('input', { type: 'text', placeholder: 'Search effects…', value: view.effectSearch });
  // hide things in place so the box keeps focus while you type
  const filter = () => {
    const want = view.effectSearch.trim().toLowerCase();
    for (const family of list.querySelectorAll<HTMLElement>('.family')) {
      let any = false;
      for (const item of family.querySelectorAll<HTMLElement>('.library-item')) {
        item.hidden = !item.textContent!.toLowerCase().includes(want);
        any ||= !item.hidden;
      }
      family.hidden = !any;
    }
  };
  search.oninput = () => { view.effectSearch = search.value; filter(); };
  filter();

  return el('aside', { className: 'library' }, el('strong', { textContent: 'Effects library' }), search, list);
}

export function effectsRack() {
  const track = selectedTrack();
  if (!track) return el('p', { textContent: 'Pick a track first.' });
  return el('div', { id: 'effects' }, chainRow(track), library());
}
