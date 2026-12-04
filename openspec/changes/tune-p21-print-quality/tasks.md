# Tasks

## 1. Browser rendering

- [x] 1.1 Bundle DejaVu Sans and default new text to 18 pt. Verify font loading in the static build and the default in the workspace browser test.
- [x] 1.2 Implement photo sharpening before dithering. Verify the grayscale stage against a Pillow reference fixture and compare the preview to the outgoing raster in the workspace browser test.

## 2. Density and compatibility

- [x] 2.1 Add authenticated density to the next envelope version and preserve it through the streamed receiver. Verify both versions, invalid density and tampering in the secure-job and streamed receiver fixture tests.
- [x] 2.2 Pass validated density to the P21 driver. Verify density 0 and 4 and the legacy fallback in the P21 transport fixture.
- [x] 2.3 Select density by draft content and leave versioned sending disabled by default. Verify text-only, photo-only, mixed, and legacy sends at the workspace browser's MQTT fixture.

## 3. Verification

- [x] 3.1 Record the test conditions and results, including the status of physical print verification and firmware rollout, in `results.md`.
