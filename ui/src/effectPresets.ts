// Saved effect chains. Save what's on a track (or the master) under a name, then add that chain to any track later.
// VST3 effects aren't saved, their settings live in the plugin's own window. Kept in the web view's own storage.
import { send } from './bridge';
import { button, el } from './dom';
import type { Effect } from './types';
import { redraw, view } from './view';

interface Preset { name: string; effects: { type: string; settings: Record<string, number> }[] }

const KEY = 'hforge.effectPresets';

function load(): Preset[] {
  const saved = localStorage.getItem(KEY);
  return saved ? JSON.parse(saved) : [];
}

function store(presets: Preset[]) {
  localStorage.setItem(KEY, JSON.stringify(presets));
  redraw();
}

// owner is a track, or the master (id "master")
export function presetBar(owner: { id: string; effects: Effect[] }) {
  const name = el('input', { type: 'text', placeholder: 'Name this chain to save it' });

  const saveChain = () => {
    const title = name.value.trim();
    const effects = owner.effects.filter(e => !e.isPlugin);
    if (title === '' || effects.length === 0) return;

    const chain = effects.map(e => ({
      type: view.song.effectTypes.find(t => t.name === e.name && t.group !== 'VST3 plugins')!.type,
      settings: Object.fromEntries(e.settings.map(s => [s.id, s.value])),
    }));
    store([...load().filter(p => p.name !== title), { name: title, effects: chain }]);
  };
  name.onkeydown = e => { if (e.key === 'Enter') saveChain(); };

  return el('div', { className: 'presets-bar' },
    name,
    button('Save chain', saveChain, { title: 'Save the effects below as a preset' }),
    ...load().map(p => el('span', { className: 'saved' },
      button(p.name, () => send('addEffectPreset', { track: owner.id, effects: p.effects }),
        { title: 'Add this chain to the end' }),
      button('×', () => store(load().filter(x => x.name !== p.name)), { title: 'Delete this preset' }))));
}
