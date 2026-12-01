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
  undo: '<path d="M9 7L4 12l5 5M4 12h10a6 6 0 0 1 6 6"/>',
  redo: '<path d="M15 7l5 5-5 5M20 12H10a6 6 0 0 0-6 6"/>',
  down: '<path d="M12 4v11M7 11l5 5 5-5M5 20h14"/>',
};

export function icon(name: keyof typeof PATHS) {
  const node = document.createElement('span');
  node.className = 'icon';
  node.innerHTML = `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" ` +
    `stroke-linecap="round" stroke-linejoin="round">${PATHS[name]}</svg>`;
  return node;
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