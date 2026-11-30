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

## Printer-driver boundary

The USB printer driver receives already validated raster jobs or row/chunk streams from the device application. It should not need MQTT topics, browser signing keys or network member information. The protocol transport and print job conventions are described in [print jobs](print-jobs.md).

The candidate raster width is 384 pixels. Verify the width and bit packing against the working P21 USB implementation. Long prints, USB disconnect/reconnect behavior, sleep/wake reliability and peak current are empirical device properties, not claims in this reference.
