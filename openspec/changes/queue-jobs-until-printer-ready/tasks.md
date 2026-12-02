# Tasks

## 1. Qualify flespi

- [x] 1.1 Use a disposable inbox to verify that Receive Maximum of one and delayed PUBACK keep the second queued publication at the broker and that an unacknowledged first publication is redelivered on session resume. Stop for a design decision if either check fails.
- [ ] 1.2 Measure queue capacity with maximum-size publications and verify session and message expiry independently. Test a 48-hour request on the intended plan and verify queued delivery after at least 24 hours without printing. Record conditions and observed bounds in `results.md`.

## 2. Gate and pace the job connection

- [x] 2.1 Separate the persistent job connection from management. With a fake printer, verify slow USB startup, USB loss, and reconnect while management stays online. Verify fresh directory authorization before acceptance.
- [x] 2.2 Implement acknowledgment pacing. Verify a complete backlog larger than local capacity without assuming broker order on resume, terminal rejection followed by another job, redelivery before acceptance, and no repeated USB submission after acceptance. Document the transport in `docs/mqtt.md` and `docs/print-jobs.md`.

## 3. Extend signed validity and replay capacity

- [x] 3.1 Verify the browser and receiver agree on 48-hour expiry and that the receiver rejects older ten-minute jobs. Test signed expiry and revocation without paper.
- [x] 3.2 Size replay capacity against the traffic budget and flash headroom. Verify migration, more than 32 live records, duplicate rejection after reboot, commit failure, and full-store rejection without live eviction. Document the capacity in `docs/firmware-and-storage.md`.

## 4. Verify on hardware

- [x] 4.1 Verify the flashed appliance can run management without an attached P21. Use the broker probe and simulated printer for readiness transitions. Record the existing physical recovery observation and distinguish it from verification of the new inbox. A separate physical detach test is not required.
