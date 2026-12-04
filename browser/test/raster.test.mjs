import assert from 'node:assert/strict';
import test from 'node:test';
import { packRaster, previewPixels, MAX_RASTER, monochromeImage, sharpenPhoto } from '../raster.mjs';

test('preview uses exactly the packed black and white pixels, with zero row padding', () => {
    const pixels = Uint8ClampedArray.from([0, 255, 0, 255, 0, 255, 0, 255, 0].flatMap(n => [n, n, n, 255]));
    const bytes = packRaster(pixels, 9, 1);
    assert.deepEqual([...bytes], [0, 9, 0, 1, 0xaa, 0x80]);
    assert.deepEqual(previewPixels(bytes), pixels);
});

test('photo tone lightens midtones and dithering spreads black and white dots', () => {
    const gray = value => new Uint8ClampedArray(Array.from({ length: 4 }, () => [value, value, value, 255]).flat());
    const tones = data => Array.from(data.filter((_, index) => index % 4 === 0));
    assert.deepEqual(tones(monochromeImage(gray(120), 4, 1, { gamma: 1, dither: false })), [0, 0, 0, 0]);
    assert.deepEqual(tones(monochromeImage(gray(120), 4, 1, { gamma: 0.65, dither: false })), [255, 255, 255, 255]);
    assert.deepEqual(tones(monochromeImage(gray(128), 4, 1, { gamma: 1 })), [255, 0, 255, 0]);
});

test('photo sharpening matches the Pillow radius-eight step-edge reference', () => {
    const source = Uint8Array.from({ length: 16 }, (_, x) => x < 8 ? 80 : 160);
    const reference = [72, 71, 70, 69, 67, 66, 65, 63, 177, 175, 174, 173, 171, 170, 169, 168];
    const actual = sharpenPhoto(source, 16, 1);
    assert(actual.every((value, i) => Math.abs(value - reference[i]) <= 1), `${actual}`);
});

test('384-pixel paper fits 1365 rows in one job', () => {
    assert.equal(MAX_RASTER, 65_535);
    assert.equal(packRaster(new Uint8ClampedArray(384 * 1365 * 4), 384, 1365).length, 65_524);
    assert.throws(() => packRaster(new Uint8ClampedArray(384 * 1366 * 4), 384, 1366), RangeError);
});
