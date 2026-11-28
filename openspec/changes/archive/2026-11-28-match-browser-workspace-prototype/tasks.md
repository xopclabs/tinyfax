# Tasks

## 1. People and Settings

- [x] 1.1 Match the prototype's header, People rows, and Settings layout. Verify that real directory names and sender setup still appear in the right views, readiness reads as unknown, and counts display dashes.
- [x] 1.2 Match the prototype's recipient selection controls. Verify independent desktop toggles, narrow-screen single tap, long press, multi-selection cancellation and confirmation, and return to People.

## 2. Paper and Send

- [x] 2.1 Match the prototype's toolbar, paper viewport, selection controls, properties, and footer. Verify text and image editing, undo and redo, vertical scroll, stable desktop paper width, and narrow-screen properties above Send.
- [x] 2.2 Remove the PNG export action and its handler. Verify that Send starts publication immediately, uses the current preview raster for each selected recipient, and still rejects drafts above the receiver cap. Verify that an unconfirmed publication preserves the draft.

## 3. Workspace verification

- [x] 3.1 Compare the working sender with `.scratch/tinyfax_prototype.html` in desktop and narrow touch-enabled Chromium viewports. Walk through recipient selection, editing, Settings, and Send with no printer attached. Record sizes, outcomes, test conditions, and gaps in `results.md`. A physical phone is not required.
- [x] 3.2 Check off the browser workspace milestone in `docs/roadmap.md` once the comparison and walkthrough pass.

## 4. Compact workspace and text formatting

- [x] 4.1 Replace readiness text with green and white mock icons. Remove the member total and selection checkmarks. Verify in Chromium that selected rows still highlight, People still shows count placeholders, and Settings still exposes sender setup.
- [x] 4.2 Move the editor actions into one toolbar on desktop and narrow screens. Remove the footer and show recipient chips only at narrow widths. Verify action order, visible send and draft errors, and a 576 CSS pixel desktop paper at 1280 CSS pixels with an unchanged 384-pixel preview raster.
- [x] 4.3 Replace color with bold, italic, underline, three vertical alignments, and a point-size value followed by down and up buttons. Verify point steps, vertical resizing and placement, black raster output, and undo and redo in Chromium.
- [x] 4.4 Repeat the desktop and narrow Chromium walkthroughs and the loopback MQTT send check. Record this revision's outcomes and gaps separately in `results.md`.

## 5. Single-publication size

- [x] 5.1 Lift the 4 KiB test cap without changing the unsigned 16-bit wire field or splitting jobs into multiple publications. Verify that the ESP32 accepts jobs above 4 and 8 KiB and the largest 384-pixel-wide raster, and that the browser blocks a raster above the wire limit.
