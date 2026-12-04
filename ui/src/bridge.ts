import { getNativeFunction } from 'juce-bridge';
import type { SavedSong, SongState, SynthState, TransportState } from './types';

const native = getNativeFunction('command');

export function send(command: string, args: object = {}) {
  void native(command, args);
}

// Plays notes on a track so you can hear them. start and length are in beats.
export function previewNotes(track: string, notes: { pitch: number; start: number; length: number; velocity: number }[]) {
  send('preview', { track, notes });
}

// Same thing for a quick one beat blip.
export function preview(track: string, pitches: number[]) {
  previewNotes(track, pitches.map(pitch => ({ pitch, start: 0, length: 1, velocity: 100 })));
}

type Events = { state: SongState; transport: TransportState; error: string; songs: { folders: string[]; songs: SavedSong[]; templates: string[] }; opened: null;
  synth: SynthState; scope: number[];     // the synth window: the knobs, and what the synth just played
  humNotes: { notes: { pitch: number; start: number; length: number }[]; snapKey: boolean; grid: number };   // from the mic: pitch is a piano key with a fraction, start and length are in beats
};

export function listen<K extends keyof Events>(event: K, handler: (value: Events[K]) => void) {
  (window as any).__JUCE__.backend.addEventListener(event, handler);
}
