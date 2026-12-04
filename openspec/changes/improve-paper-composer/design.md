# Design

## Context

`editor.mjs` handles selection, dragging, and undo. `paper.mjs` renders the draft and packs the same raster for preview and sending. The sender already has the authenticated browser's member ID.

## Goals / Non-Goals

Keep text and image edits in the existing draft and history. Keep one raster path for preview and sending. Do not copy printer credentials or add a remote management command.

## Decisions

- Use a native text input over the active box on Paper rather than drawing a caret in Canvas. Match the box's geometry, wrap, and formatting. Keep the editor mounted while typing, support native selection and input methods, and commit the edit to draft history when leaving the box. Use a separate drag affordance on text boxes so a tap enters editing and a drag can still move the box.
- Process each image at its rendered size before drawing it onto Paper. Apply the tone curve and threshold or Floyd–Steinberg dithering to that image alone. Use gamma 0.65 as the initial tone, based on `~/peripage-p21-test/FINDINGS.md`. Do not change printer density or add the experiment's sharpening in this change. A whole-paper filter would also change text and let one image affect another.
- Derive the local URL and setup hotspot name from the enrolled member ID using the same `Tinyfax-` prefix and first eight characters as `tf_member_local_name`. Use a normal link rather than fetching or probing the local device from the hosted page. Show hotspot guidance for cases where the printer is not reachable by name.

## Risks / Trade-offs

- The browser input and Canvas can wrap text differently. Check multiline, resized, and aligned boxes before and after editing.
- Local name resolution varies by device and network. A browser test can verify the link and fallback copy, but it does not verify local printer access.

## Migration Plan

No firmware or stored identity migration is needed. Deploy and roll back with the existing static sender build.
