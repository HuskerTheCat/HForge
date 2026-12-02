# Starter VST3

A plugin with one volume knob, to build your own from.

From this folder:

    cmake -B build
    cmake --build build --config Release

It lands in HForge's `plugins\` folder. Save your song, then Settings > Scan for plugins.

To make it yours: rename `MyPlugin` in both files, give `PLUGIN_CODE` four new letters,
and put your sound in `processBlock`.
