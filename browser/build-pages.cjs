const { copyFileSync, mkdirSync, readFileSync, readdirSync, writeFileSync } = require('node:fs');
const { dirname, join, resolve } = require('node:path');

const { printFontDirectory, fonts, license } = require('./print-fonts.cjs');

const output = process.argv[2];
if (!output) throw Error('Usage: node build-pages.cjs <empty-output-directory>');
const target = resolve(output);
mkdirSync(target, { recursive: true });
if (readdirSync(target).length) throw Error('Pages output directory must be empty');
const assets = ['workspace.css', 'composer.mjs', 'editor.mjs', 'paper.mjs', 'raster.mjs', 'secure-job.mjs', 'sender.js'];
const fontDirectory = printFontDirectory();
const entry = readFileSync(join(__dirname, 'index.html'), 'utf8');
const hosted = entry.replace(/<div id="bench-setup" hidden>[\s\S]*?<\/div>/, '');
if (hosted === entry) throw Error('Bench setup could not be removed from the Pages entry');
const densityRecipients = (process.env.TINYFAX_PRINT_DENSITY_RECIPIENTS ?? '').trim().split(/\s+/).filter(Boolean);
if (densityRecipients.some(id => !/^[0-9a-f]{32}$/.test(id))) throw Error('Invalid density recipient ID');
const density = process.env.TINYFAX_ENABLE_PRINT_DENSITY === '1' ? 'enabled' : densityRecipients.join(' ');
writeFileSync(join(target, 'index.html'), density
    ? hosted.replace('<html lang="en">', `<html lang="en" data-print-density="${density}">`)
    : hosted);
for (const name of assets) copyFileSync(join(__dirname, name), join(target, name));
for (const name of [...fonts, license]) copyFileSync(join(fontDirectory, name), join(target, name));
copyFileSync(join(dirname(require.resolve('mqtt/package.json')), 'dist', 'mqtt.min.js'), join(target, 'mqtt.js'));
