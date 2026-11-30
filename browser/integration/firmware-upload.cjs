const assert = require('node:assert/strict');
const { spawn } = require('node:child_process');
const { createHash, generateKeyPairSync, verify } = require('node:crypto');
const { once } = require('node:events');
const { mkdtempSync, writeFileSync, rmSync } = require('node:fs');
const { createServer } = require('node:net');
const { tmpdir } = require('node:os');
const path = require('node:path');
const packet = require('mqtt-packet');

const root = 'upload-test', member = '0'.repeat(32);
const { firmwareTopics, firmwareUploadTopics } = require('../../tools/member-acl.cjs');
const { acknowledgment } = firmwareUploadTopics(root, member);
const { status } = firmwareTopics(root, member);
const { privateKey, publicKey } = generateKeyPairSync('ec', { namedCurve: 'prime256v1' });
const input = JSON.stringify({ developer: 'fixture', private_key: privateKey.export({ type: 'pkcs8', format: 'pem' }) });

async function exercise(binary, disconnect) {
    const options = { protocolVersion: 5 };
    const image = Buffer.alloc(9000, 65);
    writeFileSync(binary, image);
    let written = 0, committed = false, retried = false;
    const server = createServer(socket => {
        const parser = packet.parser(options);
        const send = data => socket.write(packet.generate(data, options));
        const reply = (topic, data) => send({ cmd: 'publish', topic, payload: JSON.stringify(data), qos: 0 });
        socket.on('data', data => parser.parse(data));
        parser.on('packet', message => {
            if (message.cmd === 'connect') send({ cmd: 'connack', reasonCode: 0, sessionPresent: false });
            if (message.cmd === 'subscribe') send({ cmd: 'suback', messageId: message.messageId, granted: [1, 1] });
            if (message.cmd !== 'publish') return;
            assert.equal(message.retain, false);
            const bytes = message.payload;
            const id = bytes.subarray(1, 37).toString();
            send({ cmd: 'puback', messageId: message.messageId, reasonCode: 0 });
            if (bytes[0] === 1) {
                const manifest = JSON.parse(bytes.subarray(37));
                assert.equal(manifest.size, image.length);
                assert.equal(manifest.target, 'esp32s3');
                const digest = createHash('sha256').update(image).digest('hex');
                assert.equal(manifest.digest, digest);
                const signed = Buffer.from(`tinyfax/development-firmware/v1\nesp32s3\n9000\n${digest}\n`);
                assert.equal(verify('sha256', signed, { key: publicKey, dsaEncoding: 'ieee-p1363' },
                    Buffer.from(manifest.signature, 'hex')), true);
                reply(acknowledgment, { id, state: 'ready', offset: 0 });
            } else if (bytes[0] === 2) {
                const offset = bytes.readUInt32BE(37);
                if (!disconnect && offset === 0 && written === 4096) {
                    retried = true;
                    reply(acknowledgment, { id, state: 'written', offset: written });
                    return;
                }
                assert.equal(offset, written);
                assert.deepEqual(bytes.subarray(41), image.subarray(offset, offset + bytes.length - 41));
                if (disconnect) { socket.destroy(); return; }
                reply(acknowledgment, { id, state: 'written', offset: written });
                written += bytes.length - 41;
                if (offset === 0) return;
                reply(acknowledgment, { id, state: 'written', offset: written });
            } else {
                assert.equal(bytes[0], 3);
                assert.equal(written, image.length);
                committed = true;
                reply(status, { id, outcome: 'installed', running: 'fixture' });
            }
        });
    });
    server.listen(0, '127.0.0.1');
    await once(server, 'listening');
    try {
        const child = spawn(process.execPath, [path.resolve(__dirname, '../../tools/firmware-upload.cjs'), root, member, binary], {
            env: { ...process.env, TINYFAX_UPLOAD_BROKER: `mqtt://127.0.0.1:${server.address().port}` },
            stdio: ['pipe', 'ignore', 'ignore'],
        });
        child.stdin.end(input);
        const [code] = await once(child, 'exit');
        assert.equal(code, disconnect ? 1 : 0);
        assert.equal(committed, !disconnect);
        assert.equal(retried, !disconnect);
    } finally { server.close(); }
}

(async () => {
    const dir = mkdtempSync(path.join(tmpdir(), 'tinyfax-upload-'));
    try {
        const binary = path.join(dir, 'fixture.bin');
        await exercise(binary, false);
        await exercise(binary, true);
        console.log('Upload CLI ignored stale chunk acknowledgments and stopped on disconnect');
    } finally { rmSync(dir, { recursive: true, force: true }); }
})().catch(error => { console.error(error); process.exitCode = 1; });
