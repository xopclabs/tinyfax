const { readFileSync } = require('node:fs');
const mqtt = require('../browser/node_modules/mqtt');

async function main() {
    const { master, root, members } = JSON.parse(readFileSync(0, 'utf8'));
    const ids = new Set();
    if (!master || !/^[a-z0-9/-]{1,64}$/i.test(root) || !Array.isArray(members) || members.length > 64 ||
        members.some(({ id, name }) => {
            if (!/^[0-9a-f]{32}$/.test(id) || typeof name !== 'string' || !name || name.length > 32 || ids.has(id)) return true;
            ids.add(id);
            return false;
        })) throw Error('Expected management credential, topic prefix, and complete member list');
    const client = await mqtt.connectAsync('mqtts://mqtt.flespi.io:8883', { protocolVersion: 5, username: master, reconnectPeriod: 0, connectTimeout: 6000 });
    try {
        await client.publishAsync(`${root}/members`, JSON.stringify({ members }), { qos: 1, retain: true });
        console.log(`Published ${members.length} directory members`);
    } finally { await client.endAsync(true); }
}

main().catch(error => { console.error(error.message); process.exitCode = 1; });
