# Design

## Context

`secure_receiver.c:receive_job` verifies a job and records acceptance in one call. Only the USB preview build retains raster bytes for output today. The P21 test firmware has separate examples for printing a bundled raster and sending idle battery queries.

## Goals / Non-Goals

Keep USB work off the MQTT callback and keep the P21 driver independent of member identities and authorization. Preserve the paper-free preview build and its acceptance behavior. Do not change the wire format or replay store format.

## Decisions

- **Select the output at build time.** Use native USB host in the P21 build and USB serial/JTAG in the preview build. They share the native USB interface. Port P21 commands and USB enumeration handling from the working paper and keepalive diagnostics. Give the driver one USB owner so idle battery queries cannot interleave with a submission. Do not include the bundled test image or send print commands at boot.
- **Separate validation from acceptance for the P21 path.** Queue an owned, validated raster and the metadata needed to recheck authorization, expiry, and replay identity. Keep temporary queue identity tracking separate from persistent replay entries. Use current directory records, never pre-reconnect records, when rechecking. Serialize that check and replay commit before handing the job to the driver. Waiting must not hold locks needed for MQTT directory updates. Free raster buffers on every exit path.
- **Tie the queue to the current USB connection.** Invalidate pending work on disconnect so a quick reconnect cannot carry queued jobs over. A job whose acceptance was recorded remains in the replay store even if USB submission fails. This favors avoiding duplicate paper over retrying uncertain output.
- **Spool fragmented encrypted jobs.** Keep one MQTT publication and use a 12 KiB receive buffer. Reserve one spool in unused flash plus a small RAM tail, without changing the partition table. Stream signature verification and GCM validation before job acceptance. Hold the spool immutable until the driver finishes, then release it. Only one fragmented job can own the spool at a time; smaller jobs can still use the RAM queue.
- **Bound retained memory by bytes and entries.** Measure internal free heap, minimum free heap, and the largest available block on Carol while USB, Wi-Fi, MQTT, and maximum-size jobs are active. Include the active raster, inbound fragments, verification allocations, and USB buffers in the budget. Choose a queue cap with headroom and retest it under bursts and reconnect. Decline safely on allocation failure.
- **Use retained P21 status for diagnostics.** Reuse the diagnostic topic under the member's firmware status prefix. Report availability, submission counters, and the latest outcome without raster bytes or hashes. Keep publisher rights scoped to the device and subscriber rights to the administrator.

## Risks / Trade-offs

- **Acceptance can precede a failed send.** The replay record remains committed. The result is a failed or uncertain submission, not proof of printing or an invitation to auto-retry.
- **MQTT diagnostics cannot see paper.** Confirm physical output on Carol and record it separately from USB outcomes.
- **A measured queue size is hardware-specific.** Record the board, build, load, and observed headroom. Keep the cap conservative for the tested configuration.

## Migration Plan

Deploy the P21 build to Carol using development OTA. Keep a known-good firmware image available through the existing OTA workflow. Leave device identity, Wi-Fi settings, and replay records intact. Scope diagnostic ACL changes to the test device and administrator before deploying.
