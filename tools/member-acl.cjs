const rule = (topic, action) => ({ uri: 'mqtt', topic, actions: [action] });

function memberRules(root, member) {
    const path = (family, suffix) => `${root}/${family}/${suffix}`;
    return {
        browser: [rule(`${root}/members`, 'subscribe'), rule(path('encryption', '+'), 'subscribe'),
            rule(path('signing', member), 'subscribe'), rule(path('to', '+'), 'publish'),
            rule(path('enroll', member), 'publish')],
        device: [rule(`${root}/members`, 'subscribe'), rule(path('to', member), 'subscribe'),
            rule(path('enroll', member), 'subscribe'), rule(path('signing', '+'), 'subscribe'),
            rule(path('signing', member), 'publish'), rule(path('encryption', member), 'publish')],
    };
}

module.exports = { memberRules };
