import * as esbuild from 'esbuild';
import { copyFileSync } from 'node:fs';

const juce = process.env.JUCE_DIR;
if (!juce) throw new Error('JUCE_DIR is not set (CMake sets it)');

// the main screen and the synth maker's window are two pages, each with its own script
const alias = { 'juce-bridge': `${juce}/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js` };

await esbuild.build({ entryPoints: ['src/main.ts'], bundle: true, outfile: 'dist/app.js', alias });
await esbuild.build({ entryPoints: ['src/synth.ts'], bundle: true, outfile: 'dist/synth.js', alias });

for (const file of ['index.html', 'style.css', 'synth.html', 'synth.css'])
  copyFileSync(`src/${file}`, `dist/${file}`);
