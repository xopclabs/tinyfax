# usb-job-preview Specification

## Purpose
Show secure job processing on a PC and display the accepted print raster without a printer attached.

## Requirements

### Requirement: Report job progress

Demo firmware SHALL report encrypted job receipt, successful signature verification, decryption, raster validation, and job acceptance as the stages occur. The listener SHALL report the failed stage for a rejected job and keep listening. No stage SHALL require manual confirmation.

#### Scenario: Reject an invalid signature

- **WHEN** the receiver rejects a job at signature verification
- **THEN** the listener reports the signature failure and does not display an image or report any later stage as successful

### Requirement: Display an accepted raster

Demo firmware SHALL send raster bytes only after job acceptance. The PC SHALL check transfer completeness, dimensions, and hash before writing a temporary PNG and displaying it inline in a compatible terminal. The PC SHALL NOT require broker credentials or a device private key.

#### Scenario: Display the accepted image

- **WHEN** the listener receives a complete accepted raster with a matching hash and valid dimensions
- **THEN** the temporary PNG contains the same black-and-white pixels and the listener attempts to display it inline

#### Scenario: Inline display is unavailable

- **WHEN** the terminal cannot display the image inline
- **THEN** the listener reports the PNG path and continues listening

### Requirement: Follow one USB device

The listener SHALL auto-select a single supported board and require a choice if several are present. It SHALL reconnect only to the selected USB identity, discard incomplete transfers, ignore ordinary console logs, and remove temporary files on normal exit. The firmware SHALL NOT retain or replay a job for display after reconnect.

#### Scenario: Disconnect during transfer

- **WHEN** the board disconnects before a complete raster arrives
- **THEN** no partial image opens and the listener waits for the same board to return before accepting new transfers
