## ADDED Requirements

### Requirement: Stop showing expired Online

The sender SHALL show Online only while an unexpired Online publication establishes it. It SHALL NOT extend the lifetime when replaying a retained publication or restoring cached state. An Online publication without a known expiry SHALL NOT establish Online. An explicit Offline publication SHALL establish Offline under the existing presence refresh rules.

#### Scenario: An open People view stops receiving renewals

- **WHEN** a member's Online publication expires and the browser has not received a replacement publication
- **THEN** the badge SHALL change to Unknown without requiring the user to reopen People

#### Scenario: The broker sends Offline before Online expires

- **WHEN** the sender receives Offline for a member shown as Online
- **THEN** the badge SHALL change to Offline without waiting for Online to expire
