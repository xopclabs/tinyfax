# Proposal

## Why

The working sender has a paper editor, but its layout and controls still differ from the prototype. Matching the prototype gives the workspace a consistent design before the printer-free messaging demo.

## What Changes

- Match the prototype's People, Paper, and Settings layout, styling, and interactions on desktop and narrow screens.
- Show mock printer readiness through green and white icons, with dashes for sent and received counts. Keep real directory entries and sender setup.
- Use one toolbar on desktop and narrow screens. Keep recipient chips on narrow screens and show desktop Paper at 150% scale.
- Set text in black and offer bold, italic, underline, and vertical alignment within its box.
- Keep Send as a single action through the existing secure send path. Remove Save PNG from the workspace.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `browser-sender`: Refine the workspace and Settings, display placeholder printer information, and remove PNG export.

## Impact

Changes affect the browser markup, stylesheet, composer, editor, and browser tests. The browser and firmware lift the 4 KiB test ceiling to the existing job format's 16-bit raster length. The job format and sender credentials are unchanged. Live readiness, print counts, self-send, and new receipt handling are outside this change.
