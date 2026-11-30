const { randomUUID } = require('node:crypto');
const { readFileSync } = require('node:fs');
const mqtt = require('../browser/node_modules/mqtt');
const { firmwareTopics } = require('./member-acl.cjs');

async function main() {
    const [action, root, member, tag, ...extra] = process.argv.slice(2);
    if (!['request', 'clear', 'status'].includes(action) || !/^[a-z0-9/-]{1,64}$/i.test(root ?? '') ||
        !/^[0-9a-f]{32}$/.test(member ?? '') || extra.length ||
        (action === 'request' ? !/^[a-z0-9][a-z0-9._-]{0,30}$/i.test(tag ?? '') : tag !== undefined)) {
        throw Error('Usage: firmware-update.cjs <request|clear|status> <topic-prefix> <member-id> [release-tag]');
    }
    const { administrator } = JSON.parse(readFileSync(0, 'utf8'));
    if (!administrator) throw Error('Read the scoped administrator credential on standard input');
    const { request, status } = firmwareTopics(root, member);
    const client = await mqtt.connectAsync('mqtts://mqtt.flespi.io:8883', {
        protocolVersion: 5, username: administrator, reconnectPeriod: 0, connectTimeout: 6000,
    });
    const deadline = setTimeout(() => {
        console.error('Timed out waiting for the broker');
        process.exitCode = 1;
        client.end(true);
    }, 8000);
    if (action === 'status') {
        client.on('message', (topic, payload, packet) => {
            if (topic !== status || !packet.retain) return;
            console.log(payload.toString());
            clearTimeout(deadline);
            client.end();
        });
        try {
            const grants = await client.subscribeAsync(status, { qos: 1 });
            if (grants.some(({ qos }) => qos >= 128)) throw Error('Broker denied the status subscription');
        } catch (error) {
            clearTimeout(deadline);
            await client.endAsync(true);
            throw error;
        }
        return;
    }
    try {
        const id = randomUUID();
        await client.publishAsync(request, action === 'request' ? JSON.stringify({ id, tag }) : '', { qos: 1, retain: true });
        if (action === 'request') console.log(id);
    } finally {
        clearTimeout(deadline);
        await client.endAsync();
    }
}

main().catch(error => { console.error(error.message); process.exitCode = 1; });
