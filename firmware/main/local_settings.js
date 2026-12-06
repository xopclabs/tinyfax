const get = id => document.getElementById(id);
let pin = '', view, managed = false, loading = false, lastState;
const screens = ['unlock', 'choose-name', 'wifi', 'choose-pin', 'waiting', 'handoff', 'manage'];
const status = message => { get('settings-status').textContent = message; };
function show(screen) {
    view = screen;
    for (const id of screens) get(id).hidden = id !== screen;
    get('cancel-wifi').hidden = get('cancel-pin').hidden = !managed;
}
async function send(action, fields = {}) {
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 5000);
    try {
        let response;
        try {
            response = await fetch('./settings', { method: 'POST', headers: {
                'Content-Type': 'application/json', 'X-Tinyfax-Settings': '1',
            }, body: JSON.stringify({ action, pin, ...fields }), signal: controller.signal });
        } catch {
            throw Error('Can’t reach the printer. Rejoin its hotspot, then choose Resume setup.');
        }
        const data = await response.json();
        if (!response.ok) throw Error(data.error || 'Could not reach printer Settings.');
        return data;
    } finally { clearTimeout(timeout); }
}
function describe(state) {
    get('local-title').textContent = state.complete ? 'Printer Settings' : 'Printer setup';
    get('setup-state').textContent = state.locked ? 'Unlock the printer on your home network.' : state.complete
        ? (state.online ? 'Online' : 'Offline') : !state.named && !state.pin ? 'Step 1 of 4 · Display name'
            : !state.wifi ? 'Step 2 of 4 · Wi-Fi' : !state.pin ? 'Step 3 of 4 · Printer PIN' : 'Step 4 of 4 · Browser enrollment';
}
function handoff(data) {
    const url = new URL(data.url);
    url.hash = new URLSearchParams({ member: data.member, root: data.root, credential: data.credential });
    get('link').href = url.href;
    get('back-settings').hidden = !lastState?.complete;
    clearCopy();
    show('handoff');
    status('');
    waitForEnrollment();
}
async function browsers() {
    const { keys } = await send('list');
    get('keys').replaceChildren();
    if (!keys.length) {
        const row = document.createElement('li');
        row.textContent = 'No enrolled browsers';
        get('keys').append(row);
    }
    for (const key of keys) {
        const row = document.createElement('li');
        row.textContent = `${key.label} `;
        const button = document.createElement('button');
        button.textContent = 'Revoke';
        button.onclick = () => run(async () => { await send('revoke', { id: key.id }); await browsers(); });
        row.append(button);
        get('keys').append(row);
    }
}
async function refresh() {
    const state = await send('state');
    lastState = state;
    describe(state);
    if (state.locked) { show('unlock'); return; }
    get('hosted').href = state.url;
    if (!state.named && !state.pin && !state.complete) { show('choose-name'); return; }
    if (!state.wifi && !state.complete) { show('wifi'); return; }
    if (!state.pin) { show('choose-pin'); return; }
    if (!state.complete && state.online && (!state.started || state.open)) {
        handoff(await send('initial'));
    } else if (!state.complete && !state.online) {
        show('waiting');
        status('');
    } else {
        show('manage');
        if (!state.complete) status('The first enrollment window closed. Choose Enroll new browser to try again.');
        await browsers();
    }
}
async function run(action) {
    if (loading) return;
    loading = true;
    try { await action(); }
    catch (error) {
        status(error.message);
        get('resume-setup').hidden = false;
    }
    finally { loading = false; }
}
function waitForEnrollment() {
    setTimeout(() => {
        if (view !== 'handoff') return;
        run(async () => {
            try {
                const state = await send('state');
                describe(state);
                if (state.online && !state.open) {
                    get('link').removeAttribute('href');
                    clearCopy();
                    show('manage');
                    status(state.complete ? 'Setup complete.' : 'Enrollment closed. Choose Enroll new browser to try again.');
                    await browsers();
                }
            } finally {
                if (view === 'handoff') waitForEnrollment();
            }
        });
    }, 2500);
}
function waitForConnection() {
    setTimeout(() => run(async () => {
        await refresh();
        if (view === 'waiting' || (view === 'wifi' && lastState?.saved)) waitForConnection();
    }), 1500);
}
get('unlock').onsubmit = event => {
    event.preventDefault();
    run(async () => {
        pin = get('pin').value;
        get('pin').value = '';
        await refresh();
        status(view === 'unlock' ? 'PIN not accepted.' : '');
    });
};
get('choose-name').onsubmit = event => {
    event.preventDefault();
    run(async () => {
        await send('name', { name: get('display-name').value.trim() });
        await refresh();
    });
};
get('wifi').onsubmit = event => {
    event.preventDefault();
    run(async () => {
        status('Connecting the printer…');
        await send('wifi', { ssid: get('ssid').value, password: get('password').value });
        get('password').value = '';
        managed = false;
        waitForConnection();
    });
};
get('choose-pin').onsubmit = event => {
    event.preventDefault();
    run(async () => {
        const next = get('new-pin').value;
        await send('pin', { next });
        pin = next;
        get('new-pin').value = '';
        if (managed) status('Settings PIN saved.');
        managed = false;
        await refresh();
        if (view === 'waiting' || (view === 'wifi' && lastState?.saved)) waitForConnection();
    });
};
get('edit-wifi').onclick = () => { managed = true; show('wifi'); };
get('edit-pin').onclick = () => {
    managed = true;
    get('pin-title').textContent = 'Change Printer PIN';
    show('choose-pin');
};
get('cancel-wifi').onclick = get('cancel-pin').onclick = () => {
    managed = false;
    get('password').value = get('new-pin').value = '';
    resume();
};
get('back-settings').onclick = () => {
    get('link').removeAttribute('href');
    clearCopy();
    resume();
};
get('enroll').onclick = () => run(async () => handoff(await send('enroll')));
function clearCopy() {
    get('copy-value').value = '';
    get('copy-fallback').hidden = true;
}
for (const button of document.querySelectorAll('[data-copy]')) button.onclick = () => {
    const url = new URL(get('link').href);
    const input = get('copy-value');
    input.value = button.dataset.copy === 'link' ? url.href : url.hash.slice(1);
    get('copy-fallback').hidden = false;
    input.focus();
    input.select();
    input.setSelectionRange(0, input.value.length);
    let copied = false;
    try { copied = document.execCommand('copy'); } catch { /* Leave the text selected for manual copying. */ }
    if (copied) { clearCopy(); button.focus(); }
    status(copied ? 'Copied.' : 'Use your browser’s Copy action.');
};
function resume() {
    return run(async () => {
        status('Checking printer setup…');
        await refresh();
        get('resume-setup').hidden = true;
        if (view !== 'handoff' && view) status('');
        if (view === 'waiting' || (view === 'wifi' && lastState?.saved)) waitForConnection();
    });
}
get('resume-setup').onclick = resume;
resume();
