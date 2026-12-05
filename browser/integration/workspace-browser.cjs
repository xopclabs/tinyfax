const assert = require('node:assert/strict');
const { writeFile } = require('node:fs/promises');
const { join } = require('node:path');
const { pathToFileURL } = require('node:url');
const { WebSocketServer } = require('ws');
const mqtt = require('mqtt-packet');
const base = 'tinyfax-test/secure-v1';
const sleep = milliseconds => new Promise(resolve => setTimeout(resolve, milliseconds));

async function broker() {
    const retained = new Map();
    const receivers = new Map();
    for (const [byte, name] of [['02', 'Ada'], ['04', 'Lin']]) {
        const id = byte.repeat(16);
        const key = await crypto.subtle.generateKey({ name: 'ECDH', namedCurve: 'P-256' }, true, ['deriveBits']);
        const raw = Buffer.from(await crypto.subtle.exportKey('raw', key.publicKey));
        retained.set(`${base}/encryption/${id}`, { id: '07'.repeat(16), key: raw.toString('hex') });
        receivers.set(id, { name, key: key.privateKey });
    }
    retained.set(`${base}/members`, { members: [{ id: '01' + '00'.repeat(15), name: 'Alice' }, ...[...receivers].map(([id, { name }]) => ({ id, name }))] });
    const server = new WebSocketServer({ host: '127.0.0.1', port: 0 });
    await new Promise(resolve => server.once('listening', resolve));
    const published = [];
    let acknowledgeAll = false;
    const options = { protocolVersion: 5 };
    server.on('connection', socket => {
        const send = packet => socket.send(mqtt.generate(packet, options));
        const parser = mqtt.parser(options);
        parser.on('packet', packet => {
            if (packet.cmd === 'connect') send({ cmd: 'connack', reasonCode: 0 });
            if (packet.cmd === 'subscribe') {
                send({ cmd: 'suback', messageId: packet.messageId, granted: packet.subscriptions.map(() => 1) });
                for (const { topic } of packet.subscriptions) {
                    if (retained.has(topic)) send({ cmd: 'publish', topic, retain: true, payload: JSON.stringify(retained.get(topic)) });
                }
            }
            if (packet.cmd === 'publish') {
                published.push(packet);
                const reasonCode = !acknowledgeAll && (published.length > 2 || packet.topic.includes('/0404')) ? 135 : 0;
                setTimeout(() => send({ cmd: 'puback', messageId: packet.messageId, reasonCode }), 250);
            }
        });
        socket.on('message', data => parser.parse(data));
    });
    return { server, receivers, published, acknowledgeAll: () => { acknowledgeAll = true; } };
}

async function decrypt(job, privateKey) {
    const peer = await crypto.subtle.importKey('raw', job.subarray(92, 157), { name: 'ECDH', namedCurve: 'P-256' }, false, []);
    const secret = await crypto.subtle.deriveBits({ name: 'ECDH', public: peer }, privateKey, 256);
    const base = await crypto.subtle.importKey('raw', secret, 'HKDF', false, ['deriveKey']);
    const iv = job.subarray(157, 169);
    const key = await crypto.subtle.deriveKey({ name: 'HKDF', hash: 'SHA-256', salt: iv, info: Buffer.from('tinyfax/bench-job/v1/aes-gcm') }, base, { name: 'AES-GCM', length: 256 }, false, ['decrypt']);
    return Buffer.from(await crypto.subtle.decrypt({ name: 'AES-GCM', iv, additionalData: job.subarray(0, 171) }, key, job.subarray(171, -64)));
}

