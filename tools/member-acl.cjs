const rule = (topic, action) => ({ uri: 'mqtt', topic, actions: [action] });

function firmwareTopics(root, member) {
    return { request: `${root}/firmware/request/${member}`, status: `${root}/firmware/status/${member}` };
}

function firmwareAdminRules(root) {
    const { request, status } = firmwareTopics(root, '+');
    return [rule(request, 'publish'), rule(status, 'subscribe')];
}

function memberRules(root, member) {
    const { request, status } = firmwareTopics(root, member);
    const path = (family, suffix) => `${root}/${family}/${suffix}`;
    return {
        browser: [rule(`${root}/members`, 'subscribe'), rule(path('encryption', '+'), 'subscribe'),
            rule(path('signing', member), 'subscribe'), rule(path('to', '+'), 'publish'),
            rule(path('enroll', member), 'publish')],
        device: [rule(`${root}/members`, 'subscribe'), rule(path('to', member), 'subscribe'),
            rule(path('enroll', member), 'subscribe'), rule(path('signing', '+'), 'subscribe'),
            rule(path('signing', member), 'publish'), rule(path('encryption', member), 'publish'),
            rule(request, 'subscribe'), rule(status, 'publish')],
    };
}

module.exports = { firmwareAdminRules, firmwareTopics, memberRules };
