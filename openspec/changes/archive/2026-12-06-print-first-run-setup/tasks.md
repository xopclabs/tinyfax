# Tasks

## 1. Settings and People

- [x] 1.1 Add the initial display-name step, local persistence, and resume behavior. Verify through the Settings browser flow.
- [x] 1.2 Publish the retained name on each management connection. Scope broker permissions and verify isolation with disposable credentials.
- [x] 1.3 Add the display-name override in People. Verify that unknown IDs do not create rows and that a rename preserves the recipient ID.

## 2. Paper setup sheet

- [x] 2.1 Reuse the setup card renderer and submit the sheet through the P21 path when ready. Save first Wi-Fi success and preserve compatibility with previously configured printers.
- [x] 2.2 Update the device-management and MQTT references. Build the P21 and USB preview variants.

## 3. First-run trial

- [x] 3.1 Flash the ESP32 previously used as Alice. Reset its mutable setup and retained approval and name state without erasing its permanent identity. Apply scoped name permissions to the trial credentials.
- [x] 3.2 With Alice's P21, verify both QR codes, reboot before and after the first successful Wi-Fi connection, and observe name discovery before enrolling a browser. Complete first browser enrollment and record the results and any gaps.
