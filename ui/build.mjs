import * as esbuild from 'esbuild';
import { copyFileSync } from 'node:fs';

const juce = process.env.JUCE_DIR;
if (!juce) throw new Error('JUCE_DIR is not set (CMake sets it)');

await esbuild.build({
  entryPoints: ['src/main.ts'],
  bundle: true,
  outfile: 'dist/app.js',
  alias: { 'juce-bridge': `${juce}/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js` },
});

copyFileSync('src/index.html', 'dist/index.html');
copyFileSync('src/style.css', 'dist/style.css');
