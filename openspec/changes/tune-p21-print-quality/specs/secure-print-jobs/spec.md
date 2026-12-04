# Spec Delta

## ADDED Requirements

### Requirement: Authenticate P21 print density

New-format jobs SHALL authenticate the requested print density. The sender SHALL request density 4 for text-only drafts and density 0 for drafts containing an image. The P21 receiver SHALL apply one density per job and SHALL treat legacy jobs as density 0.

#### Scenario: Print at the selected density

- **WHEN** a P21 receiver prints a valid new-format job
- **THEN** it applies the authenticated density before submitting the raster as one print

#### Scenario: Reject invalid density

- **WHEN** a job contains an unsupported density or its authenticated density has been altered
- **THEN** the receiver rejects the job without printing it

#### Scenario: Roll out receiver firmware first

- **WHEN** new-format sending has not been enabled
- **THEN** the sender emits legacy jobs for both old and updated printers
