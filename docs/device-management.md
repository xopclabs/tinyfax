# Local device management and recovery


## Access paths

Every ESP32 exposes a local configuration interface. On the home network, the ESP32 advertises its setup hotspot name with `.local` appended, such as `tinyfax-12345678.local`. The name comes from the printer identity, not the owner's display name. mDNS does not require custom router DNS or a static DHCP reservation, but some clients and guest Wi-Fi networks do not resolve it. The independent fallback is a password-protected ESP32 SoftAP, with a known private setup address such as `192.168.4.1`.

The printers share a setup hotspot password supplied by the administrator. The hotspot provides full Settings access without a PIN. The owner chooses the Settings PIN on first setup and can replace it from the hotspot. Home-network Settings requires that PIN. The hotspot password is separate from MQTT credentials.

## AP lifecycle

The desired lifecycle is:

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

Entering AP recovery does not reset identity or erase saved Wi-Fi credentials. A new SSID/password should be tested before discarding a working configuration. If the home network changes completely, the AP still provides access.

## Management surface

The local interface covers:

| Control | Behavior |
| --- | --- |
| Wi-Fi | View connection status, select/change SSID and password, recover after router changes |
| New browser | Open a window for one new browser and show the hosted enrollment link (see [enrollment](enrollment.md)) |
| Browsers | List approved signing-key identities and revoke them |
| Browser recovery | Enroll a replacement browser even when all prior browser data is lost |
| Incoming policy | Maintain an owner-controlled blocklist of senders |
| Diagnostics | Show network, MQTT and USB printer state, with optional test print |
| Device operations | Restart and request a firmware update check, subject to authorization |

Blocklisting is decided by the recipient printer. A properly signed message from a blocked member is not printed. The sender's broker credentials do not override this local decision. Whether the sender receives a rejection receipt is an application-level policy not yet specified.

A printer may print a hotspot join QR during initial configuration. Normal boots should not waste paper. Keep the browser credential handoff on the Settings page rather than on a printout.

## Power-cycle recovery

This boot-time recovery mechanism depends on the ESP32 actually restarting when the owner cycles appliance power. The finished electrical wiring is not yet settled. If the ESP32 is fed from an unswitched battery line, the P21 power switch or unplugging USB may leave the ESP32 running. That would remove power cycling as a reliable recovery trigger. The final power implementation must preserve a predictable local recovery path without drilling the enclosure.

## Remote maintenance boundary

The administrator may send scoped MQTT commands to request diagnostics, reboot, update checks or temporary AP enabling while the device is online. These controls cannot repair a device that lacks Wi-Fi or broker connectivity. They must not erase permanent MQTT credentials or the printer's decryption key. A destructive factory reset is not an everyday user operation; see [flash and OTA](firmware-and-storage.md).
