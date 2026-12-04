import { packRaster, previewPixels, MAX_RASTER, monochromeImage, PHOTO_GAMMA } from './raster.mjs';

export const PAPER_WIDTH = 384;
const LIMIT = 8192;
const fontPixels = item => item.size * 4 / 3;
export const lineHeight = item => Math.ceil(fontPixels(item) * 1.25);

export function textLines(ctx, element) {
    ctx.font = `${element.italic ? 'italic ' : ''}${element.bold ? 'bold ' : ''}${fontPixels(element)}px ${element.font}`;
    return element.text.split('\n').flatMap(paragraph => {
        const lines = [''];
        for (const ch of paragraph) {
            const i = lines.length - 1;
            if (lines[i] && ctx.measureText(lines[i] + ch).width > element.width) lines.push(ch);
            else lines[i] += ch;
        }
        return lines;
    });
}
export function textTop(item, count) {
    const spare = Math.max(0, (item.height ?? 0) - count * lineHeight(item));
    return Math.floor(spare * (item.valign === 'bottom' ? 1 : item.valign === 'middle' ? 0.5 : 0));
}

export function elementHeight(ctx, item) {
    return item.image ? item.height : Math.max(item.height ?? 0, textLines(ctx, item).length * lineHeight(item));
}
const imageRasters = new WeakMap();
function renderImage(item) {
    const { image, width, height, dither, tone } = item;
    const key = `${width}/${height}/${dither}/${tone}`;
    const cached = imageRasters.get(image);
    if (cached?.key === key) return cached.canvas;
    const canvas = new OffscreenCanvas(width, height);
    const ctx = canvas.getContext('2d', { willReadFrequently: true });
    ctx.drawImage(image, 0, 0, width, height);
    const pixels = ctx.getImageData(0, 0, width, height).data;
    const gamma = PHOTO_GAMMA - (tone ?? 0) / 100;
    ctx.putImageData(new ImageData(monochromeImage(pixels, width, height, { gamma, dither }), width, height), 0, 0);
    imageRasters.set(image, { key, canvas });
    return canvas;
}

export function renderPaper(canvas, items) {
    const ctx = canvas.getContext('2d', { willReadFrequently: true });
    const height = Math.max(1, ...items.map(item => item.y + elementHeight(ctx, item)));
    if (height > LIMIT) throw new RangeError('Paper is too long to preview. Shorten the draft.');
    canvas.width = PAPER_WIDTH;
    canvas.height = height;
    ctx.fillStyle = '#fff';
    ctx.fillRect(0, 0, PAPER_WIDTH, height);
    for (const item of items) {
        if (item.image) ctx.drawImage(renderImage(item), item.x, item.y);
        else {
            const lines = textLines(ctx, item);
            ctx.fillStyle = '#000';
            ctx.textAlign = item.align;
            ctx.textBaseline = 'top';
            const x = item.x + (item.align === 'center' ? item.width / 2 : item.align === 'right' ? item.width : 0);
            const spacing = lineHeight(item);
            const top = item.y + textTop(item, lines.length);
            lines.forEach((line, index) => {
                const y = top + index * spacing;
                ctx.fillText(line, x, y, item.width);
                if (!item.underline || !line.trim()) return;
                const width = Math.min(item.width, ctx.measureText(line.trimEnd()).width);
                const start = x - (item.align === 'center' ? width / 2 : item.align === 'right' ? width : 0);
                ctx.fillRect(start, y + Math.floor(fontPixels(item)), width, Math.max(1, Math.round(fontPixels(item) / 14)));
            });
        }
    }
    const bytes = packRaster(ctx.getImageData(0, 0, PAPER_WIDTH, height).data, PAPER_WIDTH, height, Infinity);
    ctx.putImageData(new ImageData(previewPixels(bytes), PAPER_WIDTH, height), 0, 0);
    return { bytes, sendable: items.length > 0 && bytes.length <= MAX_RASTER };
}
