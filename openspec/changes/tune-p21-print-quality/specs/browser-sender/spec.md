# Spec Delta

## ADDED Requirements

### Requirement: Default text and photo processing

Paper SHALL default new text to DejaVu Sans at 18 pt. For images, Paper SHALL apply sharpening after the tone curve and before monochrome conversion. Sharpening SHALL NOT affect text.

#### Scenario: Preview and send a mixed draft

- **WHEN** a person inserts text and a photo using the defaults
- **THEN** the preview and outgoing raster use the default font and sharpen the photo only
