# p21-usb-recovery Specification

## Purpose

Restore print readiness after transient USB failures without restarting the controller.

## Requirements

### Requirement: Recover after a P21 write failure

The driver SHALL mark the P21 unavailable after a write failure and SHALL retry USB recovery at a bounded rate without rebooting the ESP32. The driver SHALL require a successful paper-free probe before marking the P21 available. Recovery SHALL NOT block management MQTT or Settings.

#### Scenario: Write fails without a detach

- **WHEN** a P21 write fails and USB does not report a detach
- **THEN** the driver SHALL attempt recovery without waiting for a detach and SHALL resume print readiness only after a successful paper-free probe

#### Scenario: In-flight submission fails

- **WHEN** a job fails after USB submission starts
- **THEN** the printer SHALL NOT automatically replay that job and SHALL leave jobs that have not started eligible for delivery after recovery
