# USB job preview verification

The opt-in firmware built with ESP-IDF 5.5.4 and `-DTINYFAX_USB_PREVIEW=ON`. The CLI test passed with recorded serial lines and a stub `xdg-open`. The listener ignored console output, reported a signature rejection, and opened only the complete raster with a valid hash. The test decoded the PNG pixels and confirmed temporary file cleanup after normal exit.

Flashed the preview application over USB without erasing NVS. A browser sent a 384 × 20 raster through flespi MQTT 5 to the ESP32 with no printer attached. The CLI showed receipt, signature verification, decryption, raster validation, and acceptance in order. A separate job with an invalid signature stopped at signature verification and produced no PNG. The bench signing record was restored.

`xdg-open` opened the accepted PNG in Loupe with a process-local PNG association. The desktop window showed the job's PNG filename. Decoding the PNG and repacking its pixels produced the browser raster's SHA-256. The original Chromium association did not return promptly; the listener now tracks a long-running launcher without blocking serial reads or killing the viewer. The PNG was removed when the listener received SIGTERM.

The receiver accepted a 65,524-byte raster with no serial listener attached. Repeating the same job after starting the listener returned a duplicate rejection and did not open a PNG. The two-device reconnect test used Linux pseudoterminals and verified that a partial transfer was discarded and only the selected identity reopened. A physical cable interruption mid-transfer and a remote sender deployment were not tested.

## Inline terminal display

The CLI test passed with a pseudoterminal and a stub `kitten icat`. It verified that only the complete, hash-matching raster reached the display command and that a failed command reported the temporary PNG path. A native Kitty 0.51.0 window visibly rendered a verified 128 × 64 raster from recorded USB-format lines directly under the acceptance message. A follow-up live run sent a 384 × 260 cat image from the browser through flespi and the ESP32 to the listener in a tmux pane attached to Kitty. The listener reported all acceptance stages and emitted the Kitty graphics placeholders without reporting a display failure. tmux had graphics passthrough enabled.

## Ciphertext display

Reflashed the preview firmware and sent the cat image again through the browser, flespi, and ESP32 to the tmux listener. The pane showed a colored divider, 12,484 ciphertext bytes with a 96-byte Base64 preview, and the verification stages in order before the inline raster. Automated CLI checks decoded the displayed Base64 for both preview and full modes and verified that redirected output contained no color escapes.

## Key roles

Rebuilt and flashed the preview firmware, then resent the known cat raster to the listener in tmux. The trace showed the approved signing key ID at ECDSA verification and the device key ID before ECDH, HKDF, and AES-GCM decryption. The job reached acceptance. The trace contains key IDs and operations, not private keys or derived secrets.

Run the listener with `python /home/xopc/tinyfax/tools/usb_job_preview.py`. If several ESP32 devices are present, pass `--device` with one of the listed `/dev/serial/by-id` paths.
