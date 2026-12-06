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
| `presence/<member>` | That printer | Enrolled browsers | Yes |
| `name/<member>` | That printer | Enrolled browsers | Yes |
| `settings/reset/request/<member>` | Scoped reset administrator | That printer | No |
| `settings/reset/status/<member>` | That printer | Scoped reset administrator | No |
| `firmware/request/<member>` | Firmware administrator | That printer | Yes |
| `firmware/status/<member>` | That printer | Firmware administrator and scoped developer | Yes |
| `firmware/upload/<member>` | Scoped developer | That printer | No |
| `firmware/upload-ack/<member>` | That printer | Scoped developer | No |

The ACL permits a browser credential to publish to every inbox. The receiver does not infer the sender from that permission. It verifies the claimed sender against an approved browser signing key. There is no application-level job receipt. Printer presence contains only `online` or `offline`. The printer publishes retained QoS 1 `online` on management connect and renews it every 10 seconds. Each publication has a 30-second MQTT 5 Message Expiry Interval. The browser uses the remaining interval on delivery and shows Unknown after expiry unless it receives another status. The printer's retained QoS 1 `offline` Last Will has no expiry. Presence does not reflect P21 readiness. Grant the presence permission before updating a device, because flespi can reject CONNECT when the credential cannot publish the Last Will. Update printer firmware before deploying the sender that requires expiry. An older printer's `online` message has no expiry and appears as Unknown in that sender.

The name topic carries plain UTF-8. A display name overrides the name in People for an admitted member but cannot create membership or change the member ID. Existing credentials need a per-member device publish rule and a browser read rule to use this feature.

Reset requests are nonretained MQTT 5 messages with a 30-second expiry. The printer subscribes on its management connection at QoS 0 so an ordinary offline reset is not queued. The request JSON contains a 32-character lowercase hex `id` and `issued` in Unix seconds. The printer rejects stale requests. It publishes `{ "id": "…", "state": "resetting" }` after revoking approvals and clearing the retained name. Existing devices need both reset rules before rollout. `resetAdminRules` generates administrator permissions for one member.

[`tools/member-acl.cjs`](../tools/member-acl.cjs) defines the scoped rules; [`tools/create-member-credentials.cjs`](../tools/create-member-credentials.cjs) provisions a device and browser token. Browsers enrolled for the same member share the browser token but have independent signing keys. A successful SUBACK does not prove that a client receives messages: flespi can grant the subscription and filter delivery. Verify isolation by testing message visibility. The [firmware OTA results](../openspec/changes/archive/2026-11-30-request-firmware-updates/results.md) record the live firmware ACL checks.

## Delivery and failure

Browser clients use clean sessions. Enrollment requests use QoS 0. Job publications use QoS 1 and are not retained.

The P21 build keeps device management and directory updates on a separate connection. Its persistent inbox uses a stable client ID and connects only while the P21 is ready. It subscribes to the inbox on a new session and retains the subscription on resume. The receiver checks the current directory before accepting jobs. The job connection requests one unacknowledged publication at a time and delays PUBACK while the appliance processes it.

The inbox session requests 48 hours after disconnect. The browser sets MQTT message expiry and signed validity to 48 hours after sending. These are separate limits. Queued delivery requires an established subscription and a broker that still holds both the session and the message. Broker quotas apply. A newly provisioned printer that has never subscribed has no offline inbox.

PUBACK confirms broker handling, not receiver acceptance or printing. QoS 1 may redeliver work, so the receiver checks persistent replay state. Sending requires neither the sender's printer nor a browser connection to the recipient's local network. See [identity and cryptography](identity.md) for the broker trust boundary and [print jobs](print-jobs.md) for what acceptance means.
