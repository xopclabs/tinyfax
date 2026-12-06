# browser-sender Specification

## Purpose

Compose and securely send a monochrome print job from a static browser page without requiring a printer for verification.

## Requirements

### Requirement: Load the hosted sender without an application server

The sender SHALL run from a static HTTPS origin at its deployed project path. The artifact SHALL contain all scripts and styles required to open the sender and connect to MQTT. The artifact SHALL NOT contain credentials or local device configuration.

#### Scenario: Open a deployed project page

- **WHEN** a fresh browser opens the published sender URL
- **THEN** it loads the sender and its MQTT client without contacting a Tinyfax application server

### Requirement: Restore a manually provisioned sender

The sender SHALL restore the enrolled member identity, scoped broker credential and its own non-extractable signing key from the same browser profile. It SHALL update People as eligible directory records change.

#### Scenario: Return to the sender

- **WHEN** an enrolled browser reopens the page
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

People SHALL list eligible members, label the current member '(you)', and allow self-send with a usable encryption key. People SHALL omit unavailable status and counts. Desktop SHALL show People beside Paper with independent row toggles and highlight selections without checkmarks. On narrow screens, tapping opens Paper and long-press starts multi-selection with a separate action to open Paper. The sender SHALL NOT offer Select All or broadcast.

#### Scenario: Choose multiple recipients on a narrow screen

- **WHEN** a person long-presses a member, taps a second member, and opens Paper for the selection
- **THEN** Paper shows both recipients as the send targets

#### Scenario: Choose one recipient on a narrow screen

- **WHEN** a person taps a member outside multi-selection mode
- **THEN** Paper opens with only that member selected and offers a way back to People

#### Scenario: Inspect printer information

- **WHEN** People opens without live readiness or print-count data
- **THEN** the sender shows neither status icons nor counts for that data

#### Scenario: Send to yourself

- **WHEN** an enrolled browser selects its own member in People and sends a valid job
- **THEN** the sender publishes the encrypted job to that member’s inbox through the same path as any other job

### Requirement: Send to selected recipients

The sender SHALL send without a confirmation dialog and encrypt the same raster separately for each selected recipient. It SHALL lock the canvas and prevent another send while the attempts are pending. The Send button SHALL show a darker fill moving left to right without implying measured progress or completing before the outcome is known. Reduced-motion mode SHALL convey the same states without the moving fill.

#### Scenario: Complete broker acknowledgment

- **WHEN** all selected recipients' publications have been acknowledged by the broker
- **THEN** the sender SHALL finish the animation, briefly show a checkmark, and clear the canvas without implying device receipt or printing

#### Scenario: Partial broker acknowledgment

- **WHEN** all send attempts have finished and at least one but not all publications were acknowledged by the broker
- **THEN** the sender SHALL finish the animation, briefly show a checkmark, and clear the canvas without presenting a partial-success warning or implying device receipt or printing

#### Scenario: No broker acknowledgment

- **WHEN** all send attempts have finished and none were acknowledged by the broker
- **THEN** the sender SHALL show an error, unlock and preserve the draft, and SHALL NOT offer a dedicated retry action

### Requirement: Separate sender Settings

The hosted sender SHALL keep Settings separate from Paper. Until approval, it SHALL show only enrollment and accept a pasted printer enrollment link or its full code. A printer link SHALL start enrollment automatically. An approved browser SHALL open Paper. The owner workflow SHALL NOT expose manual credential entry, public-key export, or bench diagnostics.

#### Scenario: Edit sender setup

- **WHEN** a fresh browser opens the hosted sender without an enrollment link
- **THEN** the enrollment page tells the owner where to get a link or code and keeps Paper hidden until approval

### Requirement: Paper toolbar

The toolbar SHALL place Text and Image on the left and Undo, Redo, and Send on the right on desktop and narrow screens. The workspace SHALL show selected recipients as chips on narrow screens only. Paper SHALL NOT have a footer or a monochrome and recipient-count summary.

#### Scenario: Open Paper

- **WHEN** a person opens Paper
- **THEN** the composition and send actions share one toolbar, and recipient chips appear only at narrow widths

### Requirement: Show printer presence in People

The sender SHALL show a right-aligned, vertically centered status dot on every member row in People, including the enrolled member. Each dot SHALL expose an accessible Online, Offline, or Unknown label. Presence SHALL NOT gate sending or imply print readiness.

#### Scenario: Refresh a saved state

- **WHEN** People opens or the browser loses its presence connection
- **THEN** the sender SHALL display the last known state only during a bounded refresh window and SHALL show Unknown afterward unless fresh presence arrives

#### Scenario: No saved state

- **WHEN** neither a saved nor current state is available for a member
- **THEN** the sender SHALL show Unknown

### Requirement: Stop showing expired Online

The sender SHALL show Online only while an unexpired Online publication establishes it. It SHALL NOT extend the lifetime when replaying a retained publication or restoring cached state. An Online publication without a known expiry SHALL NOT establish Online. An explicit Offline publication SHALL establish Offline under the existing presence refresh rules.

#### Scenario: An open People view stops receiving renewals

- **WHEN** a member's Online publication expires and the browser has not received a replacement publication
- **THEN** the badge SHALL change to Unknown without requiring the user to reopen People

#### Scenario: The broker sends Offline before Online expires

- **WHEN** the sender receives Offline for a member shown as Online
- **THEN** the badge SHALL change to Offline without waiting for Online to expire

### Requirement: Show a loading state during browser startup

The sender SHALL show a loading state beneath the header while it restores a saved enrollment and checks approval. It SHALL NOT show the enrollment form during that check. If the check fails because approval could not be verified, the sender SHALL offer a retry without asking the member to enroll again.

#### Scenario: An approved browser reloads

- **WHEN** a browser with a saved enrollment reloads and the approval check is pending
- **THEN** the sender SHALL show the loading state and keep enrollment hidden, then open the approved workspace when the check succeeds

### Requirement: Show the owner's display name in People

For an admitted member, the sender SHALL use that member's printer-published display name in People when available and SHALL otherwise use the administrator's directory name. A display-name record for an ID outside the directory SHALL NOT add a member. Changing the display name SHALL NOT change the recipient identity.

#### Scenario: An admitted member sets up a printer

- **WHEN** the sender receives an admitted member's display name
- **THEN** People shows the owner's chosen name without changing the existing row's recipient identity or requiring that owner to enroll a browser
