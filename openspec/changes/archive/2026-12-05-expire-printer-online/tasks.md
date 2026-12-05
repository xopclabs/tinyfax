# Tasks

## 1. Broker and firmware

- [x] 1.1 Use disposable flespi topics to verify remaining expiry on late subscription, absence after expiry, and retained Offline after abrupt disconnect.
- [x] 1.2 Publish and renew expiring Online on management MQTT. Verify the expiry property cannot attach to unrelated publications. Preserve the Offline Will.

## 2. Sender

- [x] 2.1 Update the People badge deadline and cache rules. Test renewal, late retained delivery, expiry while open, missing expiry, and explicit Offline.
- [x] 2.2 Update the MQTT reference with expiry and rollout behavior.

## 3. Verification

- [x] 3.1 Cross-compile the P21 firmware and run the sender tests. On Carol, time Online renewal, power loss, and reconnect with the sender open. Record conditions and outcomes in `results.md`.
