const { randomBytes } = require('node:crypto');
const { readFileSync } = require('node:fs');
const mqtt = require('../browser/node_modules/mqtt');
const { resetTopics } = require('./member-acl.cjs');

async function main() {
    const [root, member, ...extra] = process.argv.slice(2);
    if (!/^[a-z0-9/-]{1,64}$/i.test(root ?? '') || !/^[0-9a-f]{32}$/.test(member ?? '') || extra.length) {
        throw Error('Usage: settings-reset.cjs <topic-prefix> <member-id>');
    }
    const { reset_admin: username } = JSON.parse(readFileSync(0, 'utf8'));
    if (typeof username !== 'string' || !username) throw Error('Read reset_admin from standard input');
    const broker = process.env.TINYFAX_RESET_BROKER || 'mqtts://mqtt.flespi.io:8883';
    if (broker !== 'mqtts://mqtt.flespi.io:8883' && !/^mqtt:\/\/127\.0\.0\.1:[0-9]+$/.test(broker)) {
        throw Error('Only a loopback fixture can override the broker');
    }
    const id = randomBytes(16).toString('hex');
    const { request, status } = resetTopics(root, member);
    const client = await mqtt.connectAsync(broker, { username, protocolVersion: 5, reconnectPeriod: 0, connectTimeout: 5000 });
    let timer;
    try {
        const [grant] = await client.subscribeAsync(status, { qos: 1 });
        if (!grant || grant.qos > 1) throw Error('Broker denied the reset status subscription');
        const response = new Promise((resolve, reject) => {
            timer = setTimeout(() => reject(Error('Timed out waiting for the printer. Reset outcome is unknown.')), 17000);
            client.once('close', () => reject(Error('Lost MQTT connection. Reset outcome is unknown.')));
            client.on('message', (topic, body, packet) => {
                if (topic !== status || packet.retain || body.length > 128) return;
                let message;
                try { message = JSON.parse(body); } catch { return; }
                if (message?.id === id && message.state === 'resetting') resolve(message);
            });
        });
        const [acknowledgment] = await Promise.all([response,
            client.publishAsync(request, JSON.stringify({ id, issued: Math.floor(Date.now() / 1000) }), {
                qos: 1, retain: false, properties: { messageExpiryInterval: 30 },
            })]);
        console.log(JSON.stringify(acknowledgment));
    } finally {
        clearTimeout(timer);
        await client.endAsync(true);
    }
}

main().catch(error => { console.error(error.message); process.exitCode = 1; });
