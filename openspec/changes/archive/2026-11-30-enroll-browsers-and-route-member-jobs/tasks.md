# Tasks

## 1. Member provisioning and job routing

- [x] 1.1 Verify flespi wildcard publication and enrollment, inbox, and directory permission boundaries using scoped test credentials. Record grants and denials in `results.md` before migrating bench clients.
- [x] 1.2 Provision stable member IDs and scoped credentials separately from Wi-Fi settings. Publish membership and device public keys. Verify distinct identities and that repeated setup preserves the existing private key.
- [x] 1.3 Move job transport to one inbox per member. Verify broadcast is absent and that self-send and third-member delivery need no pair-specific ACLs.
- [x] 1.4 Load live membership and approval records on each receiver connection. Verify multiple authorized senders, rejection of unknown keys and false sender claims, fail-closed behavior with missing records, and revoked queued-job rejection on reconnect.

## 2. Owner setup and browser administration

- [x] 2.1 Serve local printer Settings in the shared Tinyfax layout. Verify guided phone onboarding, PIN-required home access, PIN recovery without losing identity or approvals, and hotspot shutdown after setup and return on reboot.
- [x] 2.2 Move automatic opening of the initial enrollment window to the onboarding handoff. Verify the link and code and successful first browser enrollment. Record the existing bench checks of one approval per window, expiry, reboot, retry, and revocation.
- [x] 2.3 Implement hosted-browser enrollment and identity restore. Verify clean-profile handoff, locally generated signing keys, pending-key retry, discovery of added members, selectable self row, and silent confirmed sends with explicit unconfirmed recipients.

- [x] 2.4 Show a setup card to a late-attaching USB listener. Verify the SSID and password as text, the Wi-Fi join QR, and the Settings URL QR. Check that neither QR contains broker credentials or enrollment data.

## 3. Printer-free system walkthrough

- [x] 3.1 Provision Alice and Bob. Enroll Alice's first browser, send Alice to Bob with Alice's board offline, then verify Alice to Alice. Compare accepted USB output with the browser preview.
- [x] 3.2 Finish Carol's onboarding and browser enrollment on a phone without changing Alice or Bob. Send a job to Carol and check USB output. Record conditions, outcomes, and gaps in `results.md`.
- [x] 3.3 Reconcile the relevant product references with the implemented design. Check off a roadmap milestone only when its stated verification conditions are met.
