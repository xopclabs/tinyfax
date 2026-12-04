export const MAX_RASTER = 0xffff;
export const WIDTH = 256;

export const PHOTO_GAMMA = 0.65;

export function sharpenPhoto(source, width, height) {
    // Three extended box passes approximate a Gaussian with radius 8.
    const radius = 7, edge = 0.46875, divisor = 2 * radius + 1 + 2 * edge;
    let input = Uint8Array.from(source), output = new Uint8Array(input.length);
    function blur(lines, length, lineStride, step) {
        for (let line = 0; line < lines; line++) {
            const start = line * lineStride;
            const at = x => input[start + Math.max(0, Math.min(length - 1, x)) * step];
            let sum = 0;
            for (let x = -radius; x <= radius; x++) sum += at(x);
            for (let x = 0; x < length; x++) {
                output[start + x * step] = Math.round((sum + edge * (at(x - radius - 1) + at(x + radius + 1))) / divisor);
                sum += at(x + radius + 1) - at(x - radius);
            }
        }
        [input, output] = [output, input];
    }
    for (let pass = 0; pass < 3; pass++) blur(height, width, width, 1);
    for (let pass = 0; pass < 3; pass++) blur(width, height, 1, width);
    return Uint8Array.from(source, (value, i) => {
        const detail = value - input[i];
        return Math.abs(detail) <= 3 ? value : Math.max(0, Math.min(255, value + Math.trunc(detail * 0.45)));
    });
}

export function monochromeImage(pixels, width, height, { gamma = PHOTO_GAMMA, dither = true } = {}) {
    const grayscale = new Uint8Array(width * height);
    const result = new Uint8ClampedArray(pixels);
    const curve = Float32Array.from({ length: 256 }, (_, value) => 255 * (value / 255) ** gamma);
    for (let i = 0; i < grayscale.length; i++) {
        const p = i * 4;
        const gray = (pixels[p] * 299 + pixels[p + 1] * 587 + pixels[p + 2] * 114) / 1000;
        grayscale[i] = Math.round(curve[Math.round(255 + (gray - 255) * pixels[p + 3] / 255)]);
    }
    const tones = Float32Array.from(sharpenPhoto(grayscale, width, height));
    for (let y = 0; y < height; y++) for (let x = 0; x < width; x++) {
        const i = y * width + x;
        const p = i * 4;
        const tone = tones[i] < 128 ? 0 : 255;
        result[p] = result[p + 1] = result[p + 2] = tone;
        if (!dither || !pixels[p + 3]) continue;
        const error = (tones[i] - tone) * pixels[p + 3] / (255 * 16);
        if (x + 1 < width) tones[i + 1] += 7 * error;
        if (y + 1 < height) {
            if (x > 0) tones[i + width - 1] += 3 * error;
            tones[i + width] += 5 * error;
            if (x + 1 < width) tones[i + width + 1] += error;
        }
    }
    return result;
}

export function packRaster(pixels, width, height, limit = MAX_RASTER) {
    const stride = Math.ceil(width / 8);
    const length = 4 + stride * height;
    if (!Number.isInteger(width) || !Number.isInteger(height) || width < 1 || height < 1 ||
        width > 65535 || height > 65535 || length > limit || pixels.length !== width * height * 4) {
        throw new RangeError('Composition exceeds the raster limit. Shorten the text or choose a shorter image.');
    }
    const raster = new Uint8Array(length);
    const header = new DataView(raster.buffer);
    header.setUint16(0, width);
    header.setUint16(2, height);
    for (let y = 0; y < height; y++) for (let x = 0; x < width; x++) {
        const offset = (y * width + x) * 4;
        const gray = (pixels[offset] * 299 + pixels[offset + 1] * 587 + pixels[offset + 2] * 114) / 1000;
        if (gray < 128) raster[4 + y * stride + (x >> 3)] |= 128 >> (x & 7);
    }
    return raster;
}

export function previewPixels(raster) {
    const header = new DataView(raster.buffer, raster.byteOffset, raster.byteLength);
    const width = header.getUint16(0), height = header.getUint16(2);
    const stride = Math.ceil(width / 8);
    const pixels = new Uint8ClampedArray(width * height * 4);
    for (let y = 0; y < height; y++) for (let x = 0; x < width; x++) {
        const gray = raster[4 + y * stride + (x >> 3)] & (128 >> (x & 7)) ? 0 : 255;
        pixels.set([gray, gray, gray, 255], (y * width + x) * 4);
    }
    return pixels;
}

export function composeRaster(text, image) {
    const canvas = document.createElement('canvas');
    const ctx = canvas.getContext('2d', { willReadFrequently: true });
    const font = '16px sans-serif';
    ctx.font = font;
    const lines = [];
    for (const paragraph of (text ? text.split('\n') : [])) {
        let line = '';
        for (const char of paragraph) {
            if (line && ctx.measureText(line + char).width > WIDTH - 16) {
                lines.push(line);
                line = '';
            }
            line += char;
        }
        lines.push(line);
    }
    const textHeight = lines.length ? lines.length * 20 + 16 : 0;
    const maxHeight = Math.floor((MAX_RASTER - 4) / (WIDTH / 8));
    if (textHeight >= maxHeight || (!text && !image)) throw new RangeError('Add content within the raster limit.');
    const scale = image ? WIDTH / image.width : 0;
    const imageHeight = image ? Math.max(1, Math.floor(image.height * scale)) : 0;
    if (textHeight + imageHeight > maxHeight) throw new RangeError('Image is too tall at full width. Choose a shorter image.');
    canvas.width = WIDTH;
    canvas.height = textHeight + imageHeight;
    ctx.fillStyle = 'white';
    ctx.fillRect(0, 0, canvas.width, canvas.height);
    ctx.font = font;
    ctx.fillStyle = 'black';
    ctx.textBaseline = 'top';
    lines.forEach((line, index) => ctx.fillText(line, 8, 8 + 20 * index));
    if (image) {
        const w = Math.max(1, Math.floor(image.width * scale));
        ctx.drawImage(image, Math.floor((WIDTH - w) / 2), textHeight, w, imageHeight);
    }
    return packRaster(ctx.getImageData(0, 0, canvas.width, canvas.height).data, canvas.width, canvas.height);
}
