## MODIFIED Requirements

### Requirement: Persistent duplicate rejection

The receiver SHALL persist the accepted job identity before reporting acceptance and retain it until signed expiry. It SHALL support more than 32 concurrent live replay records and SHALL reject new jobs when the replay store is full without evicting live records. It SHALL wait for clock synchronization before processing jobs or reclaiming expired records. It need not persist rasters.

#### Scenario: Replay after reboot

- **WHEN** a previously accepted job is delivered again before expiry, including after restart
- **THEN** the receiver rejects the duplicate without passing it to the sink

#### Scenario: Replay store full

- **WHEN** all configured replay records are live
- **THEN** a distinct valid job is rejected until a record expires and can be reclaimed

## ADDED Requirements

### Requirement: Signed job retention window

The hosted browser SHALL sign job validity for 48 hours after issuance and set the publication expiry to match. The receiver SHALL reject jobs past their signed expiry regardless of broker delivery. The receiver SHALL reject envelopes with any other validity duration.

#### Scenario: Backlog survives a day-long outage

- **WHEN** the broker still has a job sent more than ten minutes ago and its signed expiry has not passed
- **THEN** the receiver can accept it if sender authorization and all other job checks pass

#### Scenario: Broker delivers an expired job

- **WHEN** an expired job reaches the receiver
- **THEN** the receiver rejects it without submitting it to the printer
