# HForge design

## What and why
My own DAW for Windows. Starts out looking and working like Soundtrap, with no paywalls, and lets me add my own sounds. I'm the only user.

## Goals
- Soundtrap-style layout, gray with orange accents
- Make a whole song from notes and loops, then export it to WAV
- My own sound files, other people's VST3s, and VST3s I write
- Effects rack, drum grid, mic recording
- Import MIDI files
- Loop library, chords tab, arpeggiator, humanize, strum
- Automation lanes

## Not doing
- Installer, auto-update, Mac/Linux, accounts, sharing, collaboration
- MIDI keyboard input
- A second plugin format besides VST3
- Sounding identical to Soundtrap. Its instruments don't come with us.

## Approaches
- **A (picked):** C++ app using Tracktion Engine and JUCE, with the screen written in HTML/TypeScript inside JUCE's WebView. One program, and the engine already does the hard audio parts.
- **B:** Electron screen plus a separate C++ audio program. Still needs the C++, and adds keeping two programs in sync.
- **Browser only:** can't load VST3s.

## Parts
| Part | Job |
|---|---|
| Engine (C++) | Owns the song. Playback, editing, VST3s, recording, export. |
| Bridge (C++/TS) | Screen sends commands, engine sends back song state and playhead position. |
| Screen (TypeScript) | Draws the song and takes input. Keeps no copy of its own to edit. |

- The engine is the only place the song changes. The screen redraws from what the engine sends.
- Undo/redo uses the engine's built-in undo.
- A project is a folder: one `.hforge` file (the engine's XML format) plus the audio it uses, copied in.
- If something fails (missing sample, plugin won't load, no audio device), show an error that names it. No silent substitutes.
- A badly behaved VST3 can crash the app. Accepted for now.

## Screen
Same layout as Soundtrap:
- **Top bar:** File, Edit, Settings, undo, redo, project name, Export
- **Left:** track headers with name, mute, solo, record arm, volume, pan
- **Middle:** timeline with bar numbers, loop region, snap, zoom. Clips can be moved, copied, split, trimmed and loop-stretched.
- **Track headers also:** a button that opens the track's automation lanes
- **Right side:** loop library
- **Bottom panel:** Instrument, Chords, Piano Roll (add, move, resize, delete, velocity, quantize, arpeggiator, humanize, strum), Effects
- **Bottom bar:** master volume, time, record, play, stop, loop, tempo, time signature, metronome

Colors: background `#1e1e1f`, panels `#2a2a2c`, lines `#3d3d40`, text `#e6e6e6`, accent `#ff8a1f`.

## Loops and note tools
- **Loop library:** browses a folder of my own WAV and MIDI loops, with search, preview and drag onto the timeline. It starts empty; Soundtrap's loops don't come with us.
- **Chords tab:** pick a key, then click chords into a progression. It writes normal notes into the clip.
- **Arpeggiator, humanize, strum:** each changes the selected notes (or the whole clip). The result is normal notes I can edit or undo.
  - Arpeggiator: up, down or up-down, at a chosen note length
  - Humanize: small random shifts in timing and velocity, with an amount slider
  - Strum: staggers a chord's notes up or down, with a speed slider
- **Automation lanes:** draw points under a track to change volume, pan, or any effect or plugin knob over time.

## Stages
Each one ends with something I can use.

1. **Make a song.** App window, screen, tracks, clips, piano roll, a few built-in synth sounds (engine's 4OSC), MIDI import, save/open, WAV export.
2. **My sounds.** Sampler (drag in WAVs), audio clips from files, VST3 scan, load and plugin windows, loop library.
3. **Effects and drums.** Per-track rack with reverb, delay, EQ, compressor, chorus, phaser, plus VST3 effects. Drum grid that plays my samples. Automation lanes.
4. **Writing tools.** Chords tab, arpeggiator, humanize, strum.
5. **Record and write.** Mic recording, and a starter template for writing my own VST3.

## Build and test
- Windows 11, Visual Studio C++ tools, CMake, Node (for the screen)
- JUCE and Tracktion Engine pinned to exact versions
- Windows' standard audio driver
- License: AGPLv3
- Automated tests for engine commands (add note, save and reload, import MIDI, export, note tools). Screen and sound get checked by using the app.

## Left to the builder
Folder layout, bridge message format, which synth presets, exact library versions, screen drawing method.

## Added later
- Instruments are `.sf2` SoundFonts in `instruments/` (played with TinySoundFont), replacing the
  built-in synth presets, which didn't sound right. GeneralUser GS is downloaded by the build.
- Chords tab, arpeggiator, humanize and strum were pulled forward from stage 4.
- Effects rack and a drum grid (11/29). The grid plays the SoundFont kits for now, your own samples come with the sampler.
- VST3 plugins (11/29), instruments and effects. Scanned inside the app, a plugin that crashes the scan gets skipped next time.
- Automation lanes (11/29) for volume, pan, effect knobs and VST3 instrument knobs.
- Layout moved closer to Soundtrap: coloured tracks, side rail, transport along the bottom. Still gray and orange.
- More effects (11/30): a hand-picked set of the Airwindows ones that ship inside Tracktion. Effects tab moved to the end like Soundtrap.
