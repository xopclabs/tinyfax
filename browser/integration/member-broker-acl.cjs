const assert = require('node:assert/strict');
const { randomUUID } = require('node:crypto');
const { readFileSync } = require('node:fs');
const mqtt = require('mqtt');
const { memberRules, resetAdminRules, resetTopics } = require('../../tools/member-acl.cjs');

const { master } = JSON.parse(readFileSync(0, 'utf8'));
const root = `tinyfax-test/member-acl/${randomUUID()}`;
const topic = (family, member) => `${root}/${family}/${member}`;
const tokens = [], clients = [], retained = [];

async function api(method, path, body) {
    const response = await fetch(`https://flespi.io/platform/tokens${path}`, {
        method, headers: { Authorization: `FlespiToken ${master}`, 'Content-Type': 'application/json' },
        body: body && JSON.stringify(body), signal: AbortSignal.timeout(10000),
    });
    assert(response.ok, `Token API HTTP ${response.status}`);
    return response.json();
}

async function subscribe(client, name, allowed) {
    const options = { qos: 1 };
    if (allowed) {
        const [grant] = await client.subscribeAsync(name, options);
        assert.equal(grant.qos, 1, `Expected a subscription grant for ${name}`);
    } else {
        try {
            const [grant] = await client.subscribeAsync(name, options);
            return grant.qos < 128;
        } catch (error) {
            if (error instanceof assert.AssertionError) throw error;
            assert.match(error.message, /subscribe error|not authori[sz]ed/i);
            return false;
        }
    }
}

function message(client, name) {
    return new Promise((resolve, reject) => {
        const timer = setTimeout(() => {
            client.off('message', onMessage);
            reject(Error(`No message on ${name}`));
        }, 4000);
        function onMessage(actual, data, packet) {
            if (actual !== name) return;
            clearTimeout(timer);
            client.off('message', onMessage);
            resolve({ payload: data.toString(), packet });
        }
        client.on('message', onMessage);
    });
}

async function denyPublish(client, name, retain = false) {
    await assert.rejects(client.publishAsync(name, 'fixture', { qos: 1, retain }), error => Number(error.code) === 135);
}

