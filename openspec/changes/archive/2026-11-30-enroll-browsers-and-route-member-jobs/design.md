# Design

## Context

The bench uses constants in `firmware/main/bench_identity.h` and `browser/composer.mjs`. `secure_directory.c` reads approval for one preselected sender. `main.c` provisions Wi-Fi and MQTT through USB. Keep the existing signed raster envelope and accepted-raster output seam while replacing these setup and routing shortcuts.

## Goals / Non-Goals

**Goals:** Exercise member admission, owner-managed browser enrollment, and directory-based job authorization with the printer output replaced by USB preview.

**Non-goals:** Issue MQTT credentials at runtime, implement the printer driver, or guarantee ordering between a live job and a simultaneous revocation.

## Decisions

- Provision device identity and both scoped credentials through administrator tooling. Store the device identity separately from owner-editable Wi-Fi and PIN settings. Keep broker management credentials off devices and browsers. Use a separate test namespace or migrate bench devices and permissions together.
- Keep data and management topic permissions separate. Check actual flespi wildcard publish and subscribe enforcement before relying on it. Members and device/key records are retained. Use a complete approval record, including an explicit empty list when no keys remain, so a receiver can distinguish an empty record from one that has not arrived.
- Reload membership and approvals on every receiver connection. Gate authorization per sender on current-connection membership and that sender's fresh record. Do not infer that a subscribe acknowledgment means the retained records arrived. Keep applying live updates and bound the pending job and directory storage. Use the sender and key IDs from the envelope to select a trusted public key, never a public key supplied by the job.
- Serve the shared Tinyfax frontend and styles from flash on both local interfaces, with printer controls in Settings. Local HTTP handles printer setup and links to HTTPS for enrollment and sending. Apply the PIN exemption only on the hotspot interface. Rate-limit PIN attempts on the home network.
- Derive onboarding progress from the printer's saved state, not browser storage. Show Wi-Fi connection before asking the owner to choose a PIN. Keep the hotspot available through that transition and through the enrollment handoff. The configured-printer recovery window remains one minute to join and ten minutes after joining.
- On USB listener attachment, render a setup card with a Wi-Fi join QR, readable SSID and password, and a second QR for `http://192.168.4.1/` with the readable address. Keep the setup card separate from received jobs. The walkthrough uses no physical print output.
- Open the initial five-minute window once, when Wi-Fi is connected, the PIN is saved, and the handoff can be shown. Persist that the initial window opened. Resuming onboarding does not restart its timer. Serialize requests so two distinct keys cannot claim the same window. Durably stage approval before publishing its complete record and reconcile an interrupted publication without approving a second key. Use a correlated result or the authoritative record to confirm an already approved key.
- Hand the member identity and shared browser MQTT credential to the HTTPS sender through a URL fragment. Show a copyable link and the same fragment as a copyable enrollment code in local Settings. Remove the fragment promptly. The browser generates and stores the signing key on the hosted origin before publishing the enrollment request. Keep that pending key for retries. Neither the PIN nor the printer credential is sent to the hosted page.

## Risks / Trade-offs

- The shared hotspot password grants full Settings access during a boot hotspot session. It does not establish who rebooted the printer or who set the first PIN.
- Anyone who holds a member's shared browser credential can claim an open enrollment slot. Revoking an approved key stops job acceptance but leaves that credential's broker access intact.
- A live revocation applies once the receiver processes it. On reconnect the receiver must wait for fresh records before processing queued jobs.
