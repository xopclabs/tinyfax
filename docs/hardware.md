# PeriPage P21 and ESP32-S3 integration

The breadboard prototype printed to the P21 over USB from an ESP32-S3. On Carol, temporary OTA diagnostics printed a checkerboard and a monochrome photo. A separate diagnostic sent paper-free battery queries about once a second and reported USB write status to MQTT. The owner reported the printer stayed awake for a few hours. The diagnostic did not validate printer replies, and it is not the checked-in P21 driver. Browser-to-paper delivery and permanent assembly remain unverified.

## Assembly model

A low-cost ESP32-S3 SuperMini-class board sits inside a PeriPage P21 and acts as the printer's Wi-Fi/network and USB controller. The P21 remains the physical printer. A custom replacement printer PCB, new display, rotary encoder and additional user buttons are outside the appliance hardware baseline.

The control path uses the P21's USB interface, not Bluetooth. The P21 USB command implementation and USB keepalive are independent responsibilities: printing sends bitmap/print commands, while keepalive prevents unwanted P21 sleep between messages. The exact keepalive period and P21 protocol bytes belong in the tested driver source when that source is placed in the repository.

The known useful printer PCB signals are ground, a regulated 3.3 V point, and USB D- and D+. The ESP32-S3 is intended to interface through the native USB hardware, but final connector orientation, electrical protection and wiring details need confirmation against the tested breadboard assembly. The proposed male USB-C breakout is a physical integration aid, not a network component.

## Power boundary

The appliance is expected to remain plugged in. That does not establish whether USB power runs the printer load directly or merely charges its 18650 cell. The printer's charger IC and power-path topology remain unverified. The regulated 3.3 V test point has been found, but its spare current capacity, startup behavior and behavior during printing are not established here.

The ESP32 must not be tied directly to a raw Li-ion cell rail without a suitable supply design. Cheap SuperMini boards differ in whether they expose battery pads, regulators or charging circuitry; the actual board needs inspection. Two unrelated battery chargers connected to one cell should not be assumed safe. When selecting an internal supply, account for ESP32 current bursts, print-head current spikes, ground return, USB backfeeding and brownouts.

The intended recovery behavior requires a way for the user to cause an ESP32 boot or otherwise activate the local setup AP. Powering the ESP32 from an always-live battery node could make the printer's original power switch ineffective as a recovery trigger. See [device management](device-management.md).

### Charging observations (2026-11-30)

- Carol's ESP32 takes power from a printer 3.3 V tap. The internal male USB-C breakout carries D+, D−, and ground. With the breakout disconnected, a laptop detected the powered-on printer and the printer showed red while off and connected. With the breakout connected to the ESP32, the laptop no longer detected the printer. Do not repeat that combination: the laptop and ESP32 USB host share the same data pair. Missing enumeration does not establish whether the battery charges.
- An unmodified P21 also showed no charging light while off on the wall charger or power bank. The source checks included USB-A to USB-C and USB-C to USB-C. The unmodified printer showed green when turned on while connected to the power bank, and red when off and connected to the laptop. The manual lists steady green for normal operation or full charge, steady red for charging, no paper, or overheating, and flashing red for low battery.
- The battery measured about 4.2 V at the end of the checks. No test yet established net charging on the wall charger or power bank, or whether the ESP32 receives power with the printer off.

Next check: let the unmodified printer's battery run down through normal use. With the printer off, measure battery voltage, plug it into the intended wall charger for 30 minutes, then unplug it and measure again after five minutes. A clear rise shows the battery gained charge. If the result is unclear, repeat on the laptop from a similar starting voltage. Check the power bank and the installed ESP32 separately only if needed. Charging verification does not block software development, but the assembled printer is not yet verified for unattended plugged-in use.

## Printer-driver boundary

The USB printer driver receives already validated raster jobs or row/chunk streams from the device application. It should not need MQTT topics, browser signing keys or network member information. The protocol transport and print job conventions are described in [print jobs](print-jobs.md).

The candidate raster width is 384 pixels. Verify the width and bit packing against the working P21 USB implementation. Long prints, USB disconnect/reconnect behavior, sleep/wake reliability and peak current are empirical device properties, not claims in this reference.
