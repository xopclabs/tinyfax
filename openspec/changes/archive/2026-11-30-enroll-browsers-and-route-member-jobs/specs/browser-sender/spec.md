# Spec Delta

## MODIFIED Requirements

### Requirement: Restore a manually provisioned sender

The sender SHALL restore the enrolled member identity, scoped broker credential and its own non-extractable signing key from the same browser profile. It SHALL update People as eligible directory records change.

#### Scenario: Return to the sender

- **WHEN** an enrolled browser reopens the page
- **THEN** it can select an eligible recipient and send without entering the credential again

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

The sender SHALL send without a confirmation dialog. It SHALL encrypt the same raster separately for each selected recipient and report only publications it could not confirm, without implying device receipt or printing. It SHALL preserve the draft on an unconfirmed send and SHALL NOT offer a dedicated retry action.

#### Scenario: Partial broker acknowledgment

- **WHEN** the broker acknowledges one recipient's publication but the sender cannot confirm another's
- **THEN** the sender identifies the unconfirmed recipient, shows no acknowledgment banner, and preserves the draft

### Requirement: Separate sender Settings

The hosted sender SHALL keep Settings separate from Paper. Until approval, it SHALL show only enrollment and accept a pasted printer enrollment link or its full code. A printer link SHALL start enrollment automatically. An approved browser SHALL open Paper. The owner workflow SHALL NOT expose manual credentials, key export, or bench diagnostics.

#### Scenario: Edit sender setup

- **WHEN** a fresh browser opens the hosted sender without an enrollment link
- **THEN** the enrollment page tells the owner where to get a link or code and keeps Paper hidden until approval
