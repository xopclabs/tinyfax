## 1. Publish presence

- [x] 1.1 Add member presence to the management MQTT connection and scope device and browser permissions in the member ACL tooling.
- [x] 1.2 Verify access boundaries and retained Online and Offline transitions on connect, disconnect, abrupt loss, and reconnect with disposable broker credentials and topics.

## 2. Show presence in People

- [x] 2.1 Subscribe in the enrolled sender and render accessible status dots, including the enrolled member. Verify cache, refresh, disconnect, and Unknown behavior with browser fixtures at desktop and phone widths.
- [x] 2.2 Measure live presence refresh on repeated connections before selecting the cache cutoff. Record the measurements, conditions, and cutoff rationale.

## 3. Confirm sending

- [x] 3.1 Implement the dark fill, short checkmark, draft lock, and reduced-motion behavior around the actual send outcomes.
- [x] 3.2 Verify pending, all acknowledged, partially acknowledged, and no acknowledgment in the browser fixture. Check that the existing raster payload remains unchanged.
- [x] 3.3 Record outcomes and gaps in `results.md` and update the browser and MQTT references to match the verified behavior.
- [x] 3.4 Show loading during saved enrollment restoration and verify that a delayed approval check does not reveal the enrollment form.
