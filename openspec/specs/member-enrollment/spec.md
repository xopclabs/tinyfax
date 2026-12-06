# member-enrollment Specification

## Purpose
Admit new Tinyfax members and let each owner enroll and revoke browsers through their own ESP32.

## Requirements

### Requirement: Provision a member

An administrator SHALL provision each member with a stable identity, device MQTT credential, and shared browser MQTT credential. The ESP32 SHALL generate and keep its encryption private key. The administrator SHALL publish membership; the ESP32 SHALL publish its public encryption key. Admission SHALL NOT require changes to existing clients or their permissions.

#### Scenario: Admit a third member

- **WHEN** the administrator provisions Carol and her device publishes its public key
- **THEN** existing browsers discover Carol and existing ESP32s can authorize jobs from her enrolled browser without a reflash or permission change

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

### Requirement: Enroll one browser per window

The ESP32 SHALL open the first five-minute enrollment window automatically when Wi-Fi and PIN setup are complete and the printer can offer the enrollment handoff. Later windows SHALL require an explicit action in authorized Settings. One newly approved key SHALL close the window. Reboot and reconnect SHALL NOT reopen it. Only the member's browser credential SHALL permit requests on the member's enrollment topic.

#### Scenario: Enroll the first browser

- **WHEN** the owner opens the Settings enrollment link or pastes its code in a fresh browser and the browser submits its generated public signing key within the window
- **THEN** the ESP32 publishes approval and the browser keeps its private signing key without manual approval or an OTP

#### Scenario: Competing requests and a lost reply

- **WHEN** two distinct keys request enrollment during one window and the first approval succeeds
- **THEN** the second key is not approved, and the approved browser can confirm its existing approval without consuming another window

#### Scenario: Retry after the window closes

- **WHEN** a pending key was not approved before the window closed
- **THEN** the browser retains the key and can retry after the owner reopens enrollment without transferring the MQTT credential again

### Requirement: Manage browser approvals

Authorized Settings SHALL show enrolled browsers and allow the owner to revoke an individual signing key. Only the member's device SHALL publish that member's authoritative approval record. Revocation SHALL remove signing authority without replacing the printer's identity or claiming to revoke the shared MQTT credential.

#### Scenario: Revoke an enrolled browser

- **WHEN** the owner revokes one of two enrolled keys in Settings
- **THEN** the authoritative record omits that key and preserves the other approval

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
