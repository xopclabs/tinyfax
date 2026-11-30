## 1. Prepare Carol’s migration

- [x] 1.1 Measure Carol’s flash and inspect the existing partition table. Fit and build two app slots with rollback enabled while preserving the NVS offset and size. Prepare USB recovery and record identity and setup checks before flashing.
- [x] 1.2 Migrate Carol over USB without erasing NVS. Verify preserved identity, Wi-Fi, PIN, and browser approvals. Leave Alice and Bob unchanged.

## 2. Request and report updates

- [x] 2.1 Add per-printer request and status permissions and administrator tooling. Verify the authorized paths and isolation from browsers and other printers on the broker.
- [x] 2.2 Implement retained request handling, persistent request state, deduplication, replacement after completion, and retained outcome publishing.

## 3. Install and confirm releases

- [x] 3.1 Build a repeatable per-tag GitHub release binary. Download from the configured source into the inactive slot with HTTPS and target validation, transient retry, and terminal asset errors.
- [x] 3.2 Record activation attempts across reboot. Confirm local boot health or roll back without requiring MQTT or a P21. Publish the outcome after reconnecting.

## 4. Verify and hand back

- [x] 4.1 On Carol, request an exact release while offline and verify installation and status after reconnect. Exercise an explicit downgrade, interrupted download, invalid asset, and failed boot. Verify that a rolled-back request is not replayed and a new ID can retry the tag. Verify confirmation without MQTT and preservation of identity and setup.
- [x] 4.2 Record conditions, outcomes, and gaps in `results.md`. Align the firmware reference, unresolved choices, and roadmap with the verified HTTPS trust policy. Reset Carol to first-run before handoff after checking preservation. Leave Alice and Bob unchanged.
