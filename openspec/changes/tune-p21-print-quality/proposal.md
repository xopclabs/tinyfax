# Proposal

## Why

The default text is smaller than the Catprinter service's default. The sender's photo processing omits the sharpening and density choices used in the P21 paper tests.

## What Changes

- Default new text boxes to DejaVu Sans at 18 pt.
- Sharpen photos after tone adjustment and before monochrome conversion.
- Use density 4 for text-only jobs and density 0 for jobs with images, including mixed drafts. Keep each draft as one print.
- Keep sending legacy jobs until the printer firmware rollout is complete.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `browser-sender`: Printed text and photo defaults.
- `secure-print-jobs`: Authenticated print density with legacy job support.

## Impact

Changes the browser assets and renderer, the secure job format, and the ESP32 P21 output path. Production activation of new-format sending is separate from implementation.
