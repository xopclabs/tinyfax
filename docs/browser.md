# Browser application


## Sending interface

An enrolled browser restores its member's browser MQTT credential and its own signing key, connects to the managed broker over WSS, reads the member directory and public keys, and lets the user address a print to a member. It accepts text and images, prepares a thermal-print preview and publishes the encrypted, signed job. The sender's ESP32 is not involved. The current recipient path accepts the job; browser-to-paper output is not integrated yet.

The public page is usable outside the home LAN. It does not require a separate account database or an application backend: its broker connection authenticates the user. GitHub Pages hosts the sender at <https://xopclabs.github.io/tinyfax/>. The Pages workflow builds the static artifact with [`browser/build-pages.cjs`](../browser/build-pages.cjs). If the static host is unavailable, a fresh browser cannot necessarily load the site; this does not by itself disconnect printers already using MQTT.

People includes the current member, who can send to their own printer. Each row shows whether the printer is connected to MQTT. A saved state can appear for up to one second while presence refreshes. If fresh presence does not arrive, the row shows Unknown. Presence does not indicate print readiness or prevent sending.

The Send button shows a fill while publications are pending and locks the canvas. After all attempts finish, at least one broker acknowledgment earns a brief checkmark and clears the canvas. The checkmark does not confirm delivery or printing. If none are acknowledged, the sender keeps the draft and shows an error. The product does not display incoming private messages or maintain chat history on the phone. The source of truth for printer output is the device; recipient metadata and public keys come from the protected network directory.

## Browser secrets and keys

The browser needs a scoped MQTT credential and its own signing private key; the printer's decryption key is never copied to the browser. The browser stores the MQTT credential and a non-extractable Web Crypto `CryptoKey` in the `tinyfax-sender` IndexedDB database. Page JavaScript can use the key to sign, even though it cannot normally export its raw value; the website's origin and script supply remain part of the security trust boundary. See [identity](identity.md).

New browsers enroll through the printer-controlled procedure in [enrollment](enrollment.md). Stored credentials are reusable for subsequent visits from the same browser profile. A different profile, lost browser data or an explicitly revoked browser requires fresh enrollment.

## Relationship to local device UI

The ESP32 has a different, local management interface for Wi-Fi, browser enrollment and printer settings. It may be opened at an mDNS `.local` hostname on a compatible LAN or through the recovery AP. It is not required to run the public sender application. The administrative interface is defined in [device management](device-management.md).

Browser Web Crypto requires a secure context, normally HTTPS. A plain `http://tinyfax-*.local` origin should not be treated as equivalent to the public HTTPS composer when designing cryptographic browser operations.

[`composer.mjs`](../browser/composer.mjs) manages enrollment, broker connections, and sending. The editor renders with browser Canvas, and [`raster.mjs`](../browser/raster.mjs) packs the monochrome result.
