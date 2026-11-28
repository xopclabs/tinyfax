import assert from 'node:assert/strict';
import test from 'node:test';
import { packRaster, previewPixels, MAX_RASTER } from '../raster.mjs';

test('preview uses exactly the packed black and white pixels, with zero row padding', () => {
    const pixels = Uint8ClampedArray.from([0, 255, 0, 255, 0, 255, 0, 255, 0].flatMap(n => [n, n, n, 255]));
    const bytes = packRaster(pixels, 9, 1);
    assert.deepEqual([...bytes], [0, 9, 0, 1, 0xaa, 0x80]);
    assert.deepEqual(previewPixels(bytes), pixels);
});

test('384-pixel paper fits 1365 rows in one job', () => {
    assert.equal(MAX_RASTER, 65_535);
    assert.equal(packRaster(new Uint8ClampedArray(384 * 1365 * 4), 384, 1365).length, 65_524);
    assert.throws(() => packRaster(new Uint8ClampedArray(384 * 1366 * 4), 384, 1366), RangeError);
});
