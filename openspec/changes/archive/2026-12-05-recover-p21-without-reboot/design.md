# Design

## Context

After a failed USB write, the driver stops keepalive probes and waits for a detach. It can remain unavailable with the device still enumerated. Timeout cancellation also waits for a USB completion callback before freeing the transfer.

## Goals / Non-Goals

Recover when the P21 accepts USB transfers again. Keep management MQTT and Settings available without rebooting. Do not retry an interrupted submission or change the charging circuit.

## Decisions

- On failure, mark the P21 unavailable. Retry with backoff and a paper-free probe. Handle a real detach through the normal enumeration path. Restore readiness only after a successful probe.
- Reset or reclaim the endpoint as required by the USB host API. Bound each recovery attempt. Preserve transfer ownership until the host returns it; a late callback must not touch freed storage or restore stale readiness.
- Keep the existing replay decision for jobs whose submission starts. Do not acknowledge jobs solely because recovery is running.

## Risks / Trade-offs

A probe cannot repair every electrical failure. Keep the printer unavailable if the transport cannot safely recover. Host tests can verify driver decisions but not the ESP32 USB controller or charging behavior.
