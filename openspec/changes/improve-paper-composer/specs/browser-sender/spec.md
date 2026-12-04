# Spec Delta

## ADDED Requirements

### Requirement: Edit text directly on Paper

Paper SHALL let users type in the text box on Paper without a separate content field in the inspector. The inspector SHALL retain formatting controls. Moving and resizing SHALL remain possible without placing the text caret.

#### Scenario: Write and revise on Paper

- **WHEN** a person chooses Text or clicks or taps the body of an existing text box
- **THEN** Paper places the caret in that box and accepts text at that location
- **AND** the updated text appears in the print preview when editing ends

### Requirement: Adjust image tone on Paper

Each image SHALL have an independent dithering toggle and tone adjustment. Dithering SHALL be on for new images. These controls SHALL update the monochrome preview and SHALL support undo and redo.

#### Scenario: Adjust one of two images

- **WHEN** a person toggles dithering or adjusts the tone of one image
- **THEN** the preview and outgoing raster reflect that edit without applying the settings to other elements

### Requirement: Find printer enrollment from sender Settings

Sender Settings SHALL give an approved member browser a link to its own printer's local Settings and setup hotspot guidance if the link does not work. The sender SHALL NOT open an enrollment window itself or transfer credentials in the link.

#### Scenario: Enroll another browser

- **WHEN** an approved member chooses Enroll new browser from sender Settings on the printer's home network
- **THEN** the browser opens the member's local printer Settings, where the member can authenticate and start enrollment
- **AND** the current browser remains enrolled
