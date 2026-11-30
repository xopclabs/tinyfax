# firmware-updates Specification

## Purpose
The administrator can update a printer without USB access. The printer preserves identity and setup and returns to the previous app if the new app cannot confirm startup.

## Requirements

### Requirement: Request a firmware update for one printer

Only the administrator SHALL be able to publish a firmware update request. A retained request SHALL name one printer, a unique request ID, and one exact GitHub release tag. Each printer SHALL read only its own request. The printer SHALL accept older tags and treat its running tag as already installed.

#### Scenario: Request an update while the printer is offline

- **WHEN** the administrator leaves a request retained while the printer is offline and publishes a newer release before it reconnects
- **THEN** the printer requests the binary for the tag in the retained request, not the latest release

#### Scenario: Unauthorized access

- **WHEN** a browser or printer credential attempts to publish an update request
- **THEN** the broker denies publication

### Requirement: Install firmware from the configured release source

The printer SHALL fetch the requested binary from the configured GitHub repository over verified HTTPS, including asset redirects. It SHALL NOT accept a download URL from MQTT. It SHALL validate the image and target before activating the inactive app slot. No separate release signature is required.

#### Scenario: Temporary download failure

- **WHEN** a transport failure interrupts the download
- **THEN** the printer keeps running the current firmware and retries with backoff

#### Scenario: Missing or invalid asset

- **WHEN** the requested firmware asset is missing, invalid, or incompatible with the target
- **THEN** the printer reports failure, keeps its current firmware, and does not retry that request

#### Scenario: Change the retained request during an update

- **WHEN** the administrator clears or replaces the retained request after the printer accepts it
- **THEN** the printer finishes the accepted request without cancellation and considers only the current retained request afterward

### Requirement: Confirm local startup or roll back

The candidate app SHALL confirm within a bounded startup check that identity and settings can be loaded and local recovery can start. It SHALL NOT require MQTT connectivity or a P21 for confirmation. A failed or unconfirmed boot SHALL roll back to the previous app. Migration and updates SHALL preserve identity, Wi-Fi, Printer PIN, and browser approvals.

#### Scenario: Start with the broker unavailable

- **WHEN** the candidate loads identity and settings and starts local recovery but the broker is unavailable
- **THEN** the printer keeps the candidate and reports its outcome when MQTT becomes available

#### Scenario: Candidate fails startup

- **WHEN** the candidate fails startup and the printer returns to the previous firmware
- **THEN** it reports rollback and does not reinstall from the same retained request ID
- **AND** a new request ID can request the same tag again

### Requirement: Report the firmware update outcome

The printer SHALL publish its running version and the outcome of its most recent request, including its request ID, to its own retained status topic. Outcomes SHALL distinguish confirmed installation, already running, failure, and rollback. Only the corresponding device credential SHALL write that status, and the administrator SHALL be able to read it. The printer SHALL publish a confirmed installation only after it has marked the new boot valid.

#### Scenario: Read an outcome after reconnecting

- **WHEN** the administrator connects after an update or rollback has finished and the printer has published its outcome
- **THEN** the administrator can read the retained result with the request ID and actual running release
