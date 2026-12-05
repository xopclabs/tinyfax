# Design

## Context

The P21 firmware has a management MQTT connection that runs independently of the gated job connection. The broker currently has no shared presence topic. The browser publishes one encrypted job per recipient and already waits for QoS 1 acknowledgments.

## Goals / Non-Goals

Show management connection presence and short send feedback in the hosted sender. Do not change Printer Settings, administrator diagnostics, hosting, or physical print confirmation.

## Decisions

- Give presence its own member topic. Use broker-detected disconnect via a retained offline Last Will and publish retained online state on management connect. Treat clean shutdown separately if it suppresses the will. Test replacement connections so a delayed offline update cannot win after reconnect. Do not repurpose administrator firmware status.
- Subscribe only in the enrolled sender. Render presence against the current member directory and scope the browser cache to the enrolled network and identity. Use current subscription results rather than the cache as the authority. Start a bounded refresh window on load or loss of the presence connection. Measure People render to first and last fresh member state on cold loads and reconnects before selecting the cutoff. Record conditions and the selected cutoff in verification results.
- Keep the existing per-recipient send attempts. Bound the wait for each outcome. Lock draft editing until all attempts settle, and use any broker acknowledgment as success. Drive the decorative dark fill separately from transport progress. Hold it short of completion while pending. Finish with a brief checkmark and clear the draft on success, or restore the idle button and keep the draft on failure.

## Risks / Trade-offs

- Offline detection on sudden power loss depends on the broker and management keepalive. Old firmware and absent records can appear Unknown; test rollout without changing job delivery.
- The checkmark knowingly does not disclose individual failures. It must not be described as confirmation for every recipient or as a print receipt.
