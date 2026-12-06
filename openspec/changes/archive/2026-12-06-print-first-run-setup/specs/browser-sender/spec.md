## ADDED Requirements

### Requirement: Show the owner's display name in People

For an admitted member, the sender SHALL use that member's printer-published display name in People when available and SHALL otherwise use the administrator's directory name. A display-name record for an ID outside the directory SHALL NOT add a member. Changing the display name SHALL NOT change the recipient identity.

#### Scenario: An admitted member sets up a printer

- **WHEN** the sender receives an admitted member's display name
- **THEN** People shows the owner's chosen name without changing the existing row's recipient identity or requiring that owner to enroll a browser
