# Browser sender delta

## ADDED Requirements

### Requirement: Show printer presence in People

The sender SHALL show a right-aligned, vertically centered status dot on every member row in People, including the enrolled member. Each dot SHALL expose an accessible Online, Offline, or Unknown label. Presence SHALL NOT gate sending or imply print readiness.

#### Scenario: Refresh a saved state

- **WHEN** People opens or the browser loses its presence connection
- **THEN** the sender SHALL display the last known state only during a bounded refresh window and SHALL show Unknown afterward unless fresh presence arrives

#### Scenario: No saved state

- **WHEN** neither a saved nor current state is available for a member
- **THEN** the sender SHALL show Unknown

### Requirement: Show a loading state during browser startup

The sender SHALL show a loading state beneath the header while it restores a saved enrollment and checks approval. It SHALL NOT show the enrollment form during that check. If the check fails because approval could not be verified, the sender SHALL offer a retry without asking the member to enroll again.

#### Scenario: An approved browser reloads

- **WHEN** a browser with a saved enrollment reloads and the approval check is pending
- **THEN** the sender SHALL show the loading state and keep enrollment hidden, then open the approved workspace when the check succeeds

## MODIFIED Requirements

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
