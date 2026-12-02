const assert = require('node:assert/strict');
const { randomUUID } = require('node:crypto');
const { readFileSync } = require('node:fs');
const mqtt = require('../browser/node_modules/mqtt');
const { parser } = require('../browser/node_modules/mqtt-packet');

const { master } = JSON.parse(readFileSync(0, 'utf8'));
const id = `tf-ready-${randomUUID()}`;
const topic = `tinyfax-test/disposable/${id}`;
const clients = [];
const wait = ms => new Promise(resolve => setTimeout(resolve, ms));

async function api(method, suffix, body) {
    const response = await fetch(`https://flespi.io/platform/tokens${suffix}`, {
        method, headers: { Authorization: `FlespiToken ${master}`, 'Content-Type': 'application/json' },
        body: body && JSON.stringify(body), signal: AbortSignal.timeout(8000),
    });
    if (!response.ok) throw Error(`Token API HTTP ${response.status}`);
    return response.json();
}

async function open(token, sender, clean, hook, wire) {
    const client = mqtt.connect('mqtts://mqtt.flespi.io:8883', {
        username: token, protocolVersion: 5, clean, clientId: sender ? `${id}-pub` : id,
        properties: sender ? {} : { sessionExpiryInterval: 172800, receiveMaximum: 1 },
        reconnectPeriod: 0, connectTimeout: 5000,
        ...(hook && { customHandleAcks: hook }),
    });
    if (wire) {
        const packets = parser({ protocolVersion: 5 });
        packets.on('packet', packet => {
            if (packet.cmd === 'publish') wire.push(packet.payload.readUInt32BE());
        });
        client.stream.on('data', chunk => packets.parse(chunk));
    }
    clients.push(client);
    client.on('error', () => {});
    const connack = await new Promise((resolve, reject) => {
        client.once('connect', resolve);
        client.once('error', reject);
    });
    return [client, connack];
}

async function until(condition) {
    for (let i = 0; i < 60; ++i) {
        if (condition()) return;
        await wait(100);
    }
    throw Error('Timed out waiting for a queued publication');
}

async function main() {
    const tokens = [];
    try {
        tokens.push(...(await api('POST', '', ['subscribe', 'publish'].map(action => ({
            info: `Tinyfax backlog probe ${action}`, ttl: 600,
            access: { type: 2, acl: [{ uri: 'mqtt', topic, actions: [action] }] },
        })))).result);
        assert.equal(tokens.length, 2);
        let [subscriber, connack] = await open(tokens[0].key, false, true);
        console.log('Session expiry override:', connack.properties?.sessionExpiryInterval ?? 'none');
        assert.equal((await subscriber.subscribeAsync(topic, { qos: 1 }))[0].qos, 1);
        await subscriber.endAsync();
        const [publisher] = await open(tokens[1].key, true, true);
        const expected = Array.from({ length: 32 }, (_, index) => index + 1);
        for (const number of expected) {
            const payload = Buffer.alloc(65775);
            payload.writeUInt32BE(number);
            await publisher.publishAsync(topic, payload, { qos: 1 });
        }
        const seen = [], acknowledgments = [], wire = [];
        const hold = (_topic, payload, packet, ack) => {
            assert.equal(payload.length, 65775);
            seen.push({ payload: payload.readUInt32BE(), dup: packet.dup });
            acknowledgments.push(ack);
        };
        [subscriber, connack] = await open(tokens[0].key, false, false, hold, wire);
        assert(connack.sessionPresent);
        await until(() => seen.length > 0);
        await wait(1500);
        assert.deepEqual(seen.map(job => job.payload), [1]);
        assert.deepEqual(wire, [1]);
        console.log('PASS: second publication did not arrive while the first PUBACK was held');
        await subscriber.endAsync(true);
        seen.length = acknowledgments.length = 0;
        [subscriber, connack] = await open(tokens[0].key, false, false, hold);
        assert(connack.sessionPresent);
        for (let n = 1; n <= expected.length; ++n) {
            await until(() => seen.length >= n);
            console.log('Resume delivery:', seen[n - 1]);
            acknowledgments[n - 1](null, 0);
        }
        await wait(250);
        assert.deepEqual(seen.map(job => job.payload).sort((a, b) => a - b), expected);
        assert.equal(seen.find(job => job.payload === 1).dup, true);
        console.log('PASS: redelivery and complete drain');
        await subscriber.endAsync(false, { properties: { sessionExpiryInterval: 0 } });
    } finally {
        await Promise.allSettled(clients.map(client => client.endAsync(true)));
        for (const token of tokens) await api('DELETE', `/${token.id}`);
    }
}

main().catch(error => { console.error(error.message); process.exitCode = 1; });
