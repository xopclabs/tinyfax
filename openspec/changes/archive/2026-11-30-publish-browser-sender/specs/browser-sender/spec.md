# Spec Delta

## ADDED Requirements

### Requirement: Load the hosted sender without an application server

The sender SHALL run from a static HTTPS origin at its deployed project path. The artifact SHALL contain all scripts and styles required to open the sender and connect to MQTT. The artifact SHALL NOT contain credentials or local device configuration.

#### Scenario: Open a deployed project page

- **WHEN** a fresh browser opens the published sender URL
- **THEN** it loads the sender and its MQTT client without contacting a Tinyfax application server

## MODIFIED Requirements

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

### Requirement: Separate sender Settings

The hosted sender SHALL keep Settings separate from Paper. Until approval, it SHALL show only enrollment and accept a pasted printer enrollment link or its full code. A printer link SHALL start enrollment automatically. An approved browser SHALL open Paper. The owner workflow SHALL NOT expose manual credential entry, public-key export, or bench diagnostics.

#### Scenario: Edit sender setup

- **WHEN** a fresh browser opens the hosted sender without an enrollment link
- **THEN** the enrollment page tells the owner where to get a link or code and keeps Paper hidden until approval
