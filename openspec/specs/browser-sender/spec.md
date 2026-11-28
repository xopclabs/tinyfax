# browser-sender Specification

## Purpose

Compose and securely send a monochrome print job from a static browser page without requiring a printer for verification.

## Requirements

### Requirement: Restore a manually provisioned sender

The localhost sender SHALL restore the scoped broker credential and its own non-extractable signing key from the same browser profile. It SHALL list only directory members with usable public encryption keys.

#### Scenario: Return to the sender

- **WHEN** a manually provisioned browser reopens the page
- **THEN** it can select an eligible recipient and send without entering the credential again

### Requirement: Render a composed paper raster

Paper SHALL combine multiple text and image elements in one draft and show the exact monochrome raster to be sent. The workspace SHALL NOT offer PNG export. The sender SHALL send each recipient's job in one MQTT publication and reject rasters above the unsigned 16-bit raster length without cropping the draft.

#### Scenario: Send each composition type

- **WHEN** a provisioned browser arranges multiple text and image elements and sends the draft
- **THEN** the ESP32 accepts the authorized job and reports a raster hash matching the Paper preview

### Requirement: Edit elements on Paper

Paper SHALL insert new images at full logical width with their aspect ratio preserved and new text left-aligned below existing content. People SHALL be able to select, move, resize, and remove elements. Text SHALL render in black and support font family, bold, italic, underline, and horizontal and vertical alignment inside its box. Size controls SHALL show points and step down or up through common point sizes. The draft SHALL support undo and redo.

#### Scenario: Adjust and undo an element edit

- **WHEN** a person moves or resizes an element and then undoes the edit
- **THEN** the element returns to its previous position and size, and redo restores the edit

#### Scenario: Format black text inside a box

- **WHEN** a person formats text and aligns it to the bottom of a taller text box
- **THEN** the preview shows the formatting and places the black text at the bottom of the box

### Requirement: Contextual paper workspace

Paper SHALL show a vertically scrollable strip with a fixed 384-pixel logical width. Desktop SHALL center it at 150% scale when space permits and show properties beside it only for a selected element. Narrow screens SHALL fit the paper to the available width and show properties above the bottom of the editor. The canvas SHALL provide the monochrome preview without a separate preview mode.

#### Scenario: Select an element on a narrow screen

- **WHEN** a person selects an element on a narrow screen
- **THEN** its properties open at the bottom of the editor and the selected element is brought into view

#### Scenario: Select an element on desktop

- **WHEN** a person selects an element on desktop
- **THEN** the properties panel opens beside the paper and the paper stays the same width

### Requirement: Choose recipients in People

The sender SHALL show eligible directory members. People SHALL show mock readiness through green and white icons, and dashes for sent and received counts. Selection SHALL use row highlights without checkmarks. Desktop SHALL show People beside Paper and allow independent toggles. Narrow screens SHALL open Paper on a tap or start multi-selection on a long press, with a separate action to open Paper for the selection. The sender SHALL NOT offer Select All or broadcast.

#### Scenario: Choose multiple recipients on a narrow screen

- **WHEN** a person long-presses a member, taps a second member, and opens Paper for the selection
- **THEN** Paper shows both recipients as the send targets

#### Scenario: Choose one recipient on a narrow screen

- **WHEN** a person taps a member outside multi-selection mode
- **THEN** Paper opens with only that member selected and offers a way back to People

#### Scenario: Inspect printer information

- **WHEN** a person views People or the sender's own printer status
- **THEN** the icons show green and white mock readiness without visible status text, and People shows neither numeric print counts nor a member total

### Requirement: Send to selected recipients

The sender SHALL send without a confirmation dialog. It SHALL encrypt the same raster separately for each selected recipient and report which publications the broker acknowledged and which it could not confirm, without implying device receipt or printing. It SHALL preserve the draft on an unconfirmed send and SHALL NOT offer a dedicated retry action.

#### Scenario: Partial broker acknowledgment

- **WHEN** the broker acknowledges one recipient's publication but the sender cannot confirm another's
- **THEN** the sender identifies both outcomes by recipient and preserves the draft

### Requirement: Separate sender Settings

Manual sender setup SHALL be available on a separate Settings page. Settings SHALL offer a way back to the workspace. A provisioned browser SHALL open the workspace without exposing credentials, key controls, or bench diagnostics in the main workflow.

#### Scenario: Edit sender setup

- **WHEN** a person opens Settings from the workspace
- **THEN** they can access manual sender setup without displaying those controls in Paper

### Requirement: Paper toolbar

The toolbar SHALL place Text and Image on the left and Undo, Redo, and Send on the right on desktop and narrow screens. The workspace SHALL show selected recipients as chips on narrow screens only. Paper SHALL NOT have a footer or a monochrome and recipient-count summary.

#### Scenario: Open Paper

- **WHEN** a person opens Paper
- **THEN** the composition and send actions share one toolbar, and recipient chips appear only at narrow widths
