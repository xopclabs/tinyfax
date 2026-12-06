# Design

## Context

The USB preview build already renders a setup card. The normal P21 build does not print it. The administrator's retained directory controls membership and provides the initial name shown in People.

## Goals / Non-Goals

- Let the new owner start setup with a phone and the printed sheet.
- Preserve the printer's permanent identity on setup reset. Do not change membership admission or require a browser enrollment to receive.

## Decisions

- Share setup card rendering between preview and P21. Use the existing P21 output path, independent of MQTT, and submit at most once per boot. Wait for printer readiness. Do not resubmit if output may have started. Keep the two QR payloads separate for ordinary phone camera scanning.
- Record first home Wi-Fi success when the station obtains an IP address. Treat existing printers with a saved PIN or completed enrollment as already past this milestone. Do not infer success from saved Wi-Fi credentials alone.
- Store the display name during the first Settings step. Validate it as bounded, nonempty UTF-8. Publish it on a separate retained per-member record when management MQTT connects. Add a scoped device publish rule and a browser read rule. The browser uses the record only as a name override for an ID listed in the administrator's directory. Existing clients can keep using directory names during rollout.
- For the Alice onboarding trial, clear mutable setup state, first-run markers, and retained approval and name overrides. Preserve the member ID, broker credentials, and device encryption key. Do not reset Bob or Carol.

## Risks / Trade-offs

- Phone cameras and captive browsers handle Wi-Fi QR codes differently. Print human-readable fallback details and check both codes on the physical sheet.
- Existing broker credentials need the new rules before they can exchange names. Verify the rules on the trial credentials before relying on live discovery.
