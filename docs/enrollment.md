# Membership and browser enrollment

## Admission of a new member

Membership is administrator-provisioned. Before handing someone a printer, the administrator assigns a stable member ID, creates scoped MQTT credentials and access rules for the printer and its browsers, provisions those credentials and publishes the member's discoverable record through an administrator-controlled directory.

The printer can then create its own encryption key pair on initial provisioning and publish the corresponding public key under a topic reserved for that printer. The private key is never needed by the administrator. Once the member directory and relevant key record are visible, existing browsers can find the new recipient without new firmware or web assets.

There is no anonymous sign-up. A provisioning script is a possible implementation, but its CLI, broker management API and secret distribution are not specified.

## Enrollment of a browser owned by an existing member

The printer, not the browser, authorizes new signing keys. One enrolled browser can send while its printer is offline; enrollment of a **new** browser requires that owner's printer to be reachable through MQTT to approve it.

1. The owner opens the initial or later enrollment window from [printer Settings](device-management.md). The initial action requires a Printer PIN, working Wi-Fi, and an online broker session. A window lasts five minutes or until the device approves one distinct key.
2. Settings shows a link to the hosted sender. The fragment carries the member identity and pre-issued browser MQTT credential, not the printer credential. If the hotspot has no internet access, the owner leaves it before opening the hosted page.
3. The hosted page removes the fragment and generates a signing key locally. It submits the public key on the member's enrollment topic. The device stores approval and publishes the updated approved-key record. The browser keeps the private key and confirms approval from that record.
4. If the window closed before approval, the browser keeps the same pending key. The owner can reopen enrollment and retry without transferring the MQTT credential again.

The MQTT credential is shared by the member's browsers. Any holder of it can submit an enrollment request for that member and claim an open slot. An ordinary restart or reconnect does not open a new slot.

```mermaid
sequenceDiagram
    participant O as Owner in printer Settings
    participant P as Member ESP32
    participant B as Hosted sender browser
    participant M as flespi
    O->>P: Open enrollment window
    P-->>O: Show enrollment link or code
    O->>B: Open link or paste code
    B->>B: Generate browser signing key
    B->>M: Publish public key to enrollment topic
    M->>P: Deliver enrollment request
    P->>P: Persist approval
    P->>M: Publish retained approved-key record
    M-->>B: Deliver approval
    B->>B: Enable sending
```

## Registration authority and revocation

Browsers may submit signing-key registration requests, but may not publish authoritative approved signing-key records. The printer alone publishes or revokes its member's authorized keys, with the broker enforcing the device's exclusive write permission. This is necessary because a stolen browser retaining a shared MQTT credential could otherwise register a replacement key after its original signing key was revoked.

A revoked signing key must stop being accepted by receiving printers. Revoking only the signing key does **not** revoke a shared browser MQTT password: the old browser may still publish ciphertext that recipients reject. Revoking a compromised MQTT credential or issuing separate credentials per browser requires a distinct broker-credential management policy, which is not yet fixed.

Recipients synchronize the authoritative signing-key directory on each connection before authorizing jobs. If the signing key was revoked before the recipient synchronizes, its queued jobs are rejected. During a live session, the receiver uses the latest records it has processed.

## Recovery after losing all browsers

The owner opens [printer Settings](device-management.md) and starts browser enrollment again. There is no need to restore a lost browser signing private key; a new browser generates a new one and gets printer approval. The printer retains enough limited browser bootstrap information to authorize a new web MQTT session, or an equivalent provisioned recovery mechanism. The details of rotating compromised browser credentials are separate from ordinary enrollment.

The permanent printer MQTT identity and decryption key do not change during browser enrollment, replacement or revocation. See [device management](device-management.md) for reaching the setup UI when home Wi-Fi is unavailable.
