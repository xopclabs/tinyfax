# Design

## Context

The P21 driver sets density once before it submits the raster header. The legacy job format carries only raster dimensions and pixels, so a receiver cannot reliably distinguish photos from text.

## Goals / Non-Goals

Reuse the existing preview, encrypted send, and streamed print paths. Do not split jobs into regions or add a user-facing density control.

## Decisions

- Download the pinned DejaVu Sans release at build time and verify its SHA-256 before extracting the four faces and license. Serve them with the static sender and keep the downloaded cache out of Git. Load the font before rendering new text so the preview and outgoing raster do not depend on host fonts. Keep text undithered, as the Catprinter service does.
- At the image's rendered size, build a grayscale intermediate, apply the selected gamma, and implement unsharp masking against the P21 research preset (radius 8, 45%, threshold 3). Compare against Pillow reference pixels before Floyd–Steinberg dithering. Keep transparent areas and neighboring elements unaffected.
- Use a new envelope version with an authenticated density field. Accept only 0 and 4 in that version. Parse and validate both versions through the streamed receiver, preserving the selected density through the print handoff. Do not infer it from pixels or overload raster dimensions.

## Risks / Trade-offs

A mixed print favors photos and may produce lighter text than a text-only print. A paper comparison is needed to assess that trade-off. Browser and Pillow blur implementations may differ near edges; use a reference fixture to quantify the difference.

## Migration Plan

Leave versioned density sending off by default. Update receivers separately before enabling it in the hosted sender. The updated receiver continues to accept old senders and queued legacy jobs. Disable new-format sending before rolling back receiver firmware, and account for queued new-format jobs before rollback.