async function run() {
    const [tab] = await fetch('http://localhost:9222/json').then(r => r.json());
    const ws = new WebSocket(tab.webSocketDebuggerUrl);
    await new Promise(resolve => ws.addEventListener('open', resolve, { once: true }));
    let id = 0;
    const pending = new Map();
    ws.addEventListener('message', ({ data }) => {
        const message = JSON.parse(data);
        pending.get(message.id)?.(message);
    });
    const send = (method, params = {}) => new Promise((resolve, reject) => {
        const next = ++id;
        pending.set(next, message => {
            pending.delete(next);
            if (message.error) reject(new Error(message.error.message));
            else resolve(message.result);
        });
        ws.send(JSON.stringify({ id: next, method, params }));
    });
    const evaluate = async expression => {
        const { result, exceptionDetails } = await send('Runtime.evaluate', { expression, returnByValue: true });
        if (exceptionDetails) throw new Error(result.description);
        return result.value;
    };
    const { server, receivers, published, acknowledgeAll } = await broker();
    const waitFor = async expression => {
        for (let i = 0; i < 100; i++) {
            if (await evaluate(expression)) return;
            await sleep(50);
        }
        assert.fail(`Timed out waiting for ${expression}\n${await evaluate('document.body.innerText')}`);
    };
    const screenshots = process.env.TINYFAX_SCREENSHOTS;
    const capture = async name => {
        if (!screenshots) return;
        const { data } = await send('Page.captureScreenshot');
        await writeFile(join(screenshots, `${name}.png`), Buffer.from(data, 'base64'));
    };
    try {
        await send('Page.enable');
        await send('Page.setBypassCSP', { enabled: true });
        await send('Page.navigate', { url: 'about:blank' });
        await waitFor(`location.href === 'about:blank'`);
        const { identifier } = await send('Page.addScriptToEvaluateOnNewDocument', { source: `
            window.tinyfaxTestBroker = true;
            window.WebSocket = class extends WebSocket {
                constructor(url, protocols) {
                    if (new URL(url).hostname !== 'mqtt.flespi.io') throw new Error('Unexpected WebSocket URL');
                    super('ws://127.0.0.1:${server.address().port}', protocols);
                }
            };
        ` });
        await send('Emulation.setDeviceMetricsOverride', { width: 1280, height: 900, deviceScaleFactor: 1, mobile: false });
        await send('Page.navigate', { url: 'http://localhost:8080/' });
        await waitFor(`location.port === '8080' && document.querySelector('#enrollment h1')?.textContent === 'Connect this browser' && document.querySelector('#enrollment').checkVisibility()`);
        assert.equal(await evaluate(`document.querySelector('#settings-nav').checkVisibility()`), false);
        await send('Page.navigate', { url: 'http://localhost:8080/bench' });
        await waitFor(`location.pathname === '/bench' && document.readyState === 'complete' && document.documentElement.hasAttribute('data-bench')`);
        assert.equal(await evaluate('window.tinyfaxTestBroker'), true);
        assert.equal(await evaluate('document.querySelector("header").innerText'), 'tinyfax');
        assert.equal(await evaluate(`document.querySelector('header [role=img]') === null`), true);
        assert.equal(await evaluate('document.body.innerText.includes("Sender token")'), false);
        await evaluate('document.querySelector("[aria-label=Settings]").click()');
        await new Promise(resolve => setTimeout(resolve, 100));
        const settings = await evaluate('document.body.innerText');
        assert.doesNotMatch(settings, /Printer readiness|Printer status/);
        assert.match(settings, /Sender token/);
        await capture('settings');
        await evaluate(`document.querySelector('#token').value = 'test-token'; document.querySelector('#save-sender').click()`);
        await waitFor(`document.querySelector('#recipient').textContent.includes('Lin')`);
        await evaluate(`document.querySelector('#settings a').click()`);
        await waitFor(`document.querySelector('main').checkVisibility()`);
        assert.match(await evaluate(`document.querySelector('#recipient').innerText`), /Ada/);
        assert.doesNotMatch(await evaluate(`document.querySelector('#recipient').innerText`), /sent|received/);
        assert.doesNotMatch(await evaluate(`document.querySelector('#people').innerText`), /2 members|Printer status/);
        assert.equal(await evaluate(`document.querySelectorAll('#recipient [aria-label^="Printer"]').length`), 0);
        assert.equal(await evaluate(`document.querySelector('#recipient button:disabled').innerText.includes('Alice (you)')`), true);
        const click = selector => evaluate(`document.querySelector(${JSON.stringify(selector)}).click()`);
        const targets = () => evaluate(`Array.from(document.querySelectorAll('#targets > span'), chip => chip.firstChild.textContent)`);
        await click('#recipient button:first-child');
        await click('#recipient button:nth-child(2)');
        assert.equal(await evaluate(`getComputedStyle(document.querySelector('#recipient button[aria-pressed=true]')).backgroundColor`), 'rgb(233, 246, 239)');
        assert.doesNotMatch(await evaluate(`document.querySelector('#recipient').innerText`), /✓/);
        assert.equal(await evaluate(`document.querySelector('#targets').checkVisibility() && document.querySelector('#targets').getBoundingClientRect().width > 0`), false);
        await click('#recipient button:first-child');
        assert.deepEqual(await targets(), ['Lin']);
        await send('Emulation.setDeviceMetricsOverride', { width: 430, height: 820, deviceScaleFactor: 1, mobile: true });
        await send('Emulation.setTouchEmulationEnabled', { enabled: true });
        await capture('narrow-people');
        const touch = async (selector, duration = 0) => {
            const [x, y] = await evaluate(`(() => { const r = document.querySelector(${JSON.stringify(selector)}).getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; })()`);
            await send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y }] });
            if (duration) await sleep(duration);
            await send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
        };
        await touch('#recipient button:first-child');
        await waitFor(`document.querySelector('#paper').checkVisibility()`);
        assert.deepEqual(await targets(), ['Ada']);
        await click('#back');
        await touch('#recipient button:first-child', 650);
        await waitFor(`document.body.innerText.includes('Compose for 1')`);
        await click('#cancel-multi');
        assert.equal(await evaluate(`document.querySelector('#open-paper').checkVisibility()`), false);
        await touch('#recipient button:first-child', 650);
        await touch('#recipient button:nth-child(2)');
        await waitFor(`document.body.innerText.includes('Compose for 2')`);
        await click('#open-paper');
        assert.deepEqual(await targets(), ['Ada', 'Lin']);
        await click('#add-text');
        assert.equal(await evaluate(`document.querySelector('#properties').checkVisibility()`), true);
        const inlineText = '#elements textarea';
        const inlineValue = () => evaluate(`document.activeElement.matches('${inlineText}') && document.activeElement.value`);
        assert.equal(await inlineValue(), 'Text');
        await evaluate(`document.activeElement.blur()`);
        await touch('[aria-label="Select text: Text"]');
        assert.equal(await inlineValue(), 'Text');
        await send('Input.insertText', { text: '\nSecond line' });
        assert.equal(await inlineValue(), 'Text\nSecond line');
        await click('#undo');
        assert.equal(await evaluate(`Boolean(document.querySelector('[aria-label="Select text: Text"]'))`), true);
        await click('#redo');
        assert.equal(await evaluate(`document.querySelector('.element').getAttribute('aria-label')`), 'Select text: Text\nSecond line');
        await click('#undo');
        const toolbar = () => evaluate(`Array.from(document.querySelectorAll('.toolbar button'), button => button.id)`);
        const actions = ['add-text', 'add-image', 'undo', 'redo', 'send-compose'];
        assert.deepEqual(await toolbar(), actions);
        assert.equal(await evaluate(`Math.abs(document.querySelector('#add-text').getBoundingClientRect().top - document.querySelector('#send-compose').getBoundingClientRect().top) < 3`), true);
        assert.equal(await evaluate(`document.querySelector('#paper footer') === null`), true);
        assert.equal(await evaluate(`Math.abs(document.querySelector('#properties').getBoundingClientRect().bottom - document.querySelector('#paper').getBoundingClientRect().bottom) < 2`), true);
        await click('[aria-label="Increase size"]');
        const size = () => evaluate(`document.querySelector('[aria-label="Font size"]').textContent`);
        assert.equal(await size(), '20 pt');
        await click('[aria-label="Decrease size"]');
        assert.equal(await size(), '18 pt');
        assert.equal(await evaluate(`document.querySelector('#font').value`), 'DejaVu Sans');
        assert.equal(await evaluate(`Boolean(document.querySelector('input[type=color]'))`), false);
        const ink = () => evaluate(`(() => {
            const canvas = document.querySelector('#preview');
            const data = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
            const ink = [];
            for (let i = 0; i < data.length; i += 4) if (data[i] === 0) ink.push(i / 4);
            return ink;
        })()`);
        for (const label of ['Bold', 'Italic', 'Underline']) {
            const before = await ink();
            await click('[aria-label="' + label + '"]');
            assert.notDeepEqual(await ink(), before);
        }
        await capture('narrow-paper');
        await click('#duplicate-element');
        assert.equal(await evaluate(`document.querySelectorAll('[aria-label="Select text: Text"]').length`), 2);
        await click('#undo');
        assert.equal(await evaluate(`document.querySelectorAll('[aria-label="Select text: Text"]').length`), 1);
        await click('#redo');
        assert.equal(await evaluate(`document.querySelectorAll('[aria-label="Select text: Text"]').length`), 2);
        await send('Emulation.setDeviceMetricsOverride', { width: 1280, height: 900, deviceScaleFactor: 1, mobile: false });
        await waitFor(`innerWidth === 1280`);
        const paperWidth = () => evaluate(`document.querySelector('#strip').getBoundingClientRect().width`);
        const selectedWidth = await paperWidth();
        await capture('desktop');
        await click('#close-properties');
        assert.equal(await paperWidth(), selectedWidth);
        assert.equal(selectedWidth, 576);
        assert.deepEqual(await toolbar(), actions);
        assert.equal(await evaluate(`document.querySelector('#preview').width`), 384);
        const drag = async (selector, dx, dy, left = false) => {
            const [x, y] = await evaluate(`(() => { const r = document.querySelector(${JSON.stringify(selector)}).getBoundingClientRect(); return [r.x + (${left} ? 1 : r.width / 2), r.y + r.height / 2]; })()`);
            await send('Input.dispatchMouseEvent', { type: 'mousePressed', button: 'left', x, y, clickCount: 1 });
            await send('Input.dispatchMouseEvent', { type: 'mouseMoved', buttons: 1, x: x + dx, y: y + dy });
            await send('Input.dispatchMouseEvent', { type: 'mouseReleased', button: 'left', x: x + dx, y: y + dy, clickCount: 1 });
        };
        const text = '[aria-label="Select text: Text"]';
        const bounds = () => evaluate(`(() => { const r = document.querySelector(${JSON.stringify(text)}).getBoundingClientRect(); return { y: r.y, width: r.width }; })()`);
        const initial = await bounds();
        await drag(text, 0, 0, true);
        assert.equal(await inlineValue(), 'Text');
        await send('Input.insertText', { text: 'Before ' });
        assert.equal(await inlineValue(), 'Before Text');
        await click('#undo');
        await drag('.move-handle', 0, 9);
        assert.equal((await bounds()).y, initial.y + 9);
        await drag('.resize-handle', -30, 0);
        assert.equal((await bounds()).width, initial.width - 30);
        await click('#undo');
        assert.equal((await bounds()).width, initial.width);
        await click('#undo');
        assert.deepEqual(await bounds(), initial);
        await click(text);
        await drag('.resize-handle', -5, 12);
        const alignedInk = await ink();
        await click('[aria-label="Align bottom"]');
        const bottomInk = await ink();
        assert(bottomInk[0] > alignedInk[0]);
        await click('#undo');
        assert.deepEqual(await ink(), alignedInk);
        await click('#redo');
        assert.deepEqual(await ink(), bottomInk);
        await click('[aria-label="Align middle"]');
        const middleInk = await ink();
        assert(middleInk[0] > alignedInk[0] && middleInk[0] < bottomInk[0]);
        await evaluate(`{
            const image = document.createElement('canvas'); image.width = 1; image.height = 4;
            image.toBlob(blob => {
                const transfer = new DataTransfer();
                transfer.items.add(new File([blob], 'tall.png', { type: 'image/png' }));
                const input = document.querySelector('input[type=file]');
                input.files = transfer.files;
                input.dispatchEvent(new Event('change', { bubbles: true }));
            });
        }`);
        await waitFor(`document.querySelector('[aria-label="Select image"]')`);
        assert.match(await evaluate(`document.querySelector('#image-size').textContent`), /384 × 1536 px/);
        assert.equal(await evaluate(`(() => { const view = document.querySelector('.preview'); view.scrollTop = 50; return view.scrollTop === 50; })()`), true);
        assert.equal(await evaluate(`document.querySelector('#send-compose').disabled`), true);
        assert.match(await evaluate(`document.querySelector('#editor-status').innerText`), /A single message can hold up to 1365 rows/);
        await click('#remove-element');
        assert.equal(await evaluate(`Boolean(document.querySelector('[aria-label="Select image"]'))`), false);
        assert.doesNotMatch(await evaluate('document.body.innerText'), /Save PNG/);
        const preview = () => evaluate(`(() => {
            const canvas = document.querySelector('canvas[aria-label="Monochrome print preview"]');
            const { width, height } = canvas;
            const rgba = canvas.getContext('2d').getImageData(0, 0, width, height).data;
            return { width, height, pixels: Array.from(rgba.filter((_, i) => i % 4 === 0)) };
        })()`);
        const addGrayImage = async () => {
            const count = await evaluate(`document.querySelectorAll('[aria-label="Select image"]').length`);
            await evaluate(`{
                const canvas = document.createElement('canvas'); canvas.width = 384; canvas.height = 8;
                const ctx = canvas.getContext('2d'); ctx.fillStyle = '#808080'; ctx.fillRect(0, 0, canvas.width, canvas.height);
                canvas.toBlob(blob => {
                    const transfer = new DataTransfer();
                    transfer.items.add(new File([blob], 'gray.png', { type: 'image/png' }));
                    const input = document.querySelector('input[type=file]');
                    input.files = transfer.files;
                    input.dispatchEvent(new Event('change', { bubbles: true }));
                });
            }`);
            await waitFor(`document.querySelectorAll('[aria-label="Select image"]').length === ${count + 1}`);
        };
        await addGrayImage();
        await addGrayImage();
        assert.equal(await evaluate(`document.querySelector('#image-dither')?.checked`), true);
        const dithered = await preview();
        const imagePixels = 384 * 8;
        assert.deepEqual([...new Set(dithered.pixels.slice(-imagePixels))].sort((a, b) => a - b), [0, 255]);
        await click('#image-dither');
        const thresholded = await preview();
        assert.deepEqual(thresholded.pixels.slice(0, -imagePixels), dithered.pixels.slice(0, -imagePixels));
        assert(thresholded.pixels.slice(-imagePixels).every(pixel => pixel === 255));
        await click('#undo');
        assert.deepEqual(await preview(), dithered);
        await click('#redo');
        assert.deepEqual(await preview(), thresholded);
        await evaluate(`{
            const slider = document.querySelector('#image-tone');
            slider.value = slider.min;
            slider.dispatchEvent(new Event('input'));
            slider.dispatchEvent(new Event('change'));
        }`);
        const darkened = await preview();
        await click('#undo');
        assert.deepEqual(await preview(), thresholded);
        await click('#redo');
        const before = await preview();
        assert.deepEqual(before, darkened);
        assert.deepEqual(before.pixels.slice(0, -imagePixels), thresholded.pixels.slice(0, -imagePixels));
        assert(before.pixels.slice(-imagePixels).every(pixel => pixel === 0));
        assert.deepEqual([...new Set(before.pixels)].sort((a, b) => a - b), [0, 255]);
        await click('#send-compose');
        await waitFor(`document.querySelector('#compose-status').textContent === 'Sending…'`);
        assert.equal(await evaluate(`document.querySelector('.editor-body').inert && document.querySelector('#send-compose').disabled`), true);
        await waitFor(`document.querySelector('#send-compose').getAttribute('aria-label') === 'Sent'`);
        assert.equal(await evaluate(`document.querySelector('#compose-status').textContent.includes('Lin')`), false);
        await waitFor(`!document.querySelector('#empty-paper').hidden`);
        await waitFor(`document.querySelector('#send-compose').textContent === 'Send'`);
        await click('#add-text');
        await evaluate(`(() => { const field = document.querySelector('#paper-text'); field.value = 'Density'; field.dispatchEvent(new Event('input')); })()`);
        await addGrayImage();
        await waitFor(`!document.querySelector('#send-compose').disabled`);
        assert.equal(published.length, 2);
        const received = new Set();
        for (const { topic, payload } of published) {
            const recipient = topic.split('/').at(-3);
            assert(receivers.has(recipient));
            received.add(recipient);
            const raster = await decrypt(payload, receivers.get(recipient).key);
            assert.equal(raster.readUInt16BE(0), before.width);
            assert.equal(raster.readUInt16BE(2), before.height);
            const pixels = Array.from(raster.subarray(4)).flatMap(byte => Array.from({ length: 8 }, (_, bit) => byte & (128 >> bit) ? 0 : 255));
            assert.deepEqual(pixels, before.pixels);
        }
        assert.equal(received.size, 2);
        assert(published.every(({ payload }) => payload[3] === 1));
        const [upgraded, legacy] = receivers.keys();
        await evaluate(`document.documentElement.dataset.printDensity = ${JSON.stringify(upgraded)}`);
        await click('#send-compose');
        await waitFor(`!document.querySelector('#send-compose').disabled`);
        assert.equal(await evaluate(`document.querySelector('#compose-status').textContent`), 'Could not confirm sending.');
        assert.equal(await evaluate(`document.querySelector('#empty-paper').hidden && !document.querySelector('.editor-body').inert`), true);
        const rollout = new Map(published.slice(2).map(({ topic, payload }) => [topic.split('/').at(-3), payload]));
        assert.equal(rollout.get(upgraded)[3], 2);
        assert.equal(rollout.get(upgraded)[171], 0);
        assert.equal(rollout.get(legacy)[3], 1);
        await evaluate(`document.documentElement.dataset.printDensity = 'enabled'`);
        const checkDensity = async expected => {
            const previous = published.length;
            await click('#send-compose');
            await waitFor(`!document.querySelector('#send-compose').disabled`);
            const next = published.slice(previous);
            assert.equal(next.length, 2);
            assert(next.every(({ payload }) => payload[3] === 2 && payload[171] === expected));
        };
        await checkDensity(0);
        await click('[aria-label="Select image"]');
        await click('#remove-element');
        await checkDensity(4);
        while (await evaluate(`Boolean(document.querySelector('.text-element'))`)) {
            await click('.text-element');
            await click('#remove-element');
        }
        await addGrayImage();
        await checkDensity(0);
        acknowledgeAll();
        await click('#send-compose');
        await waitFor(`document.querySelector('#send-compose').getAttribute('aria-label') === 'Sent' && !document.querySelector('#empty-paper').hidden`);
        await send('Page.removeScriptToEvaluateOnNewDocument', { identifier });
        if (screenshots) {
            const reference = pathToFileURL(join(__dirname, '../../.scratch/tinyfax_prototype.html')).href;
            await send('Page.navigate', { url: reference });
            await waitFor(`location.href === ${JSON.stringify(reference)} && document.querySelector('.people-row')`);
            await capture('prototype-desktop');
            await click('#settings-nav');
            await waitFor(`location.hash === '#settings'`);
            await capture('prototype-settings');
            await click('#settings-back');
            await send('Emulation.setDeviceMetricsOverride', { width: 430, height: 820, deviceScaleFactor: 1, mobile: true });
            await waitFor(`innerWidth === 430 && location.hash === '#compose'`);
            await capture('prototype-narrow-people');
            await touch('.people-row');
            await click('#add-text');
            await sleep(100);
            await capture('prototype-narrow-paper');
        }
    } finally {
        for (const socket of server.clients) socket.terminate();
        server.close();
        ws.close();
    }
}

run().catch(error => { console.error(error); process.exitCode = 1; });
