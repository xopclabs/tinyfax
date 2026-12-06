import { encodeFixtureJob, JOB_VALIDITY_SECONDS } from './secure-job.mjs';
import { mountEditor } from './editor.mjs';
import { getSigningPair, requestResult } from './sender.js';

const get = id => document.getElementById(id);
const bench = { root: 'tinyfax-test/secure-v1', member: '01' + '00'.repeat(15), signer: '03' + '00'.repeat(15) };
let identity = bench;
let restoring = true, startupError = '';
let memberDirectory;
const signingScope = () => identity === bench ? 'signer' : `${identity.root}/${identity.member}`;
const toHex = bytes => Array.from(new Uint8Array(bytes), byte => byte.toString(16).padStart(2, '0')).join('');
const fromHex = value => Uint8Array.from(value.match(/../g), pair => parseInt(pair, 16));
const validId = value => typeof value === 'string' && /^[0-9a-f]{32}$/.test(value);
const recipients = new Map();
const benchEnabled = document.documentElement.hasAttribute('data-bench');
let credential, raster, draftDensity, sending = false;

const selection = new Set();
const narrow = matchMedia('(max-width: 799px)');
let multi = false;
function canSend() {
    get('send-compose').disabled = sending || !raster || !selection.size;
    const chips = [...selection].map(id => {
        const chip = document.createElement('span');
        const { name } = recipients.get(id);
        chip.textContent = name;
        return chip;
    });
    get('targets').replaceChildren(...chips);
    if (!chips.length) get('targets').textContent = 'Choose recipients';
    const selecting = narrow.matches && multi;
    get('people').classList.toggle('multi-mode', selecting);
    get('multi-top').hidden = get('people-bottom').hidden = !selecting;
    get('open-paper').disabled = !selection.size;
    get('open-paper').textContent = `Compose for ${selection.size}`;
    for (const button of get('recipient').children) button.setAttribute('aria-pressed', selection.has(button.dataset.id));
}
function toggle(id) {
    if (selection.has(id)) selection.delete(id);
    else selection.add(id);
    canSend();
}
function openPaper() { get('workspace').classList.add('paper-open'); get('back').focus(); }
function personButton(id, name, presence) {
    const button = document.createElement('button');
    button.type = 'button';
    const avatar = document.createElement('span');
    avatar.className = 'avatar';
    avatar.setAttribute('aria-hidden', 'true');
    avatar.textContent = [...name][0]?.toUpperCase() ?? '?';
    const details = document.createElement('span');
    details.className = 'person-details';
    const heading = document.createElement('span');
    heading.className = 'person-heading';
    const label = document.createElement('span');
    label.className = 'person-name';
    const own = id === identity.member;
    label.textContent = own ? `${name} (you)` : name;
    heading.append(label);
    details.append(heading);
    button.append(avatar, details);
    if (presence) {
        const dot = document.createElement('span');
        dot.className = 'presence-dot';
        dot.setAttribute('role', 'img');
        button.append(dot);
        paintPresence(button, presence);
    }
    button.dataset.id = id;
    if ((own && identity === bench) || !recipients.get(id).key) {
        button.disabled = true;
        return button;
    }
    let timer, held = false, start;
    const cancel = () => clearTimeout(timer);
    button.addEventListener('pointerdown', event => {
        held = false;
        if (!narrow.matches || multi || !event.isPrimary || event.button !== 0) return;
        start = [event.clientX, event.clientY];
        timer = setTimeout(() => { held = multi = true; selection.clear(); selection.add(id); canSend(); }, 480);
    });
    button.addEventListener('pointermove', event => {
        if (start && Math.hypot(event.clientX - start[0], event.clientY - start[1]) > 10) cancel();
    });
    for (const event of ['pointerup', 'pointercancel', 'pointerleave']) button.addEventListener(event, cancel);
    button.addEventListener('contextmenu', event => { if (narrow.matches) event.preventDefault(); });
    button.addEventListener('click', () => {
        if (held) { held = false; return; }
        if (!narrow.matches || multi) toggle(id);
        else { selection.clear(); selection.add(id); canSend(); openPaper(); }
    });
    return button;
}

