## MODIFIED Requirements

### Requirement: Local setup and recovery

The ESP32 SHALL offer printer Settings on its boot hotspot protected by the shared Wi-Fi password. A configured ESP32 SHALL allow one minute to join and a bounded session for clients that join in time. An unconfigured ESP32 SHALL keep its setup hotspot available through the onboarding handoff, including after joining home Wi-Fi. Hotspot Settings SHALL NOT require a PIN. Home-network Settings SHALL require the owner PIN. PIN recovery SHALL preserve device identity, keys, and approvals.

#### Scenario: First setup on the hotspot

- **WHEN** an owner opens Settings on the hotspot of an unconfigured printer
- **THEN** the owner enters their display name, connects the printer to home Wi-Fi, chooses a single Settings PIN, and sees the enrollment link and code in that order

#### Scenario: Resume after leaving the hotspot

- **WHEN** the phone drops the hotspot and the owner rejoins and opens Settings
- **THEN** onboarding resumes at the first unfinished step without asking for already-saved details

#### Scenario: Use the same Tinyfax interface locally

- **WHEN** the owner opens the printer on its hotspot or home network
- **THEN** the ESP32 serves printer Settings using the Tinyfax layout and styles. Browser enrollment, composition, and sending use the hosted sender

#### Scenario: Join from the setup QR

- **WHEN** a USB preview listener connects to a provisioned printer that is waiting for initial Wi-Fi setup
- **THEN** the printer emits a setup card over USB, separate from job previews, with a Wi-Fi join QR, the SSID and password as text, and a second QR with the local Settings address and its readable URL. The card contains no enrollment or broker credential and uses no paper

#### Scenario: Recover a forgotten PIN

- **WHEN** the owner reboots a configured printer, joins its hotspot in time, and replaces the PIN
- **THEN** the new PIN grants Settings access on the home network and enrollment and device identity remain intact

## ADDED Requirements

### Requirement: Print the first-run setup sheet

On each boot before its first successful home Wi-Fi connection, a provisioned P21 build SHALL print one setup sheet when the P21 can accept it. The sheet SHALL contain separately labeled Wi-Fi join and local Settings QR codes plus the SSID, hotspot password, and local Settings URL in readable text. It SHALL NOT include broker or enrollment credentials.

#### Scenario: Home Wi-Fi setup succeeds before browser enrollment

- **WHEN** a printer has connected to home Wi-Fi successfully at least once
- **THEN** it SHALL NOT print the setup sheet on a later boot, even if Wi-Fi is down or no browser has enrolled

#### Scenario: Incorrect Wi-Fi password

- **WHEN** a provisioned printer reboots after saving Wi-Fi credentials that have never connected successfully
- **THEN** it prints the setup sheet again when the P21 is ready

### Requirement: Publish the owner display name

The printer SHALL save the owner's display name locally and publish it when management MQTT is available, even before first browser enrollment. Only a member's printer credential SHALL be able to publish that member's display name. Changing that name record SHALL NOT create or modify directory membership or permanent identity.

#### Scenario: Open Settings again after saving the name

- **WHEN** the owner leaves setup after saving their name and later resumes
- **THEN** the printer remembers the name and continues with the next unfinished step
