# tinyfax

Tinyfax connects members' browsers to recipients' printers.

## Language

**Test message**:
A diagnostic payload used to verify delivery to a recipient's device without printing.
_Avoid_: Print job

**Printer presence**:
Whether a member's printer is connected to the MQTT broker. It does not indicate whether the printer is ready to produce paper output.

**Broker acknowledgment**:
Confirmation that the broker accepted a publication. It does not confirm device receipt or paper output.

**Device receipt**:
The recipient's ESP32 received the message. This does not mean it accepted a print job or produced paper output.
_Avoid_: Broker acknowledgment, print confirmation

**Job acceptance**:
The recipient's ESP32 has validated a print job and recorded its identity for duplicate detection. It does not confirm paper output.
_Avoid_: Device receipt, print confirmation

**USB submission**:
The ESP32's transfer of a print job to the attached P21. A completed submission does not confirm paper output.
_Avoid_: Print confirmation

**Firmware update request**:
An administrator's instruction for one printer to install an exact published release tag.
_Avoid_: Check for updates

**Development firmware upload**:
An interactive transfer of one exact firmware binary to one printer without publishing a release.

**Firmware update outcome**:
The printer's report of what happened to a firmware update request and which release is running. A broker acknowledgment does not establish the outcome.
