# Browser workspace verification

Compared screenshots of the working sender and `.scratch/tinyfax_prototype.html` in headless Chromium 158 at 1280 × 900 and at 430 × 820 with touch emulation. Compared the desktop split view, narrow People and Paper views, the properties panel and Send footer, and the separate Settings page. The sender showed directory fixtures and an editable draft instead of the prototype's sample content. Readiness and counts showed unknown values; Settings kept the real sender setup controls.

The browser check exercised desktop recipient toggles and chip removal, a narrow-screen tap and long press, cancel and Compose actions, and return to People. It checked text sizing, image insertion and removal, duplication, drag and resize, undo and redo, vertical scrolling, and paper width with and without desktop properties. It confirmed selected-element properties appeared above the narrow footer.

A loopback MQTT 5 broker supplied two retained directory entries with separate encryption keys. One click on Send published to both selected recipients. The test decrypted each captured publication with its target software recipient's key and compared the decoded pixels with the browser preview. The broker acknowledged one publication and rejected the other. The browser reported both outcomes by recipient and preserved the draft. It also blocked an oversize image draft and exposed no Save PNG action.

The three existing Node tests passed. No physical phone, managed broker, ESP32, or printer was used for these checks. This change does not reverify device acceptance or paper output.

To repeat the browser check, start the local sender at `http://127.0.0.1:8080/` and launch a dedicated headless Chromium instance with a fresh profile and `--remote-debugging-port=9222`. Run `node /home/xopc/tinyfax/browser/integration/workspace-browser.cjs`. To capture both versions, set `TINYFAX_SCREENSHOTS` to an existing output directory with the local prototype present.

## Compact workspace and text formatting

The Chromium walkthrough passed at 1280 × 900 and at 430 × 820 with touch emulation. People showed green and white mock readiness icons, count placeholders, and a row highlight for selection. The header showed only the printer icon, and Settings kept sender setup. The editor used one toolbar at both widths with chips only on narrow screens. Desktop Paper measured 192 CSS pixels with a 384-pixel raster. Draft errors and send outcomes remained visible near the toolbar.

The formatting check stepped from 12 to 14 points and back. Bold, italic, and underline each changed the raster. After resizing a text box, top, middle, and bottom alignment placed ink at distinct rows. Undo and redo restored the expected pixels. The preview contained only black and white pixels.

The loopback MQTT check again decrypted both publications and matched their pixels to the preview. The browser kept the draft after the broker rejected one publication. All three Node tests and strict OpenSpec validation passed. No physical phone, managed broker, ESP32, or printer was used. Self-send and live readiness were not tested or added.

After the desktop scale correction, the Chromium and loopback MQTT checks passed again. The desktop screenshot at 1280 × 900 showed the 576 CSS pixel paper with properties open and mock recipients visible. The raster remained 384 pixels wide. A separate connection to the managed broker with a deliberately invalid token received a rejection, so the broker answered that probe. The affected browser's saved credential and directory load were not verified.

## Single-publication size

Built with ESP-IDF 5.5.4 and flashed the application over USB without erasing NVS. Through flespi MQTT 5, the ESP32 accepted separate single publications carrying 4,804, 12,004, and 65,524 raster bytes. The serial job IDs and raster SHA-256 hashes matched the sent jobs. The largest raster used the full 1,365 rows possible at 384 pixels wide. The bench signing record was restored after the run. No printer was attached. This test did not exercise interrupted publication delivery.