async function run() {
    const browsers = ['alice', 'bob'].map(member => memberRules(root, member).browser);
    const devices = ['alice', 'carol'].map(member => memberRules(root, member).device);
    const created = await api('POST', '', [...browsers, ...devices, resetAdminRules(root, 'alice')].map((rules, index) => ({
        info: `Tinyfax member ACL check ${index}`, ttl: 300, access: { type: 2, acl: rules },
    })));
    tokens.push(...(created.result ?? []));
    assert.equal(tokens.length, 5);
    const options = tokens.map(token => ({
        username: token.key, clientId: `tinyfax-acl-${randomUUID()}`, protocolVersion: 5, clean: false,
        properties: { sessionExpiryInterval: 60 }, reconnectPeriod: 0, connectTimeout: 6000,
    }));
    const uri = 'mqtts://mqtt.flespi.io:8883';
    options[2].will = { topic: topic('presence', 'alice'), payload: 'offline', qos: 1, retain: true };
    for (const option of options) clients.push(await mqtt.connectAsync(uri, option));
    const [aliceBrowser, bobBrowser, aliceDevice, carolDevice, resetAdmin] = clients;
    const { request: resetRequest, status: resetStatus } = resetTopics(root, 'alice');
    await subscribe(aliceDevice, resetRequest, true);
    await subscribe(resetAdmin, resetStatus, true);
    await denyPublish(aliceBrowser, resetRequest);
    await denyPublish(carolDevice, resetStatus);
    await denyPublish(resetAdmin, resetTopics(root, 'carol').request);
    const [reset] = await Promise.all([message(aliceDevice, resetRequest), resetAdmin.publishAsync(resetRequest, 'reset-fixture', { qos: 1 })]);
    assert.equal(reset.payload, 'reset-fixture');
    const [resetAck] = await Promise.all([message(resetAdmin, resetStatus), aliceDevice.publishAsync(resetStatus, 'reset-ack-fixture', { qos: 1 })]);
    assert.equal(resetAck.payload, 'reset-ack-fixture');
    await subscribe(aliceDevice, topic('to', 'alice'), true);
    await subscribe(carolDevice, topic('to', 'carol'), true);
    await subscribe(aliceDevice, topic('enroll', 'alice'), true);
    await subscribe(carolDevice, topic('signing', '+'), true);
    for (const [receiver, family, member] of [[carolDevice, 'to', 'carol'], [aliceDevice, 'to', 'alice'], [aliceDevice, 'enroll', 'alice']]) {
        const name = topic(family, member);
        const [got] = await Promise.all([message(receiver, name), aliceBrowser.publishAsync(name, 'fixture', { qos: 1 })]);
        assert.equal(got.payload, 'fixture');
        assert.equal(got.packet.retain, false);
    }
    const approval = topic('signing', 'alice');
    retained.push([2, approval]);
    const [{ payload }] = await Promise.all([message(carolDevice, approval), aliceDevice.publishAsync(approval, '{"keys":[]}', { qos: 1, retain: true })]);
    assert.equal(payload, '{"keys":[]}');
    await denyPublish(bobBrowser, topic('enroll', 'alice'));
    await denyPublish(bobBrowser, approval, true);
    await denyPublish(carolDevice, approval, true);
    const display = topic('name', 'alice');
    await subscribe(bobBrowser, topic('name', '+'), true);
    await denyPublish(bobBrowser, display, true);
    await denyPublish(carolDevice, display, true);
    await denyPublish(aliceDevice, `${root}/members`, true);
    const [named] = await Promise.all([message(bobBrowser, display), aliceDevice.publishAsync(display, 'Alice Example', { qos: 1, retain: true }).then(() => retained.push([2, display]))]);
    assert.equal(named.payload, 'Alice Example');
    const presence = topic('presence', 'alice');
    await subscribe(bobBrowser, topic('presence', '+'), true);
    await denyPublish(bobBrowser, presence, true);
    await denyPublish(carolDevice, presence, true);
    await denyPublish(aliceDevice, topic('presence', 'carol'), true);
    retained.push([2, presence]);
    const [online] = await Promise.all([message(bobBrowser, presence), aliceDevice.publishAsync(presence, 'online', { qos: 1, retain: true })]);
    assert.equal(online.payload, 'online');
    const grants = [await subscribe(bobBrowser, topic('to', 'alice'), false),
        await subscribe(carolDevice, topic('to', 'alice'), false),
        await subscribe(carolDevice, topic('to', '+'), false)];
    console.log('Unauthorized SUBACK grants (browser exact, other device exact, other device wildcard):', grants);
    const delivered = [];
    for (const [index, client] of [bobBrowser, carolDevice].entries()) {
        client.on('message', name => { if (name === topic('to', 'alice')) delivered.push(index); });
    }
    const [own] = await Promise.all([message(aliceDevice, topic('to', 'alice')),
        aliceBrowser.publishAsync(topic('to', 'alice'), 'authorization check', { qos: 1 })]);
    assert.equal(own.payload, 'authorization check');
    await new Promise(resolve => setTimeout(resolve, 1500));
    assert.deepEqual(delivered, [], 'Unauthorized clients received an inbox publication');
    const lostPresence = message(bobBrowser, presence);
    aliceDevice.stream.destroy();
    assert.equal((await lostPresence.catch(error => { throw Error(`Abrupt disconnect: ${error.message}`); })).payload, 'offline');
    const savedPresence = message(aliceBrowser, presence);
    await subscribe(aliceBrowser, topic('presence', '+'), true);
    assert.equal((await savedPresence.catch(error => { throw Error(`Retained offline: ${error.message}`); })).packet.retain, true);
    await Promise.all([1, 3].map(index => clients[index].endAsync()));
    const inbox = topic('to', 'alice');
    await aliceBrowser.publishAsync(inbox, 'queued authorization check', { qos: 1 });
    const resumed = [1, 2, 3].map(index => {
        const client = mqtt.connect(uri, options[index]);
        clients[index] = client;
        const receipts = [];
        client.on('message', (name, data) => { if (name === inbox) receipts.push(data.toString()); });
        const ready = new Promise((resolve, reject) => {
            client.once('error', reject);
            client.once('connect', packet => resolve(packet.sessionPresent));
        });
        return { ready, receipts };
    });
    assert.deepEqual(await Promise.all(resumed.map(entry => entry.ready)), [true, true, true]);
    await new Promise(resolve => setTimeout(resolve, 1500));
    assert.deepEqual(resumed.map(entry => entry.receipts), [[], ['queued authorization check'], []]);
    const recovered = message(clients[1], presence);
    await clients[2].publishAsync(presence, 'online', { qos: 1, retain: true });
    assert.equal((await recovered).payload, 'online');
    const cleanOffline = message(clients[1], presence);
    await clients[2].endAsync(false, { reasonCode: 4 });
    assert.equal((await cleanOffline).payload, 'offline');
    clients[2] = await mqtt.connectAsync(uri, options[2]);
    const replaced = clients[2];
    clients[2] = await mqtt.connectAsync(uri, options[2]);
    try {
        await clients[2].publishAsync(presence, 'online', { qos: 1, retain: true });
        await new Promise(resolve => setTimeout(resolve, 750));
        const replacementState = message(aliceBrowser, presence);
        await subscribe(aliceBrowser, topic('presence', '+'), true);
        const { payload, packet } = await replacementState;
        assert.equal(payload, 'online');
        assert.equal(packet.retain, true);
    } finally { await replaced.endAsync(true); }
    console.log('PASS wildcard job publish, self-send, enrollment isolation, live and queued inbox isolation, and device-owned approval updates');
}

run().catch(error => { console.error(error.message); process.exitCode = 1; }).finally(async () => {
    const cleared = await Promise.allSettled(retained.map(([index, name]) => clients[index].publishAsync(name, '', { qos: 1, retain: true })));
    await Promise.allSettled(clients.map(client => client.endAsync(true)));
    const revoked = await Promise.allSettled(tokens.map(token => api('DELETE', `/${token.id}`)));
    if ([...cleared, ...revoked].some(result => result.status === 'rejected')) {
        console.error('Temporary ACL probe cleanup failed');
        process.exitCode = 1;
    }
});
