// Small line icons, drawn here so there's nothing to download.
const PATHS = {
  repeat: '<rect x="3" y="7" width="11" height="9" rx="2"/><rect x="10" y="9" width="11" height="9" rx="2"/>',
  keys: '<rect x="3" y="5" width="18" height="14" rx="2"/><path d="M8 5v8M12 5v8M16 5v8M3 13h18"/>',
  drum: '<ellipse cx="12" cy="9" rx="8" ry="3.5"/><path d="M4 9v7c0 2 3.6 3.5 8 3.5s8-1.5 8-3.5V9M8 12v7M16 12v7"/>',
  plug: '<path d="M9 3v5M15 3v5M6 8h12v3a6 6 0 0 1-12 0zM12 17v4"/>',
  mute: '<path d="M4 9h4l5-4v14l-5-4H4zM16 9l5 6M21 9l-5 6"/>',
  solo: '<path d="M4 15v-3a8 8 0 0 1 16 0v3"/><rect x="3" y="14" width="4" height="6" rx="1.5"/><rect x="17" y="14" width="4" height="6" rx="1.5"/>',
  line: '<path d="M5 18l5-9 4 6 5-9"/><circle cx="5" cy="18" r="1.8"/><circle cx="19" cy="6" r="1.8"/>',
  more: '<path d="M5 12h.01M12 12h.01M19 12h.01" stroke-width="3.5"/>',
  close: '<path d="M6 6l12 12M18 6L6 18"/>',
  play: '<path d="M8 5l11 7-11 7z" fill="currentColor"/>',
  stop: '<rect x="6" y="6" width="12" height="12" rx="1" fill="currentColor"/>',
  start: '<path d="M6 5v14M19 5l-10 7 10 7z"/>',
  back: '<path d="M12 6l-8 6 8 6zM20 6l-8 6 8 6z"/>',
  forward: '<path d="M4 6l8 6-8 6zM12 6l8 6-8 6z"/>',
  loop: '<path d="M7 7h10a3 3 0 0 1 3 3v4a3 3 0 0 1-3 3H7a3 3 0 0 1-3-3v-4a3 3 0 0 1 3-3zM12 4l3 3-3 3"/>',
  metronome: '<path d="M8 21l3-17h2l3 17zM12 15l6-9"/>',
  snap: '<path d="M6 4v8a6 6 0 0 0 12 0V4M6 8h4M14 8h4M10 4v8a2 2 0 0 0 4 0V4M6 4h4M14 4h4"/>',
  zoomIn: '<circle cx="11" cy="11" r="6.5"/><path d="M16 16l5 5M8 11h6M11 8v6"/>',
  zoomOut: '<circle cx="11" cy="11" r="6.5"/><path d="M16 16l5 5M8 11h6"/>',
  note: '<path d="M9 18V5l11-2v13"/><circle cx="6.5" cy="18" r="2.5"/><circle cx="17.5" cy="16" r="2.5"/>',
  folder: '<path d="M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/>',
  undo: '<path d="M9 7L4 12l5 5M4 12h10a6 6 0 0 1 6 6"/>',
  redo: '<path d="M15 7l5 5-5 5M20 12H10a6 6 0 0 0-6 6"/>',
  record: '<circle cx="12" cy="12" r="6" fill="currentColor"/>',
  down: '<path d="M12 4v11M7 11l5 5 5-5M5 20h14"/>',
  synth: '<circle cx="12" cy="12" r="7"/><path d="M12 12V6.5M6.2 19.5l1.2-1.2M17.8 19.5l-1.2-1.2"/>',
};

