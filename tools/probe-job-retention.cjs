const assert = require('node:assert/strict');
const { randomUUID } = require('node:crypto');
const fs = require('node:fs');
const mqtt = require('../browser/node_modules/mqtt');

const [mode, path, option] = process.argv.slice(2);
const { master } = JSON.parse(fs.readFileSync(0, 'utf8'));
const wait = ms => new Promise(resolve => setTimeout(resolve, ms));
const clients = [];

async function api(method, suffix, body) {
    const response = await fetch(`https://flespi.io/platform/tokens${suffix}`, {
        method, headers: { Authorization: `FlespiToken ${master}`, 'Content-Type': 'application/json' },
        body: body && JSON.stringify(body), signal: AbortSignal.timeout(8000),
    });
    if (!response.ok) throw Error(`Token API HTTP ${response.status}`);
    return response.json();
}

async function open(token, id, clean, expiry, onMessage = () => {}) {
    const client = mqtt.connect('mqtts://mqtt.flespi.io:8883', {
        username: token, protocolVersion: 5, clean, clientId: id,
        properties: { sessionExpiryInterval: expiry, receiveMaximum: 1 },
        reconnectPeriod: 0, connectTimeout: 5000,
    });
    clients.push(client);
    client.on('message', onMessage);
    client.on('error', () => {});
    const connack = await new Promise((resolve, reject) => {
        client.once('connect', resolve);
        client.once('error', reject);
    });
    return { client, connack };
}

async function seed(id, topic, tokens, expiry) {
    const { client } = await open(tokens[0].key, id, true, expiry);
    assert.equal((await client.subscribeAsync(topic, { qos: 1 }))[0].qos, 1);
    await client.endAsync();
}

async function drain(id, tokens, expiry, window = 3000) {
    const jobs = [];
    const { client, connack } = await open(tokens[0].key, id, false, expiry,
        (_, buffer) => jobs.push({ id: buffer.readUInt32BE(), bytes: buffer.length }));
    await wait(window);
    await client.endAsync(false, { properties: { sessionExpiryInterval: 0 } });
    return { present: connack.sessionPresent, jobs };
}

async function main() {
    assert(['short', 'start', 'check'].includes(mode));
    if (mode === 'check') {
        const state = JSON.parse(fs.readFileSync(path, 'utf8'));
        assert(option === '--early' || Date.now() >= state.checkAfter, 'Wait until the retention window before reconnecting');
        try {
            const result = await drain(state.id, state.tokens, 172800, 5000);
            console.log(JSON.stringify({ ageHours: (Date.now() - state.started) / 3600000, ...result }));
            assert(result.present);
            assert.deepEqual(result.jobs, [{ id: 1, bytes: 65775 }]);
        } finally {
            for (const token of state.tokens) await api('DELETE', `/${token.id}`);
            fs.unlinkSync(path);
        }
        return;
    }
    const hours = Number(option ?? 47);
    if (mode === 'start') {
        assert(path && !fs.existsSync(path), 'Specify a new private state path');
        assert(Number.isInteger(hours) && hours >= 1 && hours <= 47, 'Choose a readback age from 1 to 47 hours');
    }
    const id = `tf-retention-${randomUUID()}`, topic = `tinyfax-test/disposable/${id}`;
    const tokens = [];
    let preserved = false;
    try {
        tokens.push(...(await api('POST', '', ['subscribe', 'publish'].map(action => ({
            info: `Tinyfax retention probe ${action}`, ttl: mode === 'start' ? 259200 : 600,
            access: { type: 2, acl: [{ uri: 'mqtt', topic, actions: [action] }] },
        })))).result);
        assert.equal(tokens.length, 2);
        const { client: publisher } = await open(tokens[1].key, `${id}-pub`, true, 0);
        const publish = (job, expiry) => {
            const payload = Buffer.alloc(65775);
            payload.writeUInt32BE(job);
            return publisher.publishAsync(topic, payload, { qos: 1, properties: { messageExpiryInterval: expiry } });
        };
        if (mode === 'start') {
            await seed(id, topic, tokens, 172800);
            await publish(1, 172800);
            const started = Date.now();
            const checkAfter = started + hours * 3600000;
            fs.writeFileSync(path, JSON.stringify({ id, tokens, started, checkAfter }), { flag: 'wx', mode: 0o600 });
            preserved = true;
            console.log('Queued one maximum-size publication. Check after', new Date(checkAfter).toISOString(), 'and before', new Date(started + 48 * 3600000).toISOString());
            return;
        }
        await seed(id, topic, tokens, 172800);
        for (let n = 1; n <= 32; ++n) await publish(n, 60);
        const capacity = await drain(id, tokens, 172800, 4000);
        console.log('Maximum-size publications received:', capacity.jobs.map(job => job.id).join(','));
        assert(capacity.present);
        assert.deepEqual(capacity.jobs, Array.from({ length: 32 }, (_, i) => ({ id: i + 1, bytes: 65775 })));
        await seed(id, topic, tokens, 60);
        await publish(1, 2);
        await publish(2, 60);
        await wait(3500);
        const message = await drain(id, tokens, 60);
        console.log('Message expiry:', JSON.stringify(message));
        assert(message.present);
        assert.deepEqual(message.jobs, [{ id: 2, bytes: 65775 }]);
        await seed(id, topic, tokens, 2);
        await publish(3, 120);
        await wait(65000);
        const session = await drain(id, tokens, 2);
        console.log('Session expiry:', JSON.stringify(session));
        assert(!session.present);
        assert.deepEqual(session.jobs, []);
    } finally {
        await Promise.allSettled(clients.map(client => client.endAsync(true)));
        if (!preserved) for (const token of tokens) await api('DELETE', `/${token.id}`);
    }
}

main().catch(error => { console.error(error.message); process.exitCode = 1; }).finally(async () => {
    await Promise.allSettled(clients.map(client => client.endAsync(true)));
});
