// Mirrors engine/SongState.cpp
export interface Note { pitch: number; start: number; length: number; velocity: number }

export interface Clip {
  id: string; name: string;
  start: number; length: number; offset: number;
  loop: number;               // 0 = not looping
  notes: Note[];
}

export interface EffectSetting { id: string; name: string; min: number; max: number; value: number; format: string }
export interface Effect {
  id: string; name: string; enabled: boolean; isPlugin: boolean; error: string;
  settings: EffectSetting[];
}

// automation: values are 0 to 1 across the knob's range
export interface Knob { key: string; name: string; value: number }
export interface Point { beat: number; value: number; label?: string }
export interface Line { key: string; enabled: boolean; points: Point[] }

export interface Track {
  id: string; name: string; instrument: string;
  mute: boolean; solo: boolean; volume: number; pan: number;
  plugin: string; error: string;     // plugin is set when the instrument is a VST3
  effects: Effect[];
  knobs: Knob[];
  automation: Line[];
  clips: Clip[];
}

export interface Instrument { id: string; name: string; font: string; bank: number; number: number }

export interface SongState {
  name: string; unsaved: boolean; canUndo: boolean; canRedo: boolean;
  bpm: number; beatsPerBar: number; masterVolume: number; metronome: boolean;
  loopOn: boolean; loopStart: number; loopEnd: number;
  instruments: Instrument[]; instrumentError: string; tracks: Track[];
  audioError?: string;
  effectTypes: { type: string; name: string; group: string }[];
}

export interface TransportState { playing: boolean; seconds: number; beat: number }
