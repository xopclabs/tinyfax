const { execFileSync } = require('node:child_process');
const { createHash } = require('node:crypto');
const { existsSync, mkdirSync, mkdtempSync, readFileSync, renameSync, rmSync, writeFileSync } = require('node:fs');
const { join } = require('node:path');

const release = 'dejavu-fonts-ttf-2.37';
const url = `https://github.com/dejavu-fonts/dejavu-fonts/releases/download/version_2_37/${release}.zip`;
const checksum = '7576310b219e04159d35ff61dd4a4ec4cdba4f35c00e002a136f00e96a908b0a';
const fonts = ['', '-Bold', '-Oblique', '-BoldOblique'].map(suffix => `DejaVuSans${suffix}.ttf`);
const license = 'DejaVuSans-LICENSE.txt';

function printFontDirectory() {
    const cache = join(__dirname, '.print-fonts');
    const target = join(cache, `${release}-${checksum.slice(0, 12)}`);
    if ([...fonts, license].every(name => existsSync(join(target, name)))) return target;
    mkdirSync(cache, { recursive: true });
    const work = mkdtempSync(join(cache, 'download-'));
    try {
        const archive = join(work, 'fonts.zip');
        execFileSync('curl', ['--fail', '--location', '--silent', '--show-error', '--max-time', '60', '--output', archive, url]);
        if (createHash('sha256').update(readFileSync(archive)).digest('hex') !== checksum) {
            throw Error('DejaVu Fonts archive checksum mismatch');
        }
        const assets = join(work, 'assets');
        mkdirSync(assets);
        for (const [name, entry] of [...fonts.map(name => [name, `ttf/${name}`]), [license, 'LICENSE']]) {
            writeFileSync(join(assets, name), execFileSync('unzip', ['-p', archive, `${release}/${entry}`]));
        }
        try { renameSync(assets, target); }
        catch (error) {
            if (![...fonts, license].every(name => existsSync(join(target, name)))) throw error;
        }
        return target;
    } finally {
        rmSync(work, { recursive: true, force: true });
    }
}

module.exports = { printFontDirectory, fonts, license };