async function useCredential(value, field = 'credential') {
    const opening = indexedDB.open('tinyfax-sender', 1);
    opening.onupgradeneeded = () => opening.result.createObjectStore('settings');
    const db = await requestResult(opening);
    try {
        if (value === undefined) return await requestResult(db.transaction('settings').objectStore('settings').get(field));
        const tx = db.transaction('settings', 'readwrite');
        const done = new Promise((resolve, reject) => {
            tx.oncomplete = resolve;
            tx.onabort = () => reject(tx.error);
        });
        tx.objectStore('settings').put(value, field);
        await done;
    } finally {
        db.close();
    }
}

async function withBroker(secret, operation) {
    const c = mqtt.connect('wss://mqtt.flespi.io/mqtt', {
        protocolVersion: 5, username: secret, clean: true, reconnectPeriod: 0, connectTimeout: 7000,
    });
    let timer;
    try {
        return await Promise.race([
            new Promise((resolve, reject) => {
                c.on('error', reject);
                c.once('connect', resolve);
            }).then(() => operation(c)),
            new Promise((_, reject) => { timer = setTimeout(() => reject(new Error('Broker request timed out.')), 12000); }),
        ]);
    } finally {
        clearTimeout(timer);
        c.end(true);
    }
}

async function retained(client, topics, waitForAll) {
    if (!topics.length) return new Map();
    const records = new Map(), expected = new Set(topics);
    let handler, timer;
    try {
        const deliveries = new Promise(resolve => {
            timer = setTimeout(resolve, waitForAll ? 3000 : 1500);
            handler = (topic, bytes, packet) => {
                if (!packet.retain || !expected.has(topic) || bytes.length > 4096) return;
                try { records.set(topic, JSON.parse(new TextDecoder().decode(bytes))); }
                catch { records.set(topic, null); }
                if (records.size === expected.size) resolve();
            };
            client.on('message', handler);
        });
        await Promise.all([client.subscribeAsync(topics, { qos: 1 }), deliveries]);
        return records;
    } finally {
        clearTimeout(timer);
        client.off('message', handler);
    }
}

async function loadRecipients(secret) {
    if (identity !== bench) return watchMembers();
    const { root: base, member: sender } = bench;
    const status = get('people-status');
    get('save-sender').disabled = true;
    selection.clear();
    recipients.clear();
    get('recipient').replaceChildren();
    canSend();
    status.textContent = 'Loading recipients…';
    try {
        await getSigningPair();
        const list = await withBroker(secret, async client => {
            const topic = `${base}/members`;
            const { members } = (await retained(client, [topic], true)).get(topic) ?? {};
            if (!Array.isArray(members) || members.length > 20) throw new Error('Member directory unavailable.');
            const resolved = new Map();
            const ids = new Map(members.map(member => [typeof member === 'string' ? member : member?.id, member?.name]));
            const candidates = [...ids].filter(([id]) => validId(id) && id !== sender);
            const topics = candidates.map(([id]) => `${base}/encryption/${id}`);
            const keys = new Map();
            for (let offset = 0; offset < topics.length; offset += 8) {
                for (const entry of await retained(client, topics.slice(offset, offset + 8), false)) keys.set(...entry);
            }
            for (const [id, name] of candidates) {
                const record = keys.get(`${base}/encryption/${id}`);
                if (!validId(record?.id) || !/^04[0-9a-f]{128}$/.test(record.key)) continue;
                try {
                    const key = await crypto.subtle.importKey('raw', fromHex(record.key), { name: 'ECDH', namedCurve: 'P-256' }, false, []);
                    resolved.set(id, { key, keyId: record.id, name: typeof name === 'string' && name ? name : id });
                } catch { /* An invalid curve point is not a usable key. */ }
            }
            const ownName = ids.get(sender);
            resolved.set(sender, { name: typeof ownName === 'string' && ownName ? ownName : 'This browser' });
            return resolved;
        });
        await useCredential(secret);
        credential = secret;
        get('token').value = '';
        for (const [id, entry] of list) {
            recipients.set(id, entry);
            get('recipient').append(personButton(id, entry.name));
        }
        get('settings-status').textContent = 'Sender credential saved.';
        status.textContent = list.size ? '' : 'No usable recipients are available.';
    } catch (error) {
        const message = /^connack timeout$/i.test(error.message)
            ? 'Could not load recipients. The messaging server did not respond in time. Try again in Settings.'
            : error.message;
        get('settings-status').textContent = status.textContent = message;
    } finally {
        get('save-sender').disabled = false;
        canSend();
    }
}

