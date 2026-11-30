const { createHash, createPrivateKey, sign } = require('node:crypto');

const target = 'esp32s3';
const maxSize = 0x1f0000;

function encodeManifest({ size, digest }) {
    if (!Number.isInteger(size) || size < 1 || size > maxSize || !/^[0-9a-f]{64}$/.test(digest)) {
        throw Error('Invalid firmware size or digest');
    }
    return Buffer.from(`tinyfax/development-firmware/v1\n${target}\n${size}\n${digest}\n`, 'ascii');
}

function signImage(image, privateKey) {
    const manifest = { target, size: image.length, digest: createHash('sha256').update(image).digest('hex') };
    const bytes = encodeManifest(manifest);
    const key = createPrivateKey(privateKey);
    if (key.asymmetricKeyType !== 'ec' || key.asymmetricKeyDetails.namedCurve !== 'prime256v1') {
        throw Error('Expected a P-256 development firmware signing key');
    }
    return { ...manifest, signature: sign('sha256', bytes, { key, dsaEncoding: 'ieee-p1363' }).toString('hex') };
}

module.exports = { signImage };