// One per built in effect, by the name the effects library shows
const EFFECT_PATHS: Record<string, string> = {
  'Arpeggiator': '<path d="M4 19h4v-4h4v-4h4V7h4"/>',
  'Limiter': '<path d="M3 6h18M5 20v-8M10 20V9M15 20v-6M20 20V9"/>',
  'Pitch shifter': '<path d="M8 20V4M4 8l4-4 4 4M16 4v16M12 16l4 4 4-4"/>',
  'Vocal tune': '<circle cx="12" cy="8" r="4"/><path d="M5 20c1-6 13-6 14 0"/>',
  'Vocoder': '<path d="M4 10v4M8 6v12M12 3v18M16 6v12M20 10v4"/>',
  'Hall reverb': '<path d="M3 20V10a9 9 0 0 1 18 0v10M8 20v-8a4 4 0 0 1 8 0v8"/>',
  'Reverb': '<circle cx="12" cy="12" r="2"/><circle cx="12" cy="12" r="6"/><circle cx="12" cy="12" r="10"/>',
  'Delay': '<path d="M4 5v14M9 7v10M14 9v6M19 11v2"/>',
  'EQ': '<path d="M6 4v16M12 4v16M18 4v16"/><circle cx="6" cy="14" r="2"/><circle cx="12" cy="8" r="2"/><circle cx="18" cy="15" r="2"/>',
  'Compressor': '<path d="M3 8h6l3 3M21 8h-6l-3 3M3 16h6l3-3M21 16h-6l-3-3"/>',
  'Chorus': '<path d="M3 11c3-7 6-7 9 0s6 7 9 0M3 16c3-7 6-7 9 0s6 7 9 0"/>',
  'Phaser': '<path d="M3 12c3-8 6-8 9 0M12 12c3 8 6 8 9 0"/>',
  'Tape': '<circle cx="7" cy="11" r="4"/><circle cx="17" cy="11" r="4"/><path d="M7 15h10M7 7h10"/>',
  'Saturation': '<path d="M3 19C6 5 8 6 10 6h4c2 0 4-1 7 13"/>',
  'Distortion': '<path d="M3 12l3-7 3 14 3-14 3 14 3-7h3"/>',
  'Lo-fi': '<path d="M3 19h4v-4h4v-4h4V7h6"/>',
  'Tube': '<ellipse cx="12" cy="9" rx="5" ry="6"/><path d="M9 7h6M9 11h6M9 15v5M15 15v5"/>',
  'Analog desk': '<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M8 8v8M12 8v8M16 8v8"/>',
  'Crunch': '<path d="M13 3L5 13h6l-1 8 8-11h-6z"/>',
  'Glue compressor': '<rect x="4" y="5" width="16" height="5" rx="2"/><rect x="4" y="14" width="16" height="5" rx="2"/>',
  'Heavy compressor': '<path d="M4 8h16l-2 11H6zM9 8V5h6v3"/>',
  'Pop compressor': '<circle cx="12" cy="12" r="3"/><path d="M12 3v3M12 18v3M3 12h3M18 12h3M6 6l2 2M16 16l2 2M18 6l-2 2M8 16l-2 2"/>',
  'De-esser': '<path d="M16 6c-1-2-7-2-7 2 0 4 8 3 8 8 0 4-7 4-9 1"/>',
  'Big reverb': '<path d="M4 20V10l8-6 8 6v10zM9 20v-6h6v6"/>',
  'Tape echo': '<circle cx="8" cy="12" r="4"/><path d="M15 8c3 1 5 3 5 4s-2 3-5 4"/>',
  'Widener': '<path d="M3 12h18M7 8l-4 4 4 4M17 8l4 4-4 4"/>',
  'Distance': '<path d="M4 21L10 5h4l6 16M12 9v3M12 15v3"/>',
  'Small room': '<path d="M5 21V4h14v17M3 21h18M15 12h.01" stroke-width="2.4"/>',
  'Vibrato': '<path d="M3 12c2-5 3-5 5 0s3 5 5 0 3-5 5 0 2 2 3 0"/>',
  'Tremolo': '<path d="M3 12h2M8 9v6M12 5v14M16 9v6M20 11v2"/>',
  'Ensemble chorus': '<path d="M4 8c4-3 12-3 16 0M4 12c4-3 12-3 16 0M4 16c4-3 12-3 16 0"/>',
  'Melt': '<path d="M12 3c4 6 6 8 6 11a6 6 0 0 1-12 0c0-3 2-5 6-11z"/>',
  'Low-pass': '<path d="M3 8h9c4 0 5 8 9 8"/>',
  'High-pass': '<path d="M3 16c4 0 5-8 9-8h9"/>',
  'Plate': '<rect x="4" y="5" width="16" height="14" rx="1"/><path d="M4 9l4-4M4 15l9-10M9 19l10-10M15 19l5-5"/>',
  'Resonant filter': '<path d="M3 16h6c1-8 3-10 4-10s3 2 4 10h4"/>',
  'Band filter': '<path d="M3 18c4 0 5-12 9-12s5 12 9 12"/>',
  'Tone tilt': '<path d="M4 17L20 7M4 17h6M20 7h-6"/>',
  'Loudener': '<path d="M4 9h4l5-4v14l-5-4H4zM16 8c2 2 2 6 0 8M19 5c4 4 4 10 0 14"/>',
  'Drum slam': '<ellipse cx="12" cy="10" rx="8" ry="3"/><path d="M4 10v7c0 2 3.6 3 8 3s8-1 8-3v-7M17 3l-4 5"/>',
  'Voice polish': '<rect x="9" y="3" width="6" height="11" rx="3"/><path d="M5 11a7 7 0 0 0 14 0M12 18v3"/>',
  'Leveler': '<path d="M4 7h16M4 12h16M4 17h16"/><circle cx="8" cy="7" r="2"/><circle cx="14" cy="12" r="2"/><circle cx="10" cy="17" r="2"/>',
  'Ensemble': '<circle cx="8" cy="8" r="3"/><circle cx="16" cy="8" r="3"/><path d="M3 20c0-4 2-6 5-6s5 2 5 6M11 20c0-4 2-6 5-6s5 2 5 6"/>',
  'Muscle': '<path d="M3 10v4M6 8v8M18 8v8M21 10v4M6 12h12"/>',
  'Tape machine': '<rect x="3" y="6" width="18" height="12" rx="2"/><circle cx="9" cy="12" r="2.5"/><circle cx="15" cy="12" r="2.5"/>',
  'Vinyl': '<circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="3"/><path d="M12 6a6 6 0 0 1 6 6"/>',
  'Fatten': '<path d="M4 8h16M4 12h16M4 16h16" stroke-width="3.2"/>',
  'Bass boost': '<path d="M12 4v12M7 11l5 5 5-5M4 20h16"/>',
  'Bass amp': '<rect x="4" y="3" width="16" height="18" rx="2"/><circle cx="12" cy="14" r="4"/><path d="M8 7h.01M12 7h.01M16 7h.01" stroke-width="3"/>',
  'Bite': '<path d="M3 8l3 6 3-6 3 6 3-6 3 6 3-6"/>',
};

