const assert = require('node:assert/strict');
const { execFileSync } = require('node:child_process');
const { createServer } = require('node:http');
const { mkdtempSync, readFileSync, readdirSync, rmSync } = require('node:fs');
const { tmpdir } = require('node:os');
const { join, resolve } = require('node:path');
const { chromium } = require('playwright-core');
const { WebSocketServer } = require('ws');
const mqtt = require('mqtt-packet');

const root = 'tinyfax-test/pages-fixture';
const member = '01'.repeat(16);
const prefix = '/tinyfax/';
const expectedFiles = ['DejaVuSans-Bold.ttf', 'DejaVuSans-BoldOblique.ttf', 'DejaVuSans-LICENSE.txt', 'DejaVuSans-Oblique.ttf', 'DejaVuSans.ttf', 'composer.mjs', 'editor.mjs', 'index.html', 'mqtt.js', 'paper.mjs', 'raster.mjs', 'secure-job.mjs', 'sender.js', 'workspace.css'];

async function run() {
    const folder = mkdtempSync(join(tmpdir(), 'tinyfax-pages-'));
    const key = await crypto.subtle.generateKey({ name: 'ECDH', namedCurve: 'P-256' }, false, ['deriveBits']);
    const raw = Buffer.from(await crypto.subtle.exportKey('raw', key.publicKey)).toString('hex');
    const types = { html: 'text/html', css: 'text/css', mjs: 'text/javascript', js: 'text/javascript', ttf: 'font/ttf' };
    const requests = [], jobs = [], enrollment = [];
    let approve = false, revoked = false, retainedPresenceExpiry = 30, approvalDelay = 0;
    const http = createServer((req, response) => {
        requests.push(req.url);
        const pathname = new URL(req.url, 'http://localhost').pathname;
        const file = pathname === prefix ? 'index.html' : pathname.slice(prefix.length);
        if (!req.url.startsWith(prefix) || !expectedFiles.includes(file)) return response.writeHead(404).end();
        response.writeHead(200, { 'content-type': types[file.split('.').at(-1)] }).end(readFileSync(join(folder, file)));
    });
    const ws = new WebSocketServer({ server: http });
    const options = { protocolVersion: 5 };
    const presenceTopic = `${root}/presence/${member}`;
    const presenceSubscribers = new Set();
    const presencePacket = (payload, expiry, retain = false) => ({
        cmd: 'publish', topic: presenceTopic, payload, retain,
        properties: expiry === undefined ? undefined : { messageExpiryInterval: expiry },
    });
    const publishLive = (payload, expiry) => {
        const bytes = mqtt.generate(presencePacket(payload, expiry), options);
        for (const socket of presenceSubscribers) socket.send(bytes);
    };
    const publishName = (id, payload) => {
        const bytes = mqtt.generate({ cmd: 'publish', topic: `${root}/name/${id}`, payload, retain: true }, options);
        for (const socket of presenceSubscribers) socket.send(bytes);
    };
    ws.on('connection', socket => {
        socket.on('close', () => presenceSubscribers.delete(socket));
        const send = packet => socket.send(mqtt.generate(packet, options));
        const record = (topic, payload) => send({ cmd: 'publish', topic, payload: JSON.stringify(payload), retain: true });
        const parser = mqtt.parser(options);
        parser.on('packet', p => {
            if (p.cmd === 'connect') send({ cmd: 'connack', reasonCode: 0 });
            if (p.cmd === 'subscribe') {
                send({ cmd: 'suback', messageId: p.messageId, granted: p.subscriptions.map(() => 1) });
                for (const { topic } of p.subscriptions) {
                    if (topic === `${root}/presence/+`) {
                        presenceSubscribers.add(socket);
                        if (retainedPresenceExpiry) send(presencePacket('online', retainedPresenceExpiry, true));
                    }
                    if (topic === `${root}/members`) record(topic, { members: [{ id: member, name: 'Carol' }] });
                    if (topic === `${root}/encryption/+`) record(`${root}/encryption/${member}`, { id: '02'.repeat(16), key: raw });
                    if (topic === `${root}/signing/${member}` && approve && enrollment.length) {
                        if (approvalDelay) setTimeout(() => record(topic, { keys: revoked ? [] : [enrollment.at(-1)] }), approvalDelay);
                        else record(topic, { keys: revoked ? [] : [enrollment.at(-1)] });
                    }
                }
            }
            if (p.cmd !== 'publish') return;
            if (p.topic === `${root}/enroll/${member}`) {
                enrollment.push(JSON.parse(p.payload));
                if (approve) record(`${root}/signing/${member}`, { keys: [enrollment.at(-1)] });
            } else jobs.push(p);
            if (p.qos === 1) send({ cmd: 'puback', messageId: p.messageId });
        });
        socket.on('message', data => parser.parse(data));
    });
    let browser;
    try {
        execFileSync(process.execPath, [resolve(__dirname, '../build-pages.cjs'), folder]);
        assert.deepEqual(readdirSync(folder).sort(), expectedFiles);
        const entry = readFileSync(join(folder, 'index.html'), 'utf8');
        assert.doesNotMatch(entry, /data-bench|id="bench-setup"|Sender token|Show browser public key/);
        await new Promise(resolve => http.listen(0, '127.0.0.1', resolve));
        const url = `http://127.0.0.1:${http.address().port}${prefix}`;
        browser = await chromium.launch({ executablePath: process.env.CHROMIUM || '/etc/profiles/per-user/xopc/bin/chromium' });
        const page = await browser.newPage({ viewport: { width: 1100, height: 800 } });
        const errors = [];
        page.on('pageerror', error => errors.push(error.message));
        const redirectBroker = port => {
            const WebSocketImpl = window.WebSocket;
            window.WebSocket = class extends WebSocketImpl {
                constructor(url, protocols) {
                    if (new URL(url).hostname !== 'mqtt.flespi.io') throw Error('Unexpected WebSocket endpoint');
                    super(`ws://127.0.0.1:${port}`, protocols);
                }
            };
        };
        await page.addInitScript(redirectBroker, http.address().port);
        await page.goto(url);
        assert.equal(await page.evaluate(() => typeof mqtt.connect), 'function');
        await page.getByRole('heading', { name: 'Connect this browser' }).waitFor();
        assert.equal(await page.locator('#workspace').isVisible(), false);
        assert.equal(await page.locator('#settings-nav').isVisible(), false);
        assert.equal(await page.getByRole('link', { name: 'Enroll another browser' }).isVisible(), false);
        assert.equal(await page.locator('#token, #signer').count(), 0);
        const code = new URLSearchParams({ member, root, credential: 'fixture-credential' });
        await page.getByLabel('Enrollment link or code').fill('invalid');
        await page.getByRole('button', { name: 'Connect', exact: true }).click();
        assert.match(await page.locator('#enrollment-status').innerText(), /Invalid printer enrollment/);
        await page.getByLabel('Enrollment link or code').fill(`${url}#${code}`);
        await page.getByRole('button', { name: 'Connect', exact: true }).click();
        await page.waitForFunction(() => document.querySelector('#enrollment-status').textContent.includes('not approved yet'), null, { timeout: 12000 })
            .catch(error => { throw Error(`${error.message} (${errors.join('; ')})`); });
        assert.equal(enrollment.length, 1);
        assert.equal(await page.locator('#workspace').isVisible(), false);
        assert.equal(await page.getByLabel('Enrollment link or code').inputValue(), '');
        approve = true;
        await page.getByRole('button', { name: 'Retry enrollment' }).click();
        await page.locator('#workspace').waitFor();
        assert.deepEqual(enrollment[1], enrollment[0]);
        await page.goto(`${url}?prefilled#${code}`);
        await page.locator('#workspace').waitFor();
        assert.equal(new URL(page.url()).hash, '#compose');
        assert.equal(enrollment.length, 2);
        await page.reload();
        await page.locator('#workspace').waitFor();
        await page.getByRole('link', { name: 'Settings', exact: true }).click();
        const enroll = page.getByRole('link', { name: 'Enroll another browser' });
        await enroll.waitFor();
        const printerUrl = `http://tinyfax-${member.slice(0, 8)}.local/`;
        assert.equal(await enroll.getAttribute('href'), printerUrl);
        await page.locator('#printer-member').filter({ hasText: 'Carol' }).waitFor();
        assert.equal(await page.getByRole('link', { name: '192.168.4.1' }).isVisible(), false);
        await page.setViewportSize({ width: 390, height: 780 });
        await page.locator('#settings summary').click();
        assert.equal(await page.getByRole('link', { name: '192.168.4.1' }).isVisible(), true);
        assert.match(await page.locator('#settings').innerText(), new RegExp(`Tinyfax-${member.slice(0, 8)}`));
        assert.match(await page.locator('#settings').innerText(), /192\.168\.4\.1/);
        await page.context().route(printerUrl, route => route.fulfill({ contentType: 'text/plain', body: 'Printer Settings' }));
        const [printerPage] = await Promise.all([page.waitForEvent('popup'), enroll.click()]);
        await printerPage.waitForURL(printerUrl);
        await printerPage.close();
        assert.equal(enrollment.length, 2);
        await page.setViewportSize({ width: 1280, height: 900 });
        await page.locator('#settings a[href="#compose"]').click();
        const self = page.locator('#recipient button').filter({ hasText: 'Carol (you)' });
        await self.locator('[aria-label="Online"]').waitFor();
        await self.click();
        assert.equal(await self.getAttribute('aria-pressed'), 'true');
        publishName('09'.repeat(16), 'Not admitted');
        publishName(member, 'Carol Example');
        const renamed = page.locator('#recipient button').filter({ hasText: 'Carol Example (you)' });
        await renamed.waitFor({ timeout: 2000 });
        assert.equal(await renamed.getAttribute('aria-pressed'), 'true');
        assert.equal(await page.locator('#recipient button').count(), 1);
        publishName(member, '');
        await self.waitFor();
        assert.equal(await page.locator('#my-printer, .status-dot, .print-counts').count(), 0);
        await page.getByRole('button', { name: 'Add text' }).click();
        await page.getByRole('button', { name: 'Send', exact: true }).click();
        await page.waitForFunction(() => document.querySelector('#compose-status').textContent === '' && !document.querySelector('#empty-paper').hidden && document.querySelector('#send-compose').textContent === 'Send');
        assert.equal(jobs.length, 1);
        assert.equal(jobs[0].topic, `${root}/to/${member}`);
        await page.setViewportSize({ width: 390, height: 780 });
        await self.tap().catch(() => self.click());
        await page.locator('#paper').waitFor({ state: 'visible' });
        assert.equal(await page.locator('#targets').innerText(), 'Carol');
        assert.deepEqual(errors, []);
        await page.setViewportSize({ width: 1280, height: 900 });
        retainedPresenceExpiry = 0;
        approvalDelay = 600;
        await page.reload();
        await page.getByRole('status', { name: 'Loading Tinyfax' }).waitFor({ timeout: 500 });
        assert.equal(await page.getByRole('heading', { name: 'Connect this browser' }).isVisible(), false);
        approvalDelay = 0;
        await self.locator('[aria-label="Online"]').waitFor();
        await self.locator('[aria-label="Unknown"]').waitFor({ timeout: 5000 });
        publishLive('online');
        publishLive('online', 1);
        await self.locator('[aria-label="Online"]').waitFor();
        await self.locator('[aria-label="Unknown"]').waitFor({ timeout: 2500 });
        publishLive('online', 1);
        await self.locator('[aria-label="Online"]').waitFor();
        publishLive('online', 4);
        await page.waitForTimeout(1250);
        assert.equal(await self.locator('[aria-label="Online"]').count(), 1);
        publishLive('offline');
        await self.locator('[aria-label="Offline"]').waitFor({ timeout: 1000 });
        publishLive('online');
        await self.locator('[aria-label="Unknown"]').waitFor({ timeout: 1000 });
        retainedPresenceExpiry = 1;
        const fresh = await browser.newPage();
        await fresh.addInitScript(redirectBroker, http.address().port);
        await fresh.goto(`${url}#${code}`);
        await fresh.locator('#workspace').waitFor();
        assert.equal(new URL(fresh.url()).hash, '#compose');
        assert.equal(enrollment.length, 3);
        await fresh.locator('#recipient [aria-label="Online"]').waitFor();
        await fresh.locator('#recipient [aria-label="Unknown"]').waitFor({ timeout: 2500 });
        revoked = true;
        await fresh.reload();
        await fresh.getByText(/This browser is no longer approved/).waitFor();
        assert.equal(await fresh.locator('#workspace').isVisible(), false);
        assert.equal(enrollment.length, 3);
        assert.equal(await page.evaluate(() => document.fonts.check('24px "DejaVu Sans"')), true);
        revoked = false;
        const local = await browser.newPage({ bypassCSP: true });
        await local.addInitScript(redirectBroker, http.address().port);
        await local.goto('http://127.0.0.1:8080/');
        await local.getByLabel('Enrollment link or code').fill(`https://xopclabs.github.io/tinyfax/#${code}`);
        await local.getByRole('button', { name: 'Connect', exact: true }).click();
        await local.locator('#workspace').waitFor();
        assert.equal(enrollment.length, 4);
        for (const file of expectedFiles.filter(file => !file.endsWith('.txt'))) assert(requests.includes(file === 'index.html' ? prefix : prefix + file), file);
        console.log('PASS static project path, hosted Settings, enrollment retry and restore, desktop and narrow self-send');
    } finally {
        await browser?.close();
        for (const socket of ws.clients) socket.terminate();
        ws.close();
        if (http.listening) await new Promise(resolve => http.close(resolve));
        rmSync(folder, { recursive: true, force: true });
    }
}

run().catch(error => { console.error(error.message); process.exitCode = 1; });
