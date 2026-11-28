import { PAPER_WIDTH, elementHeight, renderPaper } from './paper.mjs';
import { MAX_RASTER } from './raster.mjs';

const get = id => document.getElementById(id);
const fields = {'element-text':'text',font:'font'};
const pointSizes = [6, 8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 28, 32, 36, 48, 60, 72];
const formatButtons = '[data-align],[data-valign],[data-style]';

export function mountEditor(onRaster) {
    const canvas = get('preview'), layer = get('elements'), ctx = canvas.getContext('2d');
    let draft = [], selected = null, drag, imageVersion = 0, replaceId, editingText = false;
    const undo = [], redo = [];
    const snapshot = () => ({draft: draft.map(item => ({...item})), selected});
    const current = () => draft.find(item => item.id === selected);
    function record(state = snapshot()) {
        editingText = false;
        undo.push(state);
        if (undo.length > 50) undo.shift();
        redo.length = 0;
    }
    function paint() {
        let result;
        try {
            result = renderPaper(canvas, draft);
            const maxRows = Math.floor((MAX_RASTER - 4) / Math.ceil(PAPER_WIDTH / 8));
            get('editor-status').textContent = draft.length && !result.sendable
                ? `This draft is ${canvas.height} rows tall. A single message can hold up to ${maxRows} rows. Shorten the draft to send it.`
                : '';
        } catch (error) {
            get('editor-status').textContent = error.message;
        }
        canvas.hidden = !result;
        if (result) layer.style.setProperty('--paper-ratio', `${PAPER_WIDTH} / ${canvas.height}`);
        onRaster(result?.sendable ? result.bytes : undefined);
        return result;
    }
    function position(button, element) {
        Object.assign(button.style, {left: `${element.x / PAPER_WIDTH * 100}%`, width: `${element.width / PAPER_WIDTH * 100}%`, top: `${element.y / canvas.height * 100}%`, height: `${elementHeight(ctx, element) / canvas.height * 100}%`});
    }
    function render() {
        const item = current();
        get('properties').hidden = !item;
        get('element-kind').textContent = item?.image ? 'Image' : 'Text';
        get('text-properties').hidden = Boolean(item?.image);
        get('image-properties').hidden = !item?.image;
        get('empty-paper').hidden = draft.length > 0;
        if (item) {
            if (item.image) get('image-size').textContent = `${item.width} × ${item.height} px`;
            else {
                get('font-size').textContent = `${item.size} pt`;
                get('size-minus').disabled = item.size === pointSizes[0];
                get('size-plus').disabled = item.size === pointSizes.at(-1);
                for (const button of get('properties').querySelectorAll(formatButtons)) {
                    const { style, align, valign } = button.dataset;
                    button.setAttribute('aria-pressed', style ? item[style] : align ? align === item.align : valign === item.valign);
                }
            }
        }
        if (item) for (const [id, prop] of Object.entries(fields)) if (item[prop] !== undefined && document.activeElement !== get(id)) get(id).value = item[prop];
        get('undo').disabled = !undo.length;
        get('redo').disabled = !redo.length;
        const result = paint();
        layer.replaceChildren();
        if (!result) return;
        for (const element of draft) {
            const button = document.createElement('button');
            button.className = 'element';
            button.dataset.id = element.id;
            button.setAttribute('aria-label', element.image ? 'Select image' : `Select text: ${element.text}`);
            button.setAttribute('aria-pressed', element === item);
            position(button, element);
            button.addEventListener('pointerdown', event => {
                if (event.button !== 0) return;
                if (event.pointerType === 'touch' && event.target === button) return;
                drag = {id: element.id, pointer: event.pointerId, x: event.clientX, y: event.clientY, origin: {...element, boxHeight: elementHeight(ctx, element)},  snapshot: snapshot(), scale: PAPER_WIDTH / canvas.getBoundingClientRect().width, resize: event.target.classList.contains('resize-handle')};
                button.setPointerCapture(event.pointerId);
            });
            button.addEventListener('click', () => {
                if (selected !== element.id) select(element.id);
            });
            if (element === item) for (const mode of ['move', 'resize']) {
                const handle = document.createElement('span');
                handle.className = `${mode}-handle`;
                handle.setAttribute('aria-hidden', 'true');
                if (mode === 'move') handle.textContent = '✥';
                button.append(handle);
            }
            layer.append(button);
        }
    }
    function select(id) {
        selected = id;
        render();
        if (id && matchMedia('(max-width: 799px)').matches) {
            const piece = layer.querySelector('[aria-pressed=true]');
            const view = layer.closest('.preview');
            if (!piece) return;
            const bounds = piece.getBoundingClientRect(), viewport = view.getBoundingClientRect();
            if (bounds.top < viewport.top + 16 || bounds.height > viewport.height - 32) view.scrollTop += bounds.top - viewport.top - 16;
            else if (bounds.bottom > viewport.bottom - 16) view.scrollTop += bounds.bottom - viewport.bottom + 16;
        }
    }
    function insert(data) {
        record();
        const y = Math.max(0, ...draft.map(item => item.y + elementHeight(ctx, item)));
        const id = crypto.randomUUID();
        draft.push({id, x: 0, y, width: PAPER_WIDTH, ...data});
        select(id);
    }
    function adjust(item, field, value) {
        if (typeof item[field] === 'number') {
            if (!Number.isFinite(value)) return;
            value = Math.round(value);
            if (field === 'x') value = Math.max(0, Math.min(value, PAPER_WIDTH - item.width));
            if (field === 'y') value = Math.max(0, Math.min(value, 8191));
            if (field === 'width') value = Math.max(16, Math.min(value, PAPER_WIDTH - item.x));
            if (field === 'height') value = Math.max(16, Math.min(value, 8192));
        }
        item[field] = value;
        if (item.image && field === 'width') item.height = Math.max(1, Math.round(value * item.image.height / item.image.width));
    }
    get('element-text').addEventListener('input', event => {
        const item = current();
        if (!item || item.image || event.target.value === item.text) return;
        if (!editingText) record();
        editingText = true;
        item.text = event.target.value;
        render();
    });
    get('element-text').addEventListener('blur', () => { editingText = false; });
    layer.addEventListener('dblclick', event => {
        if (!event.target.closest('.element') || !current() || current().image) return;
        get('element-text').focus();
        get('element-text').select();
    });
    for (const [id, field] of Object.entries(fields)) get(id).addEventListener('change', () => {
        const item = current();
        if (!item) return;
        const control = get(id);
        const value = control.value;
        if (value !== item[field]) { record(); adjust(item, field, value); }
        control.value = item[field];
        render();
    });
    function changeSelected(field, value) {
        const item = current();
        if (!item || item[field] === value) return;
        record();
        adjust(item, field, value);
        render();
    }
    function stepSize(direction) {
        const item = current();
        if (!item || item.image) return;
        const next = pointSizes[pointSizes.indexOf(item.size) + direction];
        if (next !== undefined) changeSelected('size', next);
    }
    get('size-minus').onclick = () => stepSize(-1);
    get('size-plus').onclick = () => stepSize(1);
    for (const button of get('properties').querySelectorAll(formatButtons)) {
        button.onclick = () => {
            const { style, align, valign } = button.dataset;
            if (style) changeSelected(style, !current()?.[style]);
            else if (align) changeSelected('align', align);
            else changeSelected('valign', valign);
        };
    }
    function move(event) {
        if (!drag || event.pointerId !== drag.pointer) return;
        const { origin, scale, resize } = drag;
        const dx = (event.clientX - drag.x) * scale, dy = (event.clientY - drag.y) * scale;
        if (!drag.moved && Math.hypot(dx, dy) < 4) return;
        const item = draft.find(element => element.id === drag.id);
        if (!item) return;
        drag.moved = true;
        selected = item.id;
        if (resize) {
            adjust(item, 'width', origin.width + dx);
            if (!item.image) adjust(item, 'height', origin.boxHeight + dy);
        } else { adjust(item, 'x', origin.x + dx); adjust(item, 'y', origin.y + dy); }
        if (paint()) for (const [index, button] of [...layer.children].entries()) position(button, draft[index]);
    }
    window.addEventListener('pointermove', move);
    window.addEventListener('pointerup', event => {
        if (!drag || event.pointerId !== drag.pointer) return;
        move(event);
        const gesture = drag;
        drag = undefined;
        if (gesture.moved) {
            record(gesture.snapshot);
            select(gesture.id);
        }
    });
    window.addEventListener('pointercancel', event => {
        if (!drag || event.pointerId !== drag.pointer) return;
        if (drag.moved) {
            ({draft, selected} = drag.snapshot);
            render();
        }
        drag = undefined;
    });
    get('add-text').onclick = () => {
        insert({text:'Text', size:12, font:'sans-serif', align:'left', valign:'top', height:0, bold:false, italic:false, underline:false});
        get('element-text').focus();
        get('element-text').select();
    };
    get('add-image').onclick = () => { replaceId = undefined; get('image').click(); };
    get('replace-image').onclick = () => { replaceId = selected; get('image').click(); };
    get('image').onchange = async () => {
        const file = get('image').files[0];
        get('image').value = '';
        if (!file) return;
        const version = ++imageVersion;
        const target = replaceId;
        replaceId = undefined;
        try {
            const image = await createImageBitmap(file);
            if (version !== imageVersion) return image.close();
            const heightFor = width => Math.max(1, Math.round(width * image.height / image.width));
            if (target) {
                const item = draft.find(element => element.id === target);
                if (!item) return image.close();
                record();
                item.image = image;
                item.height = heightFor(item.width);
                select(item.id);
            } else insert({image, height: heightFor(PAPER_WIDTH)});
        } catch { get('editor-status').textContent = 'Could not open the image.'; }
    };
    get('duplicate-element').onclick = () => {
        const item = current();
        if (!item) return;
        record();
        const id = crypto.randomUUID();
        draft.push({ ...item, id, x: Math.min(item.x + 14, PAPER_WIDTH - item.width), y: Math.min(item.y + 32, 8191) });
        select(id);
    };
    get('close-properties').onclick = () => select(null);
    get('remove-element').onclick = () => { record(); draft = draft.filter(item => item.id !== selected); select(null); };
    get('undo').onclick = () => { if (undo.length) { redo.push(snapshot()); ({draft, selected} = undo.pop()); render(); } };
    get('redo').onclick = () => { if (redo.length) { undo.push(snapshot()); ({draft, selected} = redo.pop()); render(); } };
    get('strip').closest('.preview').addEventListener('click', event => {
        if (!event.target.closest('.element')) select(null);
    });
    render();
}