// One per category in the instrument picker
const INSTRUMENT_PATHS: Record<string, string> = {
  'Piano': PATHS.keys,
  'Mallets': '<rect x="4" y="5" width="16" height="3" rx="1.5"/><rect x="6" y="10" width="12" height="3" rx="1.5"/><rect x="8" y="15" width="8" height="3" rx="1.5"/>',
  'Organ': '<path d="M6 11V4M10 11V3M14 11V3M18 11V4"/><rect x="3" y="13" width="18" height="8" rx="2"/><path d="M8 13v8M12 13v8M16 13v8"/>',
  'Guitar': '<g transform="rotate(45 12 12)"><path d="M12 10V3"/><rect x="10.5" y="0.8" width="3" height="3" rx="0.8"/><path d="M12 10c-2.4 0-3.6 1.4-3.6 3 0 1.2.8 1.9 1.4 2.2C8.6 15.8 7.6 17 7.6 18.4 7.6 20.4 9.5 22 12 22s4.4-1.6 4.4-3.6c0-1.4-1-2.6-2.2-3.2.6-.3 1.4-1 1.4-2.2 0-1.6-1.2-3-3.6-3z"/><circle cx="12" cy="16.5" r="1.6"/></g>',
  'Bass': '<rect x="4" y="3" width="16" height="18" rx="2"/><circle cx="12" cy="14" r="4"/><path d="M8 7h.01M12 7h.01M16 7h.01" stroke-width="3"/>',
  'Strings': '<path d="M12 8V2.5"/><circle cx="12" cy="2.5" r="1.2"/><path d="M12 8c-2.6 0-4.2 1.5-4.2 3.4 0 1.2.7 2 1.5 2.4-1 .6-1.9 1.6-1.9 3 0 2.3 2.1 4.2 4.6 4.2s4.6-1.9 4.6-4.2c0-1.4-.9-2.4-1.9-3 .8-.4 1.5-1.2 1.5-2.4C16.2 9.5 14.6 8 12 8z"/><path d="M12 14v4"/>',
  'Brass': '<path d="M3 10h8l9-4v12l-9-4H3zM7 14v3a2 2 0 0 0 4 0v-3"/>',
  'Woodwind': '<path d="M3 17L17 3l4 4L7 21zM9 11l2 2M13 7l2 2"/>',
  'Synth': '<path d="M3 18L9 6v12l6-12v12l6-6"/>',
  'World': '<circle cx="12" cy="12" r="9"/><path d="M3 12h18M12 3c3 3 3 15 0 18M12 3c-3 3-3 15 0 18"/>',
  'Drums': PATHS.drum,
  'Sound effects': '<path d="M12 3l2 6 6 2-6 2-2 6-2-6-6-2 6-2z"/>',
  'More variations': '<rect x="4" y="4" width="12" height="12" rx="2"/><path d="M8 20h12V8"/>',
  'My samples': '<path d="M4 11v2M7 9v6M10 5v14M13 8v8M16 6v12M19 10v4"/>',
  'VST3 plugins': PATHS.plug,
};

