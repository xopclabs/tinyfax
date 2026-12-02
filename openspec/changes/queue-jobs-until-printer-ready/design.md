# Design

## Context

`docs/mqtt.md` describes the current 600-second session. The receiver separately enforces a ten-minute signed lifetime. `firmware/main/secure_receiver.c` persists a fixed 32-entry replay blob. ESP-MQTT acknowledges an incoming QoS 1 publication when its receive callback returns, before the print worker decides whether to accept it.

## Goals / Non-Goals

Use broker storage rather than appliance flash or RAM for the offline backlog. Keep the existing encrypted publication and P21 streaming buffer. Leave the USB preview build paper-free.

## Decisions

- Use a separate stable MQTT client ID for the P21 job session. Keep management and directory updates independent. Resume jobs only after USB readiness and require fresh directory authorization before accepting a job.
- Qualify MQTT 5 Receive Maximum of one and delayed PUBACK with disposable credentials and inboxes before selecting an ESP32 acknowledgment implementation. Hold the acknowledgment until the spool can take another job. Persist acceptance before USB submission so redelivery after acceptance cannot print twice. If flespi does not hold subsequent jobs or redeliver the unacknowledged job, stop and revisit the transport design.
- Align the MQTT message expiry with the signed deadline. The session expiry remains a separate clock that starts at disconnect. Measure broker queue capacity as well as time retention; neither expiry is a delivery guarantee.
- Expand replay storage based on the 48-hour traffic budget and flash headroom. Avoid rewriting the entire store per job. Preserve live records through migration, keep them when submission is uncertain, and fail closed on commit or capacity failure.

## Risks / Trade-offs

- A backlog can be capped by the broker even inside 48 hours. Record tested message count and payload sizes instead of promising unlimited retention.
- Session migration can strand jobs on the old client ID. Use the existing job identity where feasible and ensure the management connection does not consume that inbox.

## Migration Plan

Qualify the broker first. Deploy the receiver and hosted sender in a coordinated cutover. Clients and firmware that use the previous validity window are incompatible with the new release. Verify migration from the current replay store and document rollback before deploying to Carol. Coordinate with `print-browser-jobs-on-p21` so the final printer and transport references distinguish broker-queued jobs from jobs already accepted for USB submission.
