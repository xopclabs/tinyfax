# MQTT transport

Tinyfax uses one managed flespi broker. The hosted sender connects to `wss://mqtt.flespi.io/mqtt` over MQTT 5. The ESP32 connects to `mqtts://mqtt.flespi.io:8883` with the ESP-IDF certificate bundle. Both connect outbound. There is no Tinyfax application server in the message path.

```mermaid
flowchart LR
    H[GitHub Pages] -->|Static assets| B[Sender browser]
    A[Network administrator] -->|Member directory and release requests| M[flespi]
    B -->|Signed encrypted job over WSS| M
    M -->|Recipient inbox over TLS| P[Recipient ESP32]
    P -->|Public encryption key and approved browser keys| M
    P -->|Accepted raster in preview build| U[USB preview program]
```

## Topics and permissions

The bench member network uses `tinyfax-test/members-v1` as its provisioned root. The table uses `<root>` because the root is configuration, not part of the wire format. `<member>` is a stable member ID, not a display name. Read and write permissions below describe the scoped roles. The broker management credential is separate and more privileged.

| Topic under `<root>` | Publisher | Readers | Retained |
| --- | --- | --- | --- |
| `members` | Administrator | Printers and browsers | Yes |
| `encryption/<member>` | That printer | Browsers | Yes |
| `signing/<member>` | That printer | Printers and that member's browsers | Yes |
| `enroll/<member>` | That member's browsers | That printer | No |
| `to/<member>` | Enrolled or provisioned browser credentials | That printer | No |
| `firmware/request/<member>` | Firmware administrator | That printer | Yes |
| `firmware/status/<member>` | That printer | Firmware administrator and scoped developer | Yes |
| `firmware/upload/<member>` | Scoped developer | That printer | No |
| `firmware/upload-ack/<member>` | That printer | Scoped developer | No |

The ACL permits a browser credential to publish to every inbox. The receiver does not infer the sender from that permission. It verifies the claimed sender against an approved browser signing key. There is no application-level job receipt or general presence topic in this path. Carol's experimental P21 telemetry is separate from release status and is not part of the repository firmware.

[`tools/member-acl.cjs`](../tools/member-acl.cjs) defines the scoped rules; [`tools/create-member-credentials.cjs`](../tools/create-member-credentials.cjs) provisions a device and browser token. Browsers enrolled for the same member share the browser token but have independent signing keys. A successful SUBACK does not prove that a client receives messages: flespi can grant the subscription and filter delivery. Verify isolation by testing message visibility. The [firmware OTA results](../openspec/changes/archive/2026-11-30-request-firmware-updates/results.md) record the live firmware ACL checks.

## Delivery and failure

Browser clients use clean sessions. The printer uses a stable client ID and requests a 600-second session expiry. On a new session it subscribes to its inbox at QoS 1. On a resumed session it keeps the existing inbox subscription. On connection it refreshes the member directory and signing keys before authorizing jobs. Enrollment requests use QoS 0. Job publications use QoS 1 and are not retained.

An offline printer can receive queued work only if its inbox subscription already exists and the broker still has its session and message. The browser does not set MQTT message expiry on job publications. The receiver enforces the signed job's 600-second validity window after delivery. Session expiry and the signed validity window are separate limits. Broker quotas and outage behavior still need qualification. A newly provisioned printer that has never subscribed has no offline inbox.

PUBACK confirms broker handling, not receiver acceptance or printing. QoS 1 may redeliver work, so the receiver checks persistent replay state. Sending requires neither the sender's printer nor a browser connection to the recipient's local network. See [identity and cryptography](identity.md) for the broker trust boundary and [print jobs](print-jobs.md) for what acceptance means.