function draw(paths: string) {
  const node = document.createElement('span');
  node.className = 'icon';
  node.innerHTML = `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" ` +
    `stroke-linecap="round" stroke-linejoin="round">${paths}</svg>`;
  return node;
}

export function icon(name: keyof typeof PATHS) {
  return draw(PATHS[name]);
}

export function effectIcon(name: string) {
  if (!(name in EFFECT_PATHS)) throw new Error(`No icon for the effect ${name}`);
  return draw(EFFECT_PATHS[name]);
}

export function instrumentIcon(category: string) {
  if (!(category in INSTRUMENT_PATHS)) throw new Error(`No icon for the instrument category ${category}`);
  return draw(INSTRUMENT_PATHS[category]);
}

// The app logo: the flame bars from the app icon, then the name.
export function logo() {
  const node = document.createElement('strong');
  node.className = 'logo';
  node.innerHTML = '<svg viewBox="36 44 184 168"><defs><linearGradient id="logo-fire" gradientUnits="userSpaceOnUse" x1="0" y1="212" x2="0" y2="48">' +
    '<stop offset="0" stop-color="#ffd23f"/><stop offset=".45" stop-color="#ff8a1f"/><stop offset="1" stop-color="#e8401a"/></linearGradient></defs>' +
    '<g fill="url(#logo-fire)"><rect x="36" y="116" width="24" height="96" rx="12"/><rect x="76" y="62" width="24" height="150" rx="12"/>' +
    '<rect x="116" y="100" width="24" height="112" rx="12"/><rect x="156" y="44" width="24" height="168" rx="12"/><rect x="196" y="132" width="24" height="80" rx="12"/></g></svg>' +
    '<span>HForge</span>';
  return node;
}