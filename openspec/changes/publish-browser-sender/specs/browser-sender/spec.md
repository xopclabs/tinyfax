# Spec Delta

## ADDED Requirements

### Requirement: Load the hosted sender without an application server

The sender SHALL run from a static HTTPS origin at its deployed project path. The artifact SHALL contain all scripts and styles required to open the sender and connect to MQTT. The artifact SHALL NOT contain credentials or local device configuration.

#### Scenario: Open a deployed project page

- **WHEN** a fresh browser opens the published sender URL
- **THEN** it loads the sender and its MQTT client without contacting a Tinyfax application server

## MODIFIED Requirements

### Requirement: Choose recipients in People

The sender SHALL show eligible directory members. It SHALL omit printer status and print counts when it has no real data. Selection SHALL use row highlights without checkmarks. Desktop SHALL show People beside Paper and allow independent toggles. Narrow screens SHALL open Paper on a tap or start multi-selection on a long press, with a separate action to open Paper for the selection. The sender SHALL NOT offer Select All or broadcast.

#### Scenario: Choose multiple recipients on a narrow screen

- **WHEN** a person long-presses a member, taps a second member, and opens Paper for the selection
- **THEN** Paper shows both recipients as the send targets

#### Scenario: Choose one recipient on a narrow screen

- **WHEN** a person taps a member outside multi-selection mode
- **THEN** Paper opens with only that member selected and offers a way back to People

#### Scenario: Inspect printer information

- **WHEN** People opens without live readiness or print-count data
- **THEN** the sender shows neither status icons nor counts for that data

### Requirement: Separate sender Settings

The hosted sender SHALL keep Settings separate from Paper. The hosted sender SHALL show only enrollment until the browser is approved. A fresh visit SHALL accept a pasted printer enrollment link or its full code. A printer link SHALL start enrollment automatically. An approved browser SHALL open Paper. The hosted sender SHALL NOT show manual credential entry, public-key export, or bench diagnostics in the owner workflow.

#### Scenario: Edit sender setup

- **WHEN** a fresh browser opens Settings on the hosted sender without an enrollment link
- **THEN** the enrollment page tells the owner where to get a link or code and keeps Paper hidden until approval
