import { writeFileSync } from 'node:fs';
import { encodeFixtureJob } from '../../browser/secure-job.mjs';

const { subtle } = crypto;
const signing = await subtle.generateKey({ name: 'ECDSA', namedCurve: 'P-256' }, true, ['sign', 'verify']);
const recipient = await subtle.generateKey({ name: 'ECDH', namedCurve: 'P-256' }, true, ['deriveBits']);
const ids = Array.from({ length: 5 }, (_, i) => new Uint8Array(16).fill(i + 1));
const raster = new Uint8Array(4 + 48 * 1365);
new DataView(raster.buffer).setUint16(0, 384);
new DataView(raster.buffer).setUint16(2, 1365);
for (let i = 4; i < raster.length; ++i) raster[i] = i % 251;
const wire = await encodeFixtureJob({ ids, issuedAt: 1700000000, signingKey: signing.privateKey, recipientKey: recipient.publicKey, raster,
    density: process.argv[3] === 'density' ? 4 : undefined });
if (process.argv[3] === 'legacy') {
    new DataView(wire.buffer, wire.byteOffset).setUint32(88, 1700000600);
    const body = wire.subarray(0, wire.length - 64);
    const signature = await subtle.sign({ name: 'ECDSA', hash: 'SHA-256' }, signing.privateKey,
        Buffer.concat([Buffer.from('tinyfax/bench-job/v1/sign'), body]));
    wire.set(new Uint8Array(signature), body.length);
}
const point = await subtle.exportKey('raw', signing.publicKey);
const { d } = await subtle.exportKey('jwk', recipient.privateKey);
writeFileSync(process.argv[2], Buffer.concat([new Uint8Array(point), Buffer.from(d, 'base64url'), wire]));
