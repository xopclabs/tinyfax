# Roadmap

The milestones below describe what to deliver and how to verify it. Use OpenSpec to define the requirements and implementation tasks for each change. The [product contract](product.md) defines the scope, and the [design register](unresolved.md) tracks decisions that are still open.

## 1. Choose the managed MQTT broker

1. [x] **Shortlist providers and plans.** Compare browser WSS, device TLS, topic permissions, retained records, offline queues, payload limits, and cost.
2. [ ] **Test the finalists with generic clients.** Verify browser and device connections, queued delivery after reconnect, and that a restricted browser credential cannot read another member's inbox or write authoritative key records.
3. [ ] **Select the provider and plan.** Record verified behavior, plan limits, and any unverified guarantees before building either tinyfax MQTT client.

## 2. Send real messages without paper

1. [x] **Build the browser-to-ESP32 test path.** Send a fixed payload through the selected broker. Verify online and offline delivery and distinguish broker acknowledgment from device receipt.
2. [x] **Build secure job acceptance.** Define topic permissions, the member and key directory, and the signed, encrypted job format. Provision test identities by hand. Verify that the receiver rejects invalid and unauthorized jobs and does not accept a duplicate after reboot.
3. [x] **Refine the browser workspace.** Compare the current UI with the prototype and fix layout and interaction differences on desktop and narrow screens. Review recipient selection, composition, raster preview, and send feedback without a printer attached.
4. [x] **Display accepted jobs on a PC.** Build test firmware and a PC CLI or app that replace only printing. Keep the browser, MQTT broker, and secure job path unchanged. The ESP32 verifies the signature and decrypts with its device-held key. It sends the accepted raster over USB serial for the PC to display. The PC does not need the device's private key.
5. [ ] **Deploy the sender and test messaging without a printer.** Send text and image jobs to a remote ESP32 with the sender's ESP32 off. Verify that the PC displays the expected raster and that the browser distinguishes broker acknowledgment from device receipt.

6. [ ] **Show printer presence and confirm sending.** Show each member's MQTT presence in People. Confirm broker acceptance in the Send button without implying the job printed. Keep the draft if sending fails.

## 3. Make the appliance work with the P21

Start after the browser UI review and paper-free messaging demo are complete, and once the breakout boards are soldered.

1. [x] **Add development OTA over MQTT.** Send a firmware binary to one printer without publishing a GitHub release. Limit access to development firmware and credentials. Validate the image before activation and retain boot confirmation and rollback. Production updates still pull from GitHub Releases.
2. [ ] **Rewrite the P21 integration for ESP32.** Connect the job receiver to a driver that consumes validated raster data. Verify physical output, paper-free keepalive, and USB reconnection.
3. [ ] **Handle interrupted prints.** Test printer unavailability, USB disconnect during a job, and reboot around USB submission. Define what happens when the device cannot tell whether a job printed. Keep routine messaging tests paper-free.
4. [ ] **Validate the permanent assembly.** Check power and charging behavior, enclosure fit, and recovery after power cycling. Verify that the owner can reliably reach local setup and that boot and idle operation use no paper.

## 4. Prepare and run the two-household pilot

The first three steps can start after milestone 2 without the breakout boards. Complete the final checks on assembled units.

1. [ ] **Make membership and browser setup repeatable.** Give the administrator a provisioning workflow that adds members without redeploying clients. Let owners enroll, replace, and revoke browsers through their printer, even after losing all browser data.
2. [ ] **Make local recovery usable.** Provide authenticated local setup and a recovery AP. Verify that owners can change Wi-Fi, block senders, and diagnose connectivity without administrator help.
3. [x] **Make firmware updates safe.** Verify administrator-requested OTA and rollback on Carol. Use verified HTTPS and the configured GitHub release repository. Preserve printer identity and setup.
4. [ ] **Move the sender from GitHub Pages to the VPS.** Serve the static sender over HTTPS and keep print traffic on the managed MQTT broker. Plan the origin change so existing enrolled browsers can regain access and printers issue enrollment links for the new URL. Verify sending and enrollment before retiring Pages.
5. [ ] **Add administrator telemetry and logs.** Record boot and reset events, Wi-Fi and clock recovery, MQTT connection failures, and printer readiness and job outcomes. Verify that the administrator can diagnose a recovery failure without access to the printer. Restrict access and exclude credentials and message content.
6. [ ] **Hand off two units.** Have both households send text and images with their own printers off. Exercise offline recipient delivery within broker limits, and have owners try browser and Wi-Fi recovery without developer help.
