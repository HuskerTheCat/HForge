// Mirrors engine/SongState.cpp
export interface Note { pitch: number; start: number; length: number; velocity: number; chance?: number }     // chance of playing, percent

export interface Clip {
  id: string; name: string;
  start: number; length: number; offset: number;
  loop: number;               // 0 = not looping
  notes: Note[];
  audio?: Waveform;           // set on clips made from a sound file
}

// peaks run 0 to 100 along the whole file, from and to (0 to 1) say which part the clip plays
export interface Waveform { peaks: number[]; from: number; to: number; error: string; fadeIn: number; fadeOut: number; reversed: boolean; takes: number; take: number; pitch: number; followTempo: boolean }

export interface EffectSetting { id: string; name: string; min: number; max: number; value: number; format: string }
export interface Effect {
  id: string; name: string; enabled: boolean; isPlugin: boolean; error: string;
  canSidechain: boolean; sidechain: string;     // a track's compressor can duck from another track, sidechain is that track's id or empty
  settings: EffectSetting[];
}

// automation: values are 0 to 1 across the knob's range
export interface Knob { key: string; name: string; value: number }
export interface Point { beat: number; value: number; curve?: number; label?: string }     // curve bends the line to the next point, -0.5 to 0.5
export interface Line { key: string; enabled: boolean; points: Point[] }

export interface Track {
  id: string; name: string; instrument: string;
  color: string;                     // "#rrggbb"
  folder: string;                    // the folder it's in, empty when it's in none
  audio: boolean;                    // plays sound files, no instrument
  mute: boolean; solo: boolean; volume: number; pan: number;
  sends: number[];                   // 0 to 1 sent to each bus: reverb, delay
  isReturn: boolean;                 // a bus's own track, which plays what the sends bring in
  frozen: boolean;                   // plays its rendered sound, so its clips and effects are locked
  plugin: string; error: string;     // plugin is set when the instrument is a VST3
  sound: Record<string, number> | null;   // the knobs by name, when the instrument has them
  effects: Effect[];
  knobs: Knob[];
  automation: Line[];
  clips: Clip[];
}

// at: how many tracks come before it, its own tracks come right after
export interface Folder { id: string; name: string; mute: boolean; solo: boolean; at: number }

export interface Instrument { id: string; name: string; font: string; bank: number; number: number }

// bpm is 0 when the file name doesn't say
export interface Loop { id: string; name: string; group: string; bpm: number }

export interface SongState {
  name: string; unsaved: boolean; saved: boolean; canUndo: boolean; canRedo: boolean;
  loaded: number;             // goes up each time another song is opened or started
  bpm: number; beatsPerBar: number;
  tempos: { beat: number; bpm: number; ramp: boolean }[];   // the first one is the song's own, ramp slides to the next
  signatures: { beat: number; numerator: number }[];   // so is the first of these
  masterVolume: number; masterEffects: Effect[]; masterAutomation: { knobs: Knob[]; automation: Line[] }; metronome: boolean;
  countIn: number;            // bars of clicks before a recording starts, 0 to 2
  loopOn: boolean; loopStart: number; loopEnd: number;
  markers: { beat: number; name: string }[];
  folders: Folder[];
  instruments: Instrument[]; instrumentError: string; loops: Loop[]; tracks: Track[];
  audioError?: string;
  effectTypes: { type: string; name: string; group: string }[];
}

// how loud each track and the master got since the last update, in dB (-100 is silent, 0 is clipping)
export interface Levels { master: number; tracks: { id: string; level: number }[]; spectrum: number[] }     // spectrum: dB per band, low to high

// what the synth maker window shows: a track's built-in synth and what each knob can do
export interface SynthState {
  track: string;
  name: string;                       // the track's
  instrument: string;                 // "synth:basic", or "synth:" and the name it was saved under
  knobs: Record<string, number>;
  ranges: Record<string, { min: number; max: number; start: number }>;
}

// recording is the id of the track being recorded, or empty
export interface TransportState {
  playing: boolean; recording: string; micLevel: number; seconds: number; beat: number; levels: Levels;
}

// a .hforge file in Music\HForge, changed is in milliseconds since 1970
// folder is the home screen folder it's filed in, empty when it isn't in one
export interface SavedSong { name: string; path: string; changed: number; folder: string }