function parseHandoff(value) {
    let code = value.trim();
    if (/^https?:\/\//i.test(code)) {
        const link = new URL(code);
        const localOwner = !benchEnabled && ['localhost', '127.0.0.1'].includes(location.hostname);
        const hosted = link.origin === 'https://xopclabs.github.io' && link.pathname === '/tinyfax/';
        if (!(localOwner && hosted) && (link.origin !== location.origin || link.pathname !== location.pathname))
            throw new Error('Use an enrollment link for this Tinyfax site.');
        code = link.hash;
    }
    const fields = new URLSearchParams(code.replace(/^#/, ''));
    const root = fields.get('root'), member = fields.get('member'), secret = fields.get('credential');
    if (!validId(member) || !root || !/^[a-z0-9/-]{1,64}$/i.test(root) || !secret || secret.length > 511)
        throw new Error('Invalid printer enrollment link.');
    return { root, member, secret, approved: false };
}

async function enrollBrowser() {
    const current = identity;
    const pair = await getSigningPair(signingScope());
    const bytes = await crypto.subtle.exportKey('raw', pair.publicKey);
    const key = toHex(bytes);
    const id = toHex((await crypto.subtle.digest('SHA-256', bytes)).slice(0, 16));
    const topic = `${current.root}/signing/${current.member}`;
    await withBroker(current.secret, async client => {
        let handler, timer;
        try {
            const approved = new Promise((resolve, reject) => {
                timer = setTimeout(() => reject(new Error('Browser not approved yet. Open enrollment on your printer and try again.')), 8000);
                handler = (name, data) => {
                    if (name !== topic || data.length > 8192) return;
                    try {
                        const { keys } = JSON.parse(new TextDecoder().decode(data));
                        if (Array.isArray(keys) && keys.some(entry => entry.id === id && entry.key === key)) resolve();
                    } catch { /* Wait for a valid approval record. */ }
                };
                client.on('message', handler);
            });
            await Promise.all([approved, client.subscribeAsync(topic, { qos: 1 }).then(() =>
                client.publishAsync(`${current.root}/enroll/${current.member}`, JSON.stringify({ id, key, label: 'Browser ' + id.slice(0, 8) }), { qos: 0 }))]);
        } finally {
            clearTimeout(timer);
            client.off('message', handler);
        }
    });
    identity = { ...current, signer: id, approved: true };
    await useCredential(identity, 'member-identity');
    get('settings-status').textContent = 'Browser enrolled.';
    get('retry-enrollment').hidden = true;
    history.replaceState(null, '', '#compose');
    route();
    watchMembers();
}

function paintPresence(row, state) {
    const dot = row.querySelector('.presence-dot');
    if (!dot) return;
    dot.dataset.state = state;
    dot.setAttribute('aria-label', state[0].toUpperCase() + state.slice(1));
}

function watchMembers() {
    if (!identity.approved || memberDirectory) return;
    const current = identity;
    const memberTopic = `${current.root}/members`, prefix = `${current.root}/encryption/`;
    const presencePrefix = `${current.root}/presence/`, namePrefix = `${current.root}/name/`;
    const displayNames = new Map();
    const cacheKey = `tinyfax-presence:${current.root}/${current.member}`;
    let saved = {};
    try {
        const stored = JSON.parse(localStorage.getItem(cacheKey));
        if (stored && typeof stored === 'object' && !Array.isArray(stored)) saved = stored;
    } catch { /* Storage is optional. */ }
    const fresh = new Map();
    const presenceRefreshMs = 1000;
    let cacheVisible = true, cacheTimer, expiryTimer;
    const presenceRecord = id => fresh.get(id) ?? (cacheVisible ? saved[id] : undefined);
    const presenceFor = (id, now = Date.now()) => {
        const record = presenceRecord(id);
        if (record === 'offline') return 'offline';
        if (Number.isFinite(record?.expiresAt) && record.expiresAt > now) return 'online';
        return 'unknown';
    };
    const paintDots = () => {
        clearTimeout(expiryTimer);
        const now = Date.now();
        let next = Infinity;
        for (const row of get('recipient').children) {
            const id = row.dataset.id, state = presenceFor(id, now);
            paintPresence(row, state);
            if (state === 'online') next = Math.min(next, presenceRecord(id).expiresAt);
        }
        if (next < Infinity) expiryTimer = setTimeout(paintDots, next - now);
    };
    document.addEventListener('visibilitychange', paintDots);
    window.addEventListener('pageshow', paintDots);
    const startRefresh = () => {
        clearTimeout(cacheTimer);
        cacheVisible = true;
        paintDots();
        cacheTimer = setTimeout(() => { cacheVisible = false; paintDots(); }, presenceRefreshMs);
    };
    let members = new Map(), keys = new Map(), pending = Promise.resolve();
    const client = memberDirectory = mqtt.connect('wss://mqtt.flespi.io/mqtt', {
        protocolVersion: 5, username: current.secret, clean: true, reconnectPeriod: 3000, connectTimeout: 7000,
    });
    credential = current.secret;
    const repaint = () => {
        const existing = new Map(Array.from(get('recipient').children, row => [row.dataset.id, row]));
        for (const [id] of recipients) if (!members.has(id)) {
            recipients.delete(id);
            selection.delete(id);
            existing.get(id)?.remove();
        }
        const memberName = members.has(current.member) ? displayNames.get(current.member) ?? members.get(current.member) : undefined;
        const printerMember = get('printer-member');
        printerMember.hidden = !memberName || memberName === current.member;
        printerMember.textContent = printerMember.hidden ? '' : memberName;
        for (const [id, directoryName] of members) {
            const name = displayNames.get(id) ?? directoryName;
            const key = keys.get(id);
            if (!key) selection.delete(id);
            const previous = recipients.get(id);
            recipients.set(id, { name, ...key });
            if (!previous || previous.name !== name || Boolean(previous.key) !== Boolean(key)) {
                const row = personButton(id, name, presenceFor(id));
                if (previous) existing.get(id)?.replaceWith(row);
                else get('recipient').append(row);
            }
        }
        if (!cacheTimer && recipients.size) startRefresh();
        else paintDots();
        get('people-status').textContent = recipients.size ? '' : 'Waiting for the member directory…';
        canSend();
    };
    client.on('connect', () => {
        client.subscribeAsync(`${presencePrefix}+`, { qos: 1 }).catch(() => {});
        client.subscribeAsync([memberTopic, `${prefix}+`, `${namePrefix}+`], { qos: 1 }).catch(() => {
            get('people-status').textContent = 'Could not load recipients.';
        });
    });
    client.on('close', () => {
        pending = pending.then(() => {
            fresh.clear();
            displayNames.clear();
            selection.clear();
            keys.clear();
            startRefresh();
            repaint();
            get('people-status').textContent = 'Reconnecting to the messaging server…';
        });
    });
    client.on('error', () => { get('people-status').textContent = 'Could not load recipients.'; });
    client.on('message', (topic, bytes, packet) => {
        const receivedAt = Date.now();
        pending = pending.then(async () => {
            if (topic.startsWith(presencePrefix)) {
                const id = topic.slice(presencePrefix.length), value = bytes.toString();
                if (!validId(id)) return;
                const expiry = packet.properties?.messageExpiryInterval;
                const record = value === 'offline' ? 'offline' : value === 'online' && Number.isInteger(expiry) && expiry > 0
                    ? { expiresAt: receivedAt + Math.min(expiry, 30) * 1000 } : 'unknown';
                fresh.set(id, record);
                saved[id] = record;
                try { localStorage.setItem(cacheKey, JSON.stringify(saved)); } catch { /* Storage is optional. */ }
                paintDots();
                return;
            }
            if (topic.startsWith(namePrefix)) {
                const id = topic.slice(namePrefix.length);
                if (!validId(id)) return;
                let name;
                try { if (bytes.length <= 192) name = new TextDecoder('utf-8', { fatal: true }).decode(bytes); } catch { /* Invalid names fall back to the directory. */ }
                if (name && name.trim() === name && [...name].length <= 48 && !/[\x00-\x1f\x7f-\x9f]/.test(name)) displayNames.set(id, name);
                else displayNames.delete(id);
                repaint();
                return;
            }
            let record;
            try { if (bytes.length <= 8192) record = JSON.parse(new TextDecoder().decode(bytes)); } catch { /* Treat malformed records as unavailable. */ }
            if (topic === memberTopic) {
                members = new Map();
                if (Array.isArray(record?.members) && record.members.length <= 64) for (const entry of record.members) {
                    if (validId(entry?.id)) members.set(entry.id, typeof entry.name === 'string' && entry.name ? entry.name : entry.id);
                }
            } else if (topic.startsWith(prefix)) {
                const id = topic.slice(prefix.length);
                keys.delete(id);
                if (validId(id) && validId(record?.id) && /^04[0-9a-f]{128}$/.test(record.key)) try {
                    const key = await crypto.subtle.importKey('raw', fromHex(record.key), { name: 'ECDH', namedCurve: 'P-256' }, false, []);
                    keys.set(id, { key, keyId: record.id });
                } catch { /* An invalid curve point is not a usable key. */ }
            }
            repaint();
        });
    });
}

let enrolling = false;
async function attemptEnrollment(handoff) {
    if (enrolling) return;
    enrolling = true;
    const form = get('enrollment-form');
    const controls = [...form.elements, get('retry-enrollment')];
    for (const control of controls) control.disabled = true;
    get('enrollment-status').textContent = 'Waiting for your printer to approve this browser…';
    try {
        if (handoff) {
            await useCredential(handoff, 'member-identity');
            identity = handoff;
            route();
        }
        await enrollBrowser();
    } catch (error) {
        get('enrollment-status').textContent = error.message;
        get('retry-enrollment').hidden = identity === bench;
    } finally {
        for (const control of controls) control.disabled = false;
        enrolling = false;
    }
}

get('enrollment-form').addEventListener('submit', event => {
    event.preventDefault();
    if (enrolling || identity.approved) return;
    const input = get('enrollment-code');
    try {
        const handoff = parseHandoff(input.value);
        input.value = '';
        void attemptEnrollment(handoff);
    } catch (error) {
        get('enrollment-status').textContent = error.message;
    }
});

get('retry-enrollment').addEventListener('click', () => {
    if (identity !== bench && !identity.approved) void attemptEnrollment();
});
get('save-sender')?.addEventListener('click', () => {
    if (!benchEnabled || identity !== bench) return;
    const value = get('token').value.trim() || credential;
    if (value) void loadRecipients(value);
    else get('settings-status').textContent = 'Enter the scoped sender token.';
});
get('open-paper').addEventListener('click', openPaper);
get('cancel-multi').addEventListener('click', () => {
    multi = false;
    selection.clear();
    canSend();
    get('recipient').firstElementChild?.focus();
});
get('back').addEventListener('click', () => {
    multi = false;
    selection.clear();
    get('workspace').classList.remove('paper-open');
    canSend();
    get('recipient').firstElementChild?.focus();
});
narrow.addEventListener('change', () => { multi = false; canSend(); });
get('startup-retry').addEventListener('click', () => location.reload());
function route() {
    const startup = restoring || Boolean(startupError);
    get('startup').hidden = !startup;
    if (startup) {
        for (const id of ['enrollment', 'workspace', 'settings', 'settings-nav']) get(id).hidden = true;
        get('startup-loading').hidden = Boolean(startupError);
        get('startup-error').hidden = !startupError;
        get('startup-message').textContent = startupError;
        return;
    }
    const needsEnrollment = !identity.approved && (!benchEnabled || identity !== bench);
    const settings = !needsEnrollment && location.hash === '#settings';
    get('enrollment').hidden = !needsEnrollment;
    get('settings-nav').hidden = needsEnrollment;
    get('settings').hidden = !settings;
    const memberApproved = identity !== bench && identity.approved;
    get('browser-enrollment-settings').hidden = !memberApproved;
    get('settings-status').hidden = identity !== bench || !benchEnabled;
    if (memberApproved) {
        const localName = `Tinyfax-${identity.member.slice(0, 8)}`;
        get('open-printer-settings').href = `http://${localName.toLowerCase()}.local/`;
        get('printer-hotspot').textContent = localName;
    }
    get('workspace').hidden = needsEnrollment || settings;
}
window.addEventListener('hashchange', route);
route();
const addText = get('add-text');
addText.disabled = true;
Promise.all(['', 'bold ', 'italic ', 'italic bold '].map(style => document.fonts.load(`${style}24px "DejaVu Sans"`)))
    .then(() => { addText.disabled = false; })
    .catch(() => { get('editor-status').textContent = 'Could not load the print font. Reload to try again.'; });
const editor = mountEditor((bytes, density) => { raster = bytes; draftDensity = density; canSend(); });
get('send-compose').addEventListener('click', async () => {
    if (sending || !selection.size || !credential || !raster) return;
    const { root: base, member: sender, signer } = identity;
    const snapshot = [...selection].map(id => [id, recipients.get(id)]);
    const packed = raster;
    const densityRollout = document.documentElement.dataset.printDensity;
    const densityRecipients = new Set(densityRollout?.split(' '));
    const selectedDensity = draftDensity;
    const secret = credential;
    const status = get('compose-status');
    const button = get('send-compose');
    const locked = [get('people'), ...document.querySelectorAll('.editor-body, .insert-actions'), get('undo'), get('redo')];
    sending = true;
    editor.lock();
    for (const element of locked) element.inert = true;
    canSend();
    button.dataset.feedback = 'pending';
    status.textContent = 'Sending…';
    const results = await Promise.all(snapshot.map(async ([recipient, entry]) => {
        try {
            const id = crypto.randomUUID().replaceAll('-', '');
            const publication = await encodeFixtureJob({
                ids: [sender, recipient, signer, entry.keyId, id].map(fromHex),
                issuedAt: Math.floor(Date.now() / 1000), signingKey: (await getSigningPair(signingScope())).privateKey,
                recipientKey: entry.key, raster: packed,
                density: densityRollout === 'enabled' || densityRecipients.has(recipient) ? selectedDensity : undefined,
            });
            await withBroker(secret, client => client.publishAsync(identity === bench ? `${base}/inbox/${recipient}/from/${sender}` : `${base}/to/${recipient}`, publication, { qos: 1, retain: false, properties: { messageExpiryInterval: JOB_VALIDITY_SECONDS } }));
            return [entry.name, true];
        } catch { return [entry.name, false]; }
    }));
    if (results.some(([, ok]) => ok)) {
        if (!matchMedia('(prefers-reduced-motion: reduce)').matches) {
            button.style.setProperty('--send-fill-start', getComputedStyle(button).backgroundSize);
            button.dataset.feedback = 'finish';
            await new Promise(resolve => setTimeout(resolve, 170));
            button.style.removeProperty('--send-fill-start');
        }
        button.dataset.feedback = 'sent';
        button.textContent = '✓';
        button.setAttribute('aria-label', 'Sent');
        status.textContent = '';
        editor.clear();
        await new Promise(resolve => setTimeout(resolve, 550));
        button.textContent = 'Send';
        button.removeAttribute('aria-label');
    } else {
        status.textContent = 'Could not confirm sending.';
    }
    delete button.dataset.feedback;
    for (const element of locked) element.inert = false;
    sending = false;
    canSend();
});

async function checkSavedApproval(saved) {
    const pair = await getSigningPair(`${saved.root}/${saved.member}`);
    const key = toHex(await crypto.subtle.exportKey('raw', pair.publicKey));
    const topic = `${saved.root}/signing/${saved.member}`;
    const record = await withBroker(saved.secret, async client => (await retained(client, [topic], true)).get(topic));
    if (!Array.isArray(record?.keys)) throw new Error('Could not check this browser’s approval. Try again when connected.');
    return record.keys.some(entry => entry?.id === saved.signer && entry.key === key);
}

async function restoreIdentity() {
    const fragment = location.hash;
    let handoff;
    if (!benchEnabled && new URLSearchParams(fragment.slice(1)).has('credential')) {
        history.replaceState(null, '', '#enroll');
        try { handoff = parseHandoff(fragment); }
        catch (error) { get('enrollment-status').textContent = error.message; }
    }
    const saved = benchEnabled ? undefined : await useCredential(undefined, 'member-identity');
    if (handoff || saved) {
        const sameMember = handoff && saved?.root === handoff.root && saved.member === handoff.member;
        const candidate = sameMember ? { ...saved, secret: handoff.secret } : handoff ?? saved;
        identity = { ...candidate, approved: false };
        route();
        let revoked = false;
        if (candidate.approved) {
            try {
                identity.approved = await checkSavedApproval(candidate);
                revoked = !identity.approved;
            } catch {
                if (!handoff) {
                    startupError = 'Could not check this browser’s approval. Check your connection and try again.';
                    return;
                }
            }
        }
        if (handoff || revoked) await useCredential(identity, 'member-identity');
        if (identity.approved) {
            if (location.hash === '#enroll') history.replaceState(null, '', '#compose');
            get('settings-status').textContent = 'Browser enrolled.';
            watchMembers();
        } else if (handoff) {
            restoring = false;
            route();
            await attemptEnrollment();
        }
        else {
            get('retry-enrollment').hidden = false;
            get('enrollment-status').textContent = revoked
                ? 'This browser is no longer approved. Open enrollment on your printer, then retry here.'
                : 'Open enrollment on your printer, then retry here.';
        }
        route();
        return;
    }
    if (benchEnabled) {
        get('bench-setup').hidden = false;
        const legacy = await useCredential();
        if (legacy) { await loadRecipients(legacy); return; }
    }
    get('people-status').textContent = 'Open the enrollment link from your printer’s Settings.';
}
restoreIdentity().catch(() => {
    startupError = 'Could not open Tinyfax. Try again.';
}).finally(() => {
    restoring = false;
    route();
    const view = document.querySelector('#workspace:not([hidden]), #settings:not([hidden]), #enrollment:not([hidden])');
    view?.classList.add('startup-enter');
    if (view) setTimeout(() => view.classList.remove('startup-enter'), 900);
});
