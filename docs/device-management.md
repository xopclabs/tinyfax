# Local device management and recovery


## Access paths

Every ESP32 exposes a local configuration interface. On the home network, the ESP32 advertises its setup hotspot name with `.local` appended, such as `tinyfax-12345678.local`. The name comes from the printer identity, not the owner's display name. mDNS does not require custom router DNS or a static DHCP reservation, but some clients and guest Wi-Fi networks do not resolve it. The independent fallback is a password-protected ESP32 SoftAP, with a known private setup address such as `192.168.4.1`.

The printers share a setup hotspot password supplied by the administrator. The hotspot provides full Settings access without a PIN. The owner chooses the Settings PIN on first setup and can replace it from the hotspot. Home-network Settings requires that PIN. The hotspot password is separate from MQTT credentials. First-run Settings asks for the owner's display name before home Wi-Fi and the PIN. The printer saves the name and publishes it for the People list when it connects to MQTT.

## AP lifecycle

The member firmware uses this lifecycle:

```text
On ESP32 boot:
    start setup AP
    attempt saved Wi-Fi connection (STA)

Configured printer with working Wi-Fi:
    allow one minute to join setup AP
    if a client joins in time, allow a bounded setup session
    otherwise stop setup AP

Saved Wi-Fi absent or connection repeatedly fails:
    keep setup AP enabled for Wi-Fi recovery
    continue bounded Wi-Fi retry logic

Wi-Fi connected, MQTT unavailable:
    local management remains accessible over LAN/AP
```

The join deadline is measured at Wi-Fi association, not when the Settings page loads. A joined setup session ends after ten minutes. A device without working home Wi-Fi keeps the hotspot available for recovery.

Entering AP recovery does not reset identity or erase saved Wi-Fi credentials. Settings commits the new Wi-Fi credentials before trying to connect. It does not restore the previous credentials if the new connection fails. The setup hotspot provides recovery.

## Management surface

The local interface covers:

| Control | Behavior |
| --- | --- |
| Wi-Fi | View connection status, select/change SSID and password, recover after router changes |
| New browser | Open a window for one new browser and show the hosted enrollment link (see [enrollment](enrollment.md)) |
| Browsers | List approved signing-key identities and revoke them |
| Browser recovery | Enroll a replacement browser even when all prior browser data is lost |

Sender blocklists and a general USB diagnostics panel are not implemented.

On an eligible boot, the P21 build prints one setup sheet when the printer becomes ready. Scan the Wi-Fi QR to join the printer hotspot, then scan the Settings QR to open the setup page. The sheet includes the SSID, hotspot password, and local Settings URL as text. It contains no broker or browser enrollment credentials. Once the printer first connects to home Wi-Fi, later boots do not print the sheet, even if Wi-Fi is down or no browser has enrolled. The USB preview build emits the QR codes over serial instead of using paper.

## Power-cycle recovery

This boot-time recovery mechanism depends on the ESP32 actually restarting when the owner cycles appliance power. The finished electrical wiring is not yet settled. If the ESP32 is fed from an unswitched battery line, the P21 power switch or unplugging USB may leave the ESP32 running. That would remove power cycling as a reliable recovery trigger. The final power implementation must preserve a predictable local recovery path without drilling the enclosure.

## Remote maintenance boundary

An administrator can request an [exact firmware release](firmware-and-storage.md) or reset setup on a connected printer. There is no general remote reboot or hotspot-enable command.

[`tools/settings-reset.cjs`](../tools/settings-reset.cjs) takes the topic prefix and stable member ID. It reads a JSON object with `reset_admin`, a scoped broker credential, from standard input. The command needs no confirmation at the printer. It revokes browser approvals and clears the display name, saved Wi-Fi, PIN, and setup progress. It preserves member identity, MQTT credentials, and the device encryption key.

The `resetting` reply means the printer committed to clearing settings before reboot. It does not confirm that the hotspot or setup sheet works. A timeout means the outcome is unknown. A printer that is already offline cannot accept a reset. After a successful reset, an owner must join the printer hotspot to reconnect it to home Wi-Fi.
