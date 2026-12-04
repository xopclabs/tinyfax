# Identity and cryptography

A member has a stable ID and a display name. The ID addresses jobs; the name is a label. The printer uses its own scoped MQTT credential. Each member's browsers share a separate MQTT credential, but each browser generates its own non-extractable P-256 signing key and stores it in IndexedDB. The member's printer approves that browser's public key. The recipient printer generates and keeps its own P-256 decryption key in NVS and publishes the public key. Neither browser enrollment nor normal OTA gives the browser the printer's private key.

## Send and verify a job

```mermaid
sequenceDiagram
    participant B as Sender browser
    participant M as flespi
    participant P as Recipient ESP32
    B->>M: Read recipient public encryption key
    B->>B: Derive one AES key for this recipient and job
    B->>B: Encrypt raster and sign header plus ciphertext
    B->>M: Publish binary envelope to recipient inbox
    M-->>B: MQTT PUBACK
    M->>P: Deliver envelope
    P->>P: Check identities, approved signing key, and signature
    P->>P: Decrypt and validate raster
    P->>P: Persist replay entry before accepting
    Note over P: USB preview build emits the accepted raster
```

The sender creates a fresh ephemeral P-256 ECDH key pair and a random 12-byte nonce for each recipient envelope. It derives an AES-256 key with HKDF-SHA-256 using the nonce as salt and `tinyfax/bench-job/v1/aes-gcm` as info. AES-GCM encrypts the raster with the header as additional authenticated data and emits a 16-byte tag. The browser signs `tinyfax/bench-job/v1/sign` followed by the header, ciphertext, and GCM tag using ECDSA P-256 with SHA-256. The signature is 64 bytes in fixed-width `r || s` form.

## Job envelope

The encoder is [`encodeFixtureJob`](../browser/secure-job.mjs) and the matching ESP32 decoder is in [`secure_job.c`](../firmware/main/secure_job.c). Despite the encoder's name, the hosted sender uses it. Integer fields are big-endian.

| Byte offset | Field |
| --- | --- |
| 0 | `TFJ` and version byte `1` or `2` |
| 4 | Five 16-byte IDs: sender member, recipient member, browser signing key, recipient encryption key, job |
| 84 | Issuance and expiry, two 32-bit Unix timestamps |
| 92 | 65-byte uncompressed ephemeral P-256 public key |
| 157 | 12-byte nonce |
| 169 | 16-bit raster length |
| 171 | Version 2 only: P21 density byte, either `0` or `4` |
| 171 (v1), 172 (v2) | Ciphertext, 16-byte GCM tag, then 64-byte signature |

Both versions authenticate the full header with the same signature and encryption domains. Version 1 jobs use density 0. Set the Pages repository variable `TINYFAX_PRINT_DENSITY_RECIPIENTS` to a space-separated list of member IDs with updated receivers. The sender uses version 1 for everyone else. Once all receivers are updated, `TINYFAX_ENABLE_PRINT_DENSITY=1` enables version 2 for every recipient in a sender build.

The recipient checks directory membership, the local recipient and key IDs, the validity window, the sender's approved signing key, the signature, and AES-GCM authentication. It validates the decrypted raster before accepting it. The replay ledger holds 32 unexpired sender and job ID pairs in NVS. It fails closed if no slot is available or the write fails. See [print jobs](print-jobs.md) for the acceptance boundary.

## Trust boundaries to review

- **Key discovery trusts the broker.** ACLs protect directory topics against other scoped clients. The browser does not independently pin another printer's encryption key. A broker or administrator that substitutes that key can receive jobs encrypted to the substitute. The receiver likewise trusts the broker's approved signing-key records.
- **TLS and job encryption solve different problems.** The broker sees routing, timing, sizes, and the signed header, including member and key IDs. It does not see the raster plaintext when the recipient key is authentic. It can drop, delay, or replay messages. Compromise of a printer's long-term decryption key can expose previously captured jobs for that key.
- **Hosted code is trusted.** Non-extractable browser keys prevent raw export through Web Crypto, not signing by malicious same-origin code. A malicious hosted update could also read a draft or substitute the recipient key. Malicious printer firmware could read decrypted jobs or stored keys.
- **Credential revocation is separate from key revocation.** Removing a browser signing key prevents future acceptance once recipients see the updated approval record. It does not revoke the member's shared browser MQTT credential. Device keys in ordinary NVS are not protected against physical flash extraction.
