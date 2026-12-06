const assert = require('node:assert/strict');
const { chromium } = require('playwright-core');
const { readFileSync } = require('node:fs');
const { resolve } = require('node:path');

async function run() {
    const printer = process.env.TINYFAX_LOCAL_SETTINGS_URL;
    const url = printer ?? 'http://127.0.0.1:8080/printer-fixture/';
    const browser = await chromium.launch({ executablePath: process.env.CHROMIUM || '/etc/profiles/per-user/xopc/bin/chromium' });
    try {
        const page = await browser.newPage({ viewport: { width: 390, height: 830 }, isMobile: true, hasTouch: true });
        if (printer) {
            await page.goto(url);
            await page.getByLabel('Printer PIN', { exact: true }).waitFor({ timeout: 5000 });
            assert.equal(await page.locator('#choose-pin').isVisible(), false);
        } else {
            const read = path => readFileSync(resolve(__dirname, '../..', path), 'utf8');
            const shell = read('browser/index.html').split('<section id="enrollment"')[0]
                .replace('<html lang="en">', '<html lang="en" data-local>').replace('href="#compose"', 'href="./"');
            await page.route(url, route => route.fulfill({ contentType: 'text/html; charset=utf-8', body:
                shell + read('firmware/main/local_settings.html') + '<script src="./local_settings.js" defer></script>' }));
            await page.route(`${url}workspace.css`, route => route.fulfill({ contentType: 'text/css', body: read('browser/workspace.css') }));
            await page.route(`${url}local_settings.js`, route => route.fulfill({ contentType: 'text/javascript', body: read('firmware/main/local_settings.js') }));
        }
        const state = { locked: false, named: false, wifi: false, pin: false, online: false, complete: false, started: false, open: false, url: 'https://example.test/tinyfax/' };
        const actions = [];
        await page.route('**/settings', async route => {
            const { action, name } = route.request().postDataJSON();
            actions.push(action);
            if (action === 'name') {
                assert.equal(name, 'Alice Example');
                state.named = true;
            }
            if (action === 'wifi') Object.assign(state, { wifi: true, saved: true, online: true });
            if (action === 'pin') state.pin = true;
            let response = state;
            if (action === 'initial') {
                Object.assign(state, { started: true, open: true });
                response = { ...state, root: 'tinyfax-fixture', member: '01'.repeat(16), credential: 'fixture-only' };
            }
            await route.fulfill({ json: response });
        });
        await page.addInitScript(() => { document.execCommand = () => false; });
        await page.goto(url);
        assert(await page.evaluate(() => [...document.styleSheets].some(style => style.href.endsWith('/workspace.css'))));
        await page.getByLabel('Display name').waitFor({ timeout: 2000 });
        assert.equal(await page.locator('#wifi').isVisible(), false);
        await page.getByLabel('Display name').fill('Alice Example');
        await page.getByRole('button', { name: 'Continue', exact: true }).click();
        await page.locator('#ssid').waitFor();
        await page.reload();
        await page.locator('#ssid').waitFor();
        assert.equal(await page.getByLabel('Display name').isVisible(), false);
        await page.locator('#ssid').fill('Test home Wi-Fi');
        await page.getByRole('button', { name: 'Connect', exact: true }).click();
        await page.getByRole('heading', { name: 'Choose a Printer PIN' }).waitFor();
        assert.equal(await page.locator('#unlock').isVisible(), false);
        await page.reload();
        await page.getByRole('heading', { name: 'Choose a Printer PIN' }).waitFor();
        assert.equal(await page.locator('#wifi').isVisible(), false);
        await page.getByLabel('New PIN').fill('123456');
        await page.getByRole('button', { name: 'Save PIN' }).click();
        await page.getByRole('heading', { name: 'Enroll this browser' }).waitFor();
        const link = page.getByRole('link', { name: 'Open Tinyfax', exact: true });
        const href = await link.getAttribute('href');
        assert.match(href, /^https:\/\/example\.test\/tinyfax\/#/);
        assert.equal(await page.locator('#handoff input:visible').count(), 0);
        if (process.env.TINYFAX_SETTINGS_SCREENSHOT) await page.screenshot({ path: process.env.TINYFAX_SETTINGS_SCREENSHOT });
        await page.getByRole('button', { name: 'Copy code' }).click();
        assert.equal(await page.getByLabel('Copy this value').inputValue(), new URL(href).hash.slice(1));
        await page.getByRole('button', { name: 'Copy link' }).click();
        assert.equal(await page.getByLabel('Copy this value').inputValue(), href);
        await page.context().route('https://example.test/**', route => route.fulfill({ body: 'Enrollment destination' }));
        const [target] = await Promise.all([page.waitForEvent('popup'), link.click()]);
        await target.getByText('Enrollment destination').waitFor();
        assert.equal(target.url(), href);
        assert.deepEqual(actions.filter(action => action !== 'state'), ['name', 'wifi', 'pin', 'initial']);
        console.log('PASS printer stylesheet and LAN lock; fixture onboarding order, resume, link and code');
    } finally { await browser.close(); }
}

run().catch(error => { console.error(error.message); process.exitCode = 1; });
