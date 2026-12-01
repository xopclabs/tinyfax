# P21 printing

## Purpose

Print authorized browser jobs on a P21 attached to the recipient ESP32 without a PC.

## ADDED Requirements

### Requirement: Browser job submission

The ESP32 SHALL submit only validated raster jobs to the P21. It SHALL recheck expiry and current sender and signing-key authorization before submission. It SHALL record job acceptance before sending any bytes for that job and SHALL NOT submit if acceptance fails.

#### Scenario: Browser text and photo

- **WHEN** an authorized browser sends a valid text job and a valid photo job to a ready appliance
- **THEN** the P21 produces the corresponding text and photo on paper without a PC

#### Scenario: Authorization changes while waiting

- **WHEN** a waiting job expires or the receiver learns that its sender or signing key is no longer authorized before submission
- **THEN** the receiver drops it without recording acceptance or sending print bytes

### Requirement: Bounded waiting jobs

While the P21 is available, the ESP32 SHALL hold waiting jobs in a bounded RAM queue and submit them in arrival order. It SHALL decline new jobs when the queue is full or the P21 is unavailable, without recording acceptance for them.

#### Scenario: Full queue

- **WHEN** a new valid job arrives and the waiting queue is full
- **THEN** the receiver declines it and preserves the jobs already waiting

#### Scenario: Printer not attached

- **WHEN** a valid job arrives while the P21 is unavailable
- **THEN** the receiver declines it without holding it for reconnect

### Requirement: USB reconnect and idle keepalive

The ESP32 SHALL use paper-free keepalive while idle. On USB disconnect it SHALL discard unstarted jobs without recording their acceptance and SHALL NOT automatically resend an active submission. It SHALL automatically resume keepalive and allow new jobs after the P21 reconnects.

#### Scenario: Disconnect with outstanding jobs

- **WHEN** the P21 disconnects during a submission with jobs waiting and then reconnects
- **THEN** the ESP32 does not send the active job again or submit any of the waiting jobs, and a new valid job can print

#### Scenario: Idle appliance

- **WHEN** the appliance boots and stays idle with a P21 attached
- **THEN** keepalive does not consume paper and a later valid job can print

### Requirement: Administrator submission diagnostics

The ESP32 SHALL publish P21 availability and USB submission outcomes through MQTT diagnostics readable only by the administrator. Diagnostics SHALL NOT include message content or claim that a completed USB submission proves paper output. Browser feedback SHALL remain limited to publication status.

#### Scenario: Submission completes or is interrupted

- **WHEN** USB submission completes or is interrupted
- **THEN** the administrator can distinguish those outcomes without a PC attached, and the sender sees no print confirmation
