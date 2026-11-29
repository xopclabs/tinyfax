# Broker permission verification

A disposable flespi MQTT 5 namespace and four temporary scoped credentials were used to test the proposed permission model. A browser with `to/+` publish access sent to another member and to itself. The browser could submit enrollment for its own member but not another member. Browser credentials could not publish approval records, and a device could not write another member's record. An authorized receiver subscribed to `signing/+` and received a retained approval update published by the owning device.

Flespi returned a successful subscription acknowledgment for an unauthorized browser's exact inbox subscription and an unauthorized device's exact and wildcard subscriptions. It did not deliver the test inbox publication to either unauthorized client during the live observation. This verified live delivery isolation for the tested publication. In a follow-up, all three receiver sessions disconnected before publication and resumed without resubscribing. Only Alice's authorized device received the queued publication; the unauthorized browser and device received none. The permission probe did not use the bench firmware or credentials. It removed its retained record and revoked its temporary credentials.

## Member configuration

Flashed the member-mode application to Alice and Bob without erasing NVS. Provisioned separate scoped credentials and retained membership in the new member namespace. Both ESP32s published their device public keys. Alice's published key matched the previous bench record, and Bob's key was distinct. A fresh headless Chromium profile submitted its own signing public key and Alice's ESP32 approved it through MQTT. The link for that check was assembled from the provisioned values, not opened from the hotspot portal.

## Two-board walkthrough

On the bench, headless Chromium enrolled fresh browser profiles through ESP32 approval. A later test obtained the handoff from the PIN-protected local Settings endpoint rather than constructing it out of band. One open window approved one of two browser keys; the second profile kept its pending identity and succeeded after reopening enrollment in Settings. Reload restored an approved profile. Adding a temporary directory member and public key made the recipient appear without reloading, and removal hid it again. The temporary records and test approval were removed. Two simultaneous fresh Chromium requests produced exactly one approval. In a separate run, Bob rejected enrollment after the five-minute deadline, retained approvals across reboot without reopening enrollment, and then approved the pending browser after a Settings action.

Alice sent to herself and to Bob through the same inbox path. Alice's board was disconnected from Wi-Fi during the latter send. Bob's browser also sent to Alice. Both USB listeners accepted jobs. The PNGs for a two-recipient job decoded to the same raster hash as the browser preview. No printer was attached. With the revised per-member cache allocation, Alice also accepted a full-height 384 × 1,365 raster sent by the hosted browser.

A job queued while Bob was offline was signed by an approved key. Alice revoked it from Settings before Bob reconnected, and Bob reported `unapproved-signing-key` with no PNG for that job. A separate run rejected a false sender signature, an unknown signing key, and a claimed member whose approval record was missing. The temporary membership record was removed.

## Local Settings

The PC joined Alice's setup hotspot and verified DNS returned the portal address and that an HTTP probe redirected to Settings. Hotspot Settings saved and replaced the PIN without requesting the old PIN. The old PIN was then rejected on the home network; the new PIN worked and existing approvals remained visible. The original PIN and the PC's normal connection were restored. Bob's hotspot served Settings at its direct address; a DNS probe to Bob timed out. Neither board started this walkthrough with empty Wi-Fi storage. Phone captive-browser behavior and the full joined-session timeout were not verified.

The two-board walkthrough used Alice and Bob. Carol was later provisioned and added to the directory without changing either board. Carol's initial Wi-Fi setup and browser enrollment were left for the owner walkthrough. Third-member delivery and the deployment milestone remain open.

## Bench flash layout

Flashed Carol with the ESP-IDF 1,500 KiB single-app layout. The generated table kept NVS at `0x9000` with a size of 24 KiB. The flashed app had 32% partition headroom. After reboot, Carol advertised the expected hotspot name derived from her provisioned member ID. No Wi-Fi settings were entered and no browser was enrolled.

## Setup QR preview

Flashed the QR build on Carol. The app had 31% partition headroom. The Python USB listener started after the ESP32 had booted and received a setup raster on request. ZXing decoded the listener's PNG to the expected Wi-Fi payload containing only Carol's hotspot name, WPA type, and hotspot password. The CLI test distinguished setup output from job acceptance. The live check used redirected output and verified the PNG rather than inline rendering or a phone scan. Carol was unconfigured at the time of that check.

## Guided onboarding revision

The owner completed the initial phone setup but reported losing the hotspot after Wi-Fi configuration and having to find the printer's LAN address and re-enter a PIN. The revised firmware serves the shared Tinyfax stylesheet and a guided local Settings flow. Carol was flashed without erasing NVS. Chromium loaded the real LAN page, confirmed that the stylesheet was applied, and saw a single unlock PIN on the configured device. With fixture Settings responses, a narrow Chromium viewport exercised Wi-Fi before PIN, resumed at PIN after reload, and displayed the link and code after saving the PIN. The fixture did not exercise physical Wi-Fi association or MQTT approval.

Four Python CLI tests passed, including setup text and two separate raster records. A host build of the firmware QR generator produced two raster fixtures. ZXing decoded them to the escaped Wi-Fi join payload and the local Settings URL. The revised two-QR card has not been received from an unconfigured ESP32 over live USB. Carol's enrolled state was preserved. A clean phone walkthrough, the configured hotspot timeout, and a live test of the revised first-window timing remain open.

## Local hostname

Built the firmware with the Espressif mDNS component, flashed Carol without erasing NVS, and updated the provisioned hotspot password. Carol advertised her unchanged hotspot name after reboot. A lookup on the home Wi-Fi did not receive an mDNS reply, so LAN name resolution remains unverified.

## Onboarding controls

Flashed Carol with the revised local UI without erasing NVS. Narrow Chromium with fixture Settings responses showed one onboarding step at a time and used a normal HTTPS anchor for the enrollment handoff. The test followed that link into a new tab and checked the copy-link and copy-code fallback values. A screenshot confirmed the handoff has no visible credential fields by default. A live phone handoff was not repeated.

## Settings request stall

On Carol's hotspot, the HTML returned HTTP 200 but the Settings state request timed out. The enrollment task called into MQTT while holding the enrollment mutex; MQTT callbacks could hold the MQTT lock while waiting for that mutex. After moving the enqueue outside the enrollment mutex and flashing Carol, three live state requests returned over the hotspot while Carol reported home Wi-Fi and MQTT connected. The saved PIN was still absent. Carol was then reset without clearing her device identity, and a live hotspot state request confirmed unconfigured Wi-Fi, no PIN, and unlocked setup. The complete phone walkthrough was not repeated during this firmware check.

## Owner walkthrough

The owner reported completing phone onboarding and sending a job to Carol, with output on Carol’s USB reader. The owner observed that the setup hotspot appeared to disappear after setup and was visible again after reboot. Exact shutdown timing was not measured. The owner did not require a deliberate disconnect-and-resume test or another queued-job revocation test for this walkthrough. The earlier Alice-to-Bob queued-job revocation test remains recorded above.

In a separate live USB check after resetting Carol, the listener started after boot and received the setup SSID, address, and both setup images. The decoder check of both QR payloads used the firmware generator with fixture credentials. Independently scanning both QR codes on a phone and exact hotspot timing were not verified.

Local Chromium verified that a saved browser with an empty authoritative approval record returns to enrollment after reload. The deployed sender was not updated with this check during closeout. The printer Settings Chromium fixture, four USB listener tests, and three browser unit tests passed.
