# Design

## Context

The ESP32 publishes retained Online on management MQTT connect and registers a retained Offline Last Will. Flespi did send Carol's Will after power loss, but the retained Online outlasted the desired badge freshness. The browser's current refresh window handles reconnects but does not age a retained Online record.

## Goals / Non-Goals

- Bound Online even when the Will is delayed or missing.
- Keep existing send behavior, topics, ACLs, and badge meanings. Do not report P21 readiness.

## Decisions

- Publish retained QoS 1 `online` on management connect and every 10 seconds while connected. Set MQTT 5 Message Expiry Interval to 30 seconds for these publications only. Keep the existing retained `offline` Will without an expiry.
- Use the remaining expiry on the MQTT packet to set the browser deadline. Cap it at 30 seconds. Preserve the deadline through the existing cache refresh window and recompute on render and tab resume. A missing or invalid expiry is Unknown. Explicit Offline replaces Online immediately.
- Confirm that Flespi decrements Message Expiry Interval on retained delivery and stops replaying expired records before rollout. Check that the ESP-MQTT publish property cannot leak into other messages on the management connection.

## Risks / Trade-offs

- Older firmware has no expiry and appears Unknown with the new browser until it is updated. Update and verify printer firmware before publishing the new sender.
- A broker or network delay can show Unknown for a connected printer. It must not be shown as Offline without an explicit Offline message.
