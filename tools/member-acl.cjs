const rule = (topic, action) => ({ uri: 'mqtt', topic, actions: [action] });

function firmwareTopics(root, member) {
    return { request: `${root}/firmware/request/${member}`, status: `${root}/firmware/status/${member}` };
}

function firmwareAdminRules(root) {
    const { request, status } = firmwareTopics(root, '+');
    return [rule(request, 'publish'), rule(status, 'subscribe')];
}

function firmwareUploadTopics(root, member) {
    return { upload: `${root}/firmware/upload/${member}`, acknowledgment: `${root}/firmware/upload-ack/${member}` };
}

function firmwareDeveloperRules(root, member) {
    const { upload, acknowledgment } = firmwareUploadTopics(root, member);
    return [rule(upload, 'publish'), rule(acknowledgment, 'subscribe'), rule(firmwareTopics(root, member).status, 'subscribe')];
}

function resetTopics(root, member) {
    return { request: `${root}/settings/reset/request/${member}`, status: `${root}/settings/reset/status/${member}` };
}

function resetAdminRules(root, member) {
    const { request, status } = resetTopics(root, member);
    return [rule(request, 'publish'), rule(status, 'subscribe')];
}

function memberRules(root, member) {
    const { upload, acknowledgment } = firmwareUploadTopics(root, member);
    const { request, status } = firmwareTopics(root, member);
    const reset = resetTopics(root, member);
    const path = (family, suffix) => `${root}/${family}/${suffix}`;
    return {
        browser: [rule(`${root}/members`, 'subscribe'), rule(path('encryption', '+'), 'subscribe'),
            rule(path('signing', member), 'subscribe'), rule(path('to', '+'), 'publish'),
            rule(path('enroll', member), 'publish'), rule(path('presence', '+'), 'subscribe'), rule(path('name', '+'), 'subscribe')],
        device: [rule(`${root}/members`, 'subscribe'), rule(path('to', member), 'subscribe'),
            rule(path('enroll', member), 'subscribe'), rule(path('signing', '+'), 'subscribe'),
            rule(path('signing', member), 'publish'), rule(path('encryption', member), 'publish'),
            rule(reset.request, 'subscribe'), rule(reset.status, 'publish'),
            rule(request, 'subscribe'), rule(status, 'publish'), rule(path('presence', member), 'publish'), rule(path('name', member), 'publish'), rule(upload, 'subscribe'), rule(acknowledgment, 'publish')],
    };
}

module.exports = { firmwareAdminRules, firmwareDeveloperRules, firmwareTopics, firmwareUploadTopics, resetAdminRules, resetTopics, memberRules };
