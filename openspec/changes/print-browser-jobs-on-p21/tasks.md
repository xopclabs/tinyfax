# Tasks

## 1. USB host and P21 driver

- [x] 1.1 Add a P21 build that uses native USB host in place of serial/JTAG. Verify the P21 and paper-free preview builds separately and reject a combined configuration.
- [ ] 1.2 Port device matching, raster transfer, and idle keepalive from the tested diagnostics. At the driver boundary, verify raster bytes and command order, idle queries without print commands, and cleanup followed by re-enumeration after disconnect. Update `docs/hardware.md` with the driver boundary and source references.

## 2. Secure receiver and print queue

- [ ] 2.1 Route validated rasters to the P21 queue. Test that invalid and repeated jobs cannot reach USB, expiry and authorization changes invalidate waiting jobs, and a failed replay commit prevents submission. Run the existing preview regressions.
- [ ] 2.2 Enforce FIFO and byte and entry limits. Test overflow, unavailable printer, allocation failure, and disconnect with active and waiting jobs. Verify that only new jobs can reach USB after reconnect and discarded waiting jobs leave no replay entry. Update `docs/print-jobs.md` and resolve only the corresponding entries in `docs/unresolved.md`.

## 3. Diagnostics and on-device capacity

- [ ] 3.1 Publish P21 availability and submission outcomes on the scoped diagnostics topic. Verify transfer outcomes are distinguishable, publish and read permissions are scoped, and diagnostics contain no message content or claim of paper output.
- [ ] 3.2 Measure heap headroom on Carol with Wi-Fi, MQTT, and USB active under maximum-size job load. Set and stress-test the queue cap. Record job sizes, burst and reconnect conditions, minimum free heap, largest free block, and remaining gaps in `results.md`.

## 4. Browser-to-paper verification

- [ ] 4.1 Use development OTA on Carol. Verify hosted-browser text and photo on paper and confirm broker acknowledgment remains the browser's only delivery feedback. Verify paper-free boot and idle keepalive, then reconnect USB while idle and print a new job. Record physical observations separately from MQTT diagnostics in `results.md`.
- [ ] 4.2 Check off the P21 integration step in `docs/roadmap.md` only once `results.md` records all required verification. Leave the interrupted-print recovery and permanent assembly steps open.
