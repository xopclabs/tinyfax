## ADDED Requirements

### Requirement: Readiness-gated member inbox

The P21 build SHALL connect its persistent job session only while the printer is ready. It SHALL preserve an established inbox subscription during disconnection and request a 48-hour session expiry. Device management SHALL remain independent of printer readiness. No offline inbox is required before the first ready connection.

#### Scenario: Slow printer startup

- **WHEN** the ESP32 boots with jobs queued and the P21 is not ready
- **THEN** device management can connect, and the jobs remain at the broker until the P21 is ready

#### Scenario: Printer stops being ready

- **WHEN** the P21 becomes unavailable while the ESP32 remains online
- **THEN** the job session disconnects, and new jobs sent after disconnect can queue at the broker without interrupting device management

### Requirement: Bounded backlog delivery

The P21 build SHALL pace QoS 1 delivery so an eligible job is not discarded merely because the local spool is occupied. It SHALL acknowledge terminal rejections so they do not block later jobs. It SHALL NOT automatically retry a USB submission after job acceptance.

#### Scenario: Backlog exceeds local buffering

- **WHEN** multiple eligible maximum-size jobs are queued at the broker
- **THEN** the appliance accepts them as the broker delivers them without dropping any because its spool is occupied; delivery order after session resume is not guaranteed

#### Scenario: Disconnect before job acceptance

- **WHEN** the job connection closes before an in-flight job receives a terminal decision
- **THEN** an unacknowledged publication remains eligible for redelivery on session resume
