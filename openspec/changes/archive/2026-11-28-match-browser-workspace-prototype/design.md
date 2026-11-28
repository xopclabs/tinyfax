# Design

## Context

The working sender splits layout across `browser/index.html` and `browser/workspace.css`. `browser/composer.mjs` owns recipient selection and publication. `browser/editor.mjs` owns editing and preview. Use `.scratch/tinyfax_prototype.html` as the local visual and interaction reference and the [spec delta](specs/browser-sender/spec.md) as the behavior contract.

## Goals / Non-Goals

**Goals:** Keep the reference's People and Paper structure and preserve the existing directory, settings storage, and secure publication code.

**Non-Goals:** Add a status service, new settings routes, or changes to the wire format.

## Decisions

- Port the prototype's markup and styles into the working sender rather than replacing the app with the standalone mock. Preserve real directory and setup binding points. Keep the desktop split view, narrow People and Paper views, and Settings navigation.
- Keep the existing composer as the source of truth for recipient selection and Send. Reuse its tap and long-press handling where it matches the reference. Apply the prototype's selection controls and labels without adding parallel selection state.
- Keep printer readiness and print counts in named mock display values. Draw green and white readiness icons with accessible names in People and the header. Omit visible readiness labels, including in Settings, and never use mock values to gate Send.
- Put Text and Image at the left of one toolbar and Undo, Redo, and Send at the right. Keep the selected recipients visible in People through the row highlight and show recipient chips only on narrow screens. Put send results and draft errors near the toolbar rather than in a footer.
- Scale the desktop paper and its editing handles to fit a 576 CSS pixel display width, capped by the available space, while keeping the raster at 384 pixels. Convert pointer movement back to logical paper coordinates.
- Store text formatting and box height in the draft and its undo snapshots. Use one point-to-pixel conversion for measurement and drawing. Step through a shared list of common point sizes. Render black text, align it within its box, and draw underlines in the same raster used by preview and Send.
- Remove the PNG button and its event handler. Keep preview generation and the existing raster passed to Send unchanged.

## Single-publication size

Keep the unsigned 16-bit raster length. ESP-MQTT advertises the receive buffer as its packet limit, so size that buffer for the maximum envelope plus MQTT framing. Assemble receive callbacks for one publication before verification. Process a complete publication directly when the directory is ready, and allocate decrypt output only for the job at hand.

## Risks / Trade-offs

- The reference is local and ignored by Git. Record the viewport sizes and the areas compared in `results.md` so reviewers know what was checked.
- Readiness is a visual fixture. Keep it separate from the directory, broker connection, and send outcomes.
