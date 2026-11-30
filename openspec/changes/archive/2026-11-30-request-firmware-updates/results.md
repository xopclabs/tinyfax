# Firmware update verification

## USB migration preparation

Carol's ESP32-S3 reported 4 MiB of flash over USB. The partition table read at `0x8000` showed NVS at `0x9000` with size `0x6000`, PHY data at `0xf000` with size `0x1000`, and the factory app at `0x10000` with size `0x177000`.

The full flash read stopped during transfer. Esptool verified the existing bootloader, partition table, and 1,117,536-byte app against local build artifacts by digest. The verified files were copied to a private recovery directory outside the repository. They do not include NVS and can be written back without a full erase. A separate read of the 24,576-byte NVS region completed and was stored privately outside the repository.

A clean ESP-IDF 5.5.4 build enabled bootloader rollback and used the custom partition table. Each app slot has `0x1f0000` bytes. The 1,117,536-byte app left 45% free in each slot. The layout leaves NVS and PHY data in place.

Carol's USB migration wrote and verified the bootloader, partition table, app in `ota_0`, and initial OTA metadata. The first two USB writes stopped during the app transfer. The write completed with the serial preview process suspended. The flash operation did not erase NVS.

The active NVS entries for the member identity, saved Wi-Fi, Printer PIN, browser approvals, and enrollment markers matched before and after migration. This check compared stored records. It did not exercise Settings login, browser authorization, or OTA rollback. Alice and Bob were not connected or flashed.

## Broker permissions

Carol's existing device credential gained permission to read her firmware request and publish her firmware status. A separate scoped administrator credential can publish requests and read status. Alice's and Bob's credentials were not changed.

Four MQTT 5 clients tested Carol's topics on flespi over TLS. Only Carol's device credential received the retained request, and only the administrator received the retained status. Carol's device, Carol's browser, and Bob's device could not publish requests. The administrator, Carol's browser, and Bob's device could not publish status. The broker returned reason code 135 for each denied QoS 1 publish. Both retained probes were cleared. This test did not exercise firmware request handling.

## Running-release request

The administrator CLI published a retained request for Carol's running build, `0df5878-dirty`. The previous firmware did not publish an outcome. After flashing the request-handling build over USB, Carol reported `already_running` with the matching request ID and build version. The request was cleared. The retained status was then cleared separately, and Carol republished `already_running` after a USB-triggered reboot. The first status read timed out during reconnect; a subsequent read succeeded. That first build did not download other tags.

## Installation and rollback

Carol installed the exact GitHub test release `tinyfax-ota-test-2` and reported `installed` with the requested version after reboot. ESP-IDF's default HTTP buffer was too small for GitHub's asset redirect. The download succeeded after the buffer was increased and the base app was reflashed. The confirmed `ota_1` slot was then refreshed over USB with the corrected downloader. From that slot, Carol installed the older `tinyfax-ota-test-1` release. A missing release reported `failed` and left that version running.

Carol rejected a test asset built for ESP32 instead of ESP32-S3. The release build script now selects ESP32-S3 explicitly. A separate ESP32-S3 fixture intentionally stalled after starting the boot deadline. Carol returned to `tinyfax-ota-test-1` and reported `rolled_back`. The same retained request stayed in place for 22 seconds and the reported outcome remained unchanged. A new ID for the same tag produced a second rollback report.

A follow-up serial trace recorded one boot of the stall fixture and one boot of the previous app. There was no second reboot during 38 seconds of observation after the rollback report, with the request still retained.

Carol's Wi-Fi was stopped for 40 seconds. An exact-tag request published during that interval installed after reconnect. The candidate delayed MQTT startup for 30 seconds after local confirmation. It stayed running past the 20-second boot deadline and reported `installed` once MQTT started. When that fixture downloaded the downgrade image, it stopped Wi-Fi after writing 4,384 bytes to the inactive slot. The same request succeeded after Wi-Fi returned without a new ID.

The active NVS records for member identity, Wi-Fi, Printer PIN, browser approvals, and enrollment markers matched the pre-migration records after the OTA tests. The test releases held locally built artifacts. Their Git tags did not identify the local source snapshots. The temporary releases and assets were removed after the checks. The temporary Git tags were left in place.

## First-run handoff

Carol booted the normal firmware and advertised her setup hotspot after the reset. An NVS read verified that saved Wi-Fi, Printer PIN, browser approvals, and enrollment markers were absent. The member identity record, which includes the device key, broker credential, and hosted sender URL, matched the pre-reset record. A browser-role subscription did not receive a retained approval after it was cleared. Alice and Bob were left unchanged. A new browser enrollment after the reset was not exercised.

## Hotspot rename over OTA

An administrator queued `tinyfax-hotspot-test-1` while Carol was at first-run setup. After Carol joined Wi-Fi, her retained status reported `installed` with the matching request ID and the requested running version. A separate Wi-Fi scan saw `Tinyfax-fa54d611-test`. No USB flash was used for this update. The retained request was cleared. A second OTA request restored the previous release, `tinyfax-ota-test-1`. Carol reported `installed` with the matching request ID, and a Wi-Fi scan confirmed the original `Tinyfax-fa54d611` hotspot. The second request was also cleared.
