const assert = require('node:assert/strict');
const { spawn } = require('node:child_process');
const { createServer } = require('node:net');
const { resolve } = require('node:path');
const mqtt = require('mqtt-packet');
const { resetTopics } = require('../../tools/member-acl.cjs');

async function runCase(acknowledge) {
    const root = 'tinyfax-test/settings-reset';
    const member = '01'.repeat(16);
    const { request, status } = resetTopics(root, member);
    const received = [];
    const sockets = new Set();
    const options = { protocolVersion: 5 };
    const server = createServer(socket => {
        sockets.add(socket);
        socket.on('close', () => sockets.delete(socket));
        const parser = mqtt.parser(options);
        const send = packet => socket.write(mqtt.generate(packet, options));
        parser.on('packet', packet => {
            if (packet.cmd === 'connect') send({ cmd: 'connack', reasonCode: 0 });
            if (packet.cmd === 'subscribe') {
                assert.deepEqual(packet.subscriptions.map(s => s.topic), [status]);
                send({ cmd: 'suback', messageId: packet.messageId, granted: [1] });
            }
            if (packet.cmd === 'publish') {
                received.push(packet);
                assert.equal(packet.topic, request);
                assert.equal(packet.retain, false);
                assert.equal(packet.properties.messageExpiryInterval, 30);
                const { id, issued } = JSON.parse(packet.payload);
                assert.match(id, /^[0-9a-f]{32}$/);
                assert.ok(Math.abs(issued - Date.now() / 1000) < 3);
                const reply = (replyId, retain = false) => send({ cmd: 'publish', topic: status, retain,
                    payload: JSON.stringify({ id: replyId, state: 'resetting' }) });
                send({ cmd: 'puback', messageId: packet.messageId });
                reply('00'.repeat(16));
                reply(id, true);
                if (acknowledge) reply(id);
            }
        });
        socket.on('data', data => parser.parse(data));
    });
    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
    try {
        const output = await new Promise((resolveExit, reject) => {
            const child = spawn(process.execPath, [resolve(__dirname, '../../tools/settings-reset.cjs'), root, member], {
                env: { ...process.env, TINYFAX_RESET_BROKER: `mqtt://127.0.0.1:${server.address().port}` },
            });
            let stdout = '', stderr = '';
            child.stdout.on('data', chunk => { stdout += chunk; });
            child.stderr.on('data', chunk => { stderr += chunk; });
            child.on('error', reject);
            child.on('close', code => resolveExit({ code, stdout, stderr }));
            child.stdin.end(JSON.stringify({ reset_admin: 'fixture-only' }));
        });
        assert.equal(received.length, 1, output.stderr);
        assert.equal(output.code, acknowledge ? 0 : 1, output.stderr);
        if (acknowledge) assert.equal(JSON.parse(output.stdout).state, 'resetting');
        else assert.match(output.stderr, /timed out/i);
    } finally {
        for (const socket of sockets) socket.destroy();
        await new Promise(resolve => server.close(resolve));
    }
}

(async () => {
    await runCase(true);
    await runCase(false);
    console.log('PASS reset command acknowledgment and timeout');
})().catch(error => { console.error(error.message); process.exitCode = 1; });
