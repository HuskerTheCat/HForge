# HForge
A powerful tool by HuskerTheCat.

Custom DAW Software. Built by me, for me. Probably sucks for anybody else

## Building (Windows)
Need Visual Studio with "Desktop development with C++", plus Node.

From a Developer PowerShell in this folder:

    cmake -B build
    cmake --build build --config Release

First build takes a while since it downloads JUCE, Tracktion and the instruments.
The app ends up in `build\HForge_artefacts\Release\HForge.exe`.

Tests: `ctest --test-dir build -C Release --output-on-failure`

## Sounds
Comes with [GeneralUser GS](https://github.com/mrbumpy409/GeneralUser-GS) by S. Christian Collins,
which the build downloads into `instruments\`. Drop your own `.sf2` files in there and restart.

Other free sounds that work well in there (not in the repo, download them yourself):
- [MuseScore General](https://musescore.org/en/handbook/soundfonts), MIT license
- [Upright Piano KW](https://freepats.zenvoid.org/Piano/acoustic-grand-piano.html), Spanish classical guitar and clarinet from [FreePats](https://freepats.zenvoid.org), all CC0
- [MuldjordKit](https://github.com/freepats/muldjordkit) drums (via FreePats), CC BY 4.0, credit to the MuldjordKit authors

## Using it
- Add track, pick a sound, then double-click an empty spot for a clip
- Click or drag the bar numbers (or empty track space) to move the play line.
  Drag the thin strip above the numbers to set the loop
- Drag a clip's right edge past its end to loop it
- Piano roll: click or drag to draw, drag notes to move, drag their ends to resize,
  Ctrl+drag copies, Shift+drag box selects, right-click deletes. Arrows nudge, Ctrl+C/X/V works
- Drums: "+ Add drums", double-click for a clip, double-click the clip. Click squares to fill the beat,
  drag along a row for a run
- Fx on the right side (or the track's ... menu) opens its effects, run left to right.
  There's the basic six plus some Airwindows ones (tape, distortion, compressors, big reverb, echo...)
- The squiggle button on a track opens automation. "+ Automation" picks the knob, click the line to add
  points, drag to move, right-click deletes. The switch turns a line off without losing it
- VST3: install them like normal or drop them in `plugins\`, then Settings > Scan for plugins.
  They show up with the instruments and effects. Save first, a bad plugin can take the app down
- Basic synth has two oscillators, a sub, a filter sweep and a wobble. "Open synth maker" in the
  Instrument tab gives it its own window with dials and a live line of what it plays. "Save synth as…"
  keeps your version in `synths\` and it shows up under My synths
- Want to make your own VST3? The `vst-template` folder is a starter one
- New effects: arpeggiator, limiter, pitch shifter, vocal tune, vocoder, hall reverb. Audio tracks
  also get a one-click vocal chain
- Alt+click a drum hit (or "Plays" in the piano roll) makes a note play only some of the time
- On start HForge asks GitHub if there's a newer release, and offers to open its page
- Chords tab: Q W E R A S D F to hear them, + drops one at the play line
- Ctrl+wheel zooms. Space play/stop, S split, Ctrl+D duplicate, Del delete

Some effects are [Airwindows](https://www.airwindows.com) by Chris Johnson (MIT).

AGPLv3.
