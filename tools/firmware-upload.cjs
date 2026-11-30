const { randomUUID } = require('node:crypto');
const { readFileSync } = require('node:fs');
const mqtt = require('../browser/node_modules/mqtt');
const { firmwareTopics, firmwareUploadTopics } = require('./member-acl.cjs');
const { signImage } = require('./firmware-upload-manifest.cjs');

async function main() {
    const [root, member, path, ...extra] = process.argv.slice(2);
    if (!/^[a-z0-9/-]{1,64}$/i.test(root ?? '') || !/^[0-9a-f]{32}$/.test(member ?? '') || !path || extra.length) {
        throw Error('Usage: firmware-upload.cjs <topic-prefix> <member-id> <binary>');
    }
    const { developer, private_key: privateKey } = JSON.parse(readFileSync(0, 'utf8'));
    if (!developer || !privateKey) throw Error('Read developer and private_key from standard input');
    const image = readFileSync(path);
    const manifest = signImage(image, privateKey);
    const id = randomUUID();
    const { upload, acknowledgment } = firmwareUploadTopics(root, member);
    const { status } = firmwareTopics(root, member);
    const broker = process.env.TINYFAX_UPLOAD_BROKER || 'mqtts://mqtt.flespi.io:8883';
    if (broker !== 'mqtts://mqtt.flespi.io:8883' && !/^mqtt:\/\/127\.0\.0\.1:[0-9]+$/.test(broker)) {
        throw Error('Only loopback fixture brokers can override the TLS broker');
    }
    const client = await mqtt.connectAsync(broker, { username: developer, protocolVersion: 5, reconnectPeriod: 0, connectTimeout: 5000 });
    let pending;
    let disconnected = false;
    const failConnection = () => { disconnected = true; pending?.reject(Error(`MQTT disconnected during upload ${id}`)); };
    client.on('close', failConnection);
    client.on('error', failConnection);
    client.on('message', (topic, data) => {
        if (topic !== acknowledgment && topic !== status) return;
        let message;
        try { message = JSON.parse(data.toString()); } catch { return; }
        if (message?.id === id && pending?.match(topic, message)) pending.resolve(message);
    });
    async function exchange(frame, match, timeout) {
        if (disconnected) throw Error(`MQTT disconnected during upload ${id}`);
        let timer;
        try {
            return await new Promise((resolve, reject) => {
                pending = { match, resolve, reject };
                timer = setTimeout(() => reject(Object.assign(Error(`Printer response timed out for upload ${id}`),
                    { code: 'PRINTER_ACK_TIMEOUT' })), timeout);
                client.publishAsync(upload, frame, { qos: 1, retain: false }).catch(reject);
            });
        } finally { clearTimeout(timer); pending = undefined; }
    }
    const frame = (kind, ...payload) => Buffer.concat([Buffer.from([kind]), Buffer.from(id), ...payload]);
    const failure = (_, message) => ['busy', 'failed', 'rejected'].includes(message.state);
    try {
        const grants = await client.subscribeAsync([acknowledgment, status], { qos: 1 });
        if (grants.some(({ qos }) => qos > 1)) throw Error('Broker denied a firmware subscription');
        console.error(`Upload ${id}`);
        const ready = await exchange(frame(1, Buffer.from(JSON.stringify(manifest))),
            (topic, message) => topic === acknowledgment && (message.state === 'ready' || failure(topic, message)), 10000);
        if (ready.state !== 'ready' || ready.offset !== 0) throw Error(`Printer did not accept manifest: ${ready.state}`);
        let nextProgress = 65536;
        for (let offset = 0; offset < image.length;) {
            const end = Math.min(offset + 4096, image.length);
            const position = Buffer.alloc(4);
            position.writeUInt32BE(offset);
            const chunk = frame(2, position, image.subarray(offset, end));
            let reply;
            for (let attempt = 0; ; ++attempt) {
                try {
                    reply = await exchange(chunk, (topic, message) => topic === acknowledgment &&
                        (failure(topic, message) || (message.state === 'written' && message.offset >= end)), 4000);
                    break;
                } catch (error) {
                    if (disconnected || error.code !== 'PRINTER_ACK_TIMEOUT' || attempt === 2) throw error;
                    console.error(`Retrying acknowledgment at offset ${offset}`);
                }
            }
            if (reply.state !== 'written' || reply.offset !== end) throw Error(`Chunk at offset ${offset} failed`);
            offset = end;
            if (offset >= nextProgress || offset === image.length) {
                console.error(`${offset}/${image.length} bytes acknowledged`);
                nextProgress += 65536;
            }
        }
        const result = await exchange(frame(3), (topic, message) =>
            topic === status && typeof message.outcome === 'string', 90000);
        console.log(JSON.stringify(result));
        if (result.outcome !== 'installed') process.exitCode = 1;
    } finally { await client.endAsync(true); }
}

main().catch(error => { console.error(error.message); process.exitCode = 1; });
