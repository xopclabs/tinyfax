# System boundaries


```mermaid
flowchart LR
    B[Hosted sender browser] -->|Encrypted job over MQTT WSS| M[flespi broker]
    M -->|Recipient inbox over MQTT TLS| E[Recipient ESP32-S3]
    E -->|Accepted raster in preview build| C[PC preview]
    L[Local setup browser] -->|HTTP over LAN or setup hotspot| E
    G[GitHub Releases] -->|HTTPS firmware download| E
```

## Component responsibilities

| Component | Owns | Does not own |
| --- | --- | --- |
| Public static sender website | Composition, preview, text/image rasterization, browser credential storage, message encryption and signatures, MQTT/WSS submission | A backend database, incoming plaintext inbox, device printing, a permanent delivery queue |
| Managed MQTT broker | Connection authentication, per-topic authorization, routing, retained directory/key data, configured offline session queues | Decrypting prints, determining physical print success, signing on behalf of members |
| Printer ESP32-S3 | Permanent device identity, approved browser keys, incoming validation and decryption, replay state, USB preview in bench builds, setup and recovery, update client | Signing messages on behalf of an offline sender browser, serving an internet-accessible API |
| Local configuration UI | Wi-Fi, Printer PIN, browser enrollment and revocation | Normal internet-facing sending endpoint |
| Network administrator | Initial member credentials, broker policy, membership records, firmware release authority | Per-message approval, browser key approval for existing members |

## Normal message path

1. The sender opens the static HTTPS site. It restores that browser's MQTT credentials and private signing key.
2. The site obtains the recipient's public encryption key and the network's recipient information from protected MQTT records.
3. It renders the chosen content into printer-oriented monochrome data, encrypts the job to the recipient printer, and signs the message envelope with the browser's private signing key.
4. It publishes the job directly to the recipient's inbox topic. The sender's printer is not part of this path.
5. The recipient ESP32 checks the directory, signature, and validity window, decrypts the raster, and commits a replay entry.
6. The USB preview build emits the accepted raster to a PC. The checked-in firmware does not yet forward accepted jobs to the P21.

See [identity](identity.md) for the envelope and [print jobs](print-jobs.md) for what acceptance proves.

## Control-plane paths

The printer publishes its public encryption key and the browser signing keys it has approved. The administrator publishes or authorizes network membership. These records are retained on MQTT with restricted write permissions. Printer Wi-Fi recovery is local; retained release requests can be queued while the printer is offline.

The local web service uses the ESP32's assigned DHCP address and may advertise an mDNS hostname, such as `tinyfax-bob.local`. A special DNS server and reserved IP are not required, but mDNS can be blocked by client or network behavior. The setup AP remains the independent fallback; see [device management](device-management.md).
