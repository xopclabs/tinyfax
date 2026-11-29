const { execFileSync } = require('node:child_process');
const { randomUUID } = require('node:crypto');
const { existsSync, readFileSync, writeFileSync } = require('node:fs');
const path = require('node:path');
const { memberRules } = require('./member-acl.cjs');

const repo = path.resolve(__dirname, '..');
const [name, requestedRoot = 'tinyfax-test/members-v1', existingId] = process.argv.slice(2);

async function main() {
    if (!name || !/^[a-z][a-z0-9-]{0,31}$/i.test(name) || !/^[a-z0-9/-]+$/i.test(requestedRoot)) {
        throw Error('Usage: create-member-credentials.cjs <name> [topic-prefix] [existing-member-id]');
    }
    const output = path.join(repo, '.scratch', `${name.toLowerCase()}-member.sops.yaml`);
    if (existsSync(output)) throw Error(`Member already provisioned in ${output}`);
    const { master } = JSON.parse(readFileSync(0, 'utf8'));
    if (!master) throw Error('Read the broker management credential on standard input');
    if (existingId && !/^[0-9a-f]{32}$/.test(existingId)) throw Error('Existing member ID must contain 32 lowercase hex digits');
    const member = existingId || randomUUID().replaceAll('-', '');
    const rules = memberRules(requestedRoot, member);
    async function api(method, suffix, body) {
        const response = await fetch(`https://flespi.io/platform/tokens${suffix}`, {
            method, headers: { Authorization: `FlespiToken ${master}`, 'Content-Type': 'application/json' },
            body: body && JSON.stringify(body), signal: AbortSignal.timeout(10000),
        });
        if (!response.ok) throw Error(`Token API HTTP ${response.status}`);
        return response.json();
    }
    const roles = ['device', 'browser'];
    let tokens = [];
    try {
        const result = await api('POST', '', roles.map(role => ({
            info: `Tinyfax ${name} ${role}`, ttl: 604800, access: { type: 2, acl: rules[role] },
        })));
        tokens = result.result ?? [];
        if (tokens.length !== 2 || !tokens.every(token => token.key && token.id)) throw Error('Did not receive both scoped credentials');
        const payload = { name, member, root: requestedRoot, device: tokens[0].key, browser: tokens[1].key };
        const encrypted = execFileSync('bash', ['-o', 'pipefail', '-c',
            'cat | sops encrypt --input-type json --output-type yaml --filename-override secrets/member.yaml /dev/stdin'],
            { cwd: repo, input: JSON.stringify(payload), stdio: ['pipe', 'pipe', 'ignore'] });
        writeFileSync(output, encrypted, { flag: 'wx', mode: 0o600 });
        console.log(`Saved encrypted credentials for ${name} in ${output}`);
    } catch (error) {
        const cleanup = await Promise.allSettled(tokens.filter(token => token.id).map(token => api('DELETE', `/${token.id}`)));
        if (cleanup.some(result => result.status === 'rejected')) console.error('Could not clean up all credentials created by this run. Check the broker token inventory.');
        throw error;
    }
}

main().catch(error => { console.error(error.message); process.exitCode = 1; });
