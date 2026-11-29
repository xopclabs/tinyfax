const { copyFileSync, mkdirSync, readFileSync, readdirSync, writeFileSync } = require('node:fs');
const { dirname, join, resolve } = require('node:path');

const output = process.argv[2];
if (!output) throw Error('Usage: node build-pages.cjs <empty-output-directory>');
const target = resolve(output);
mkdirSync(target, { recursive: true });
if (readdirSync(target).length) throw Error('Pages output directory must be empty');
const assets = ['workspace.css', 'composer.mjs', 'editor.mjs', 'paper.mjs', 'raster.mjs', 'secure-job.mjs', 'sender.js'];
const entry = readFileSync(join(__dirname, 'index.html'), 'utf8');
const hosted = entry.replace(/<div id="bench-setup" hidden>[\s\S]*?<\/div>/, '');
if (hosted === entry) throw Error('Bench setup could not be removed from the Pages entry');
writeFileSync(join(target, 'index.html'), hosted);
for (const name of assets) copyFileSync(join(__dirname, name), join(target, name));
copyFileSync(join(dirname(require.resolve('mqtt/package.json')), 'dist', 'mqtt.min.js'), join(target, 'mqtt.js'));
