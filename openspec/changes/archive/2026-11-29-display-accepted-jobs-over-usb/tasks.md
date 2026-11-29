# Tasks

## 1. Firmware preview output

- [x] 1.1 Add opt-in progress and rejection records at the actual receiver checks. Verify the success sequence and that a rejected job emits no later success stages or pixels.
- [x] 1.2 Stream accepted pixels as bounded tagged USB records. Verify length, dimensions, ordering, and hash against a known raster, and verify that USB backpressure does not change job acceptance.

## 2. PC listener

- [x] 2.1 Implement the serial listener and PNG handoff. Verify that ordinary logs are ignored, incomplete or corrupt rasters never render, valid PNG pixels match the fixture, and unavailable inline display leaves the file available until normal exit.
- [x] 2.2 Implement single-board auto-selection, explicit choice, and reconnect by stable identity. Verify that disconnect discards a partial transfer and that another connected board does not replace the selected one.

## 3. Printer-free walkthrough

- [x] 3.1 Build and flash the test firmware. Use the existing broker and browser to send a known draft without a printer, observe the actual step sequence, and confirm that the received PNG matches the browser raster and that the CLI displays a verified raster inline in Kitty. Record conditions, outcome, and gaps in `results.md`.
- [x] 3.2 Mark the PC display milestone in `docs/roadmap.md` after the walkthrough passes.
