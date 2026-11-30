# Design

## Context

The current ESP32-S3 firmware uses one large application partition and stores identity and setup data in NVS. A/B updates require a new partition table and a rollback-enabled bootloader before the first OTA.

## Request and outcome

Use separate retained request and status topics under the existing member namespace. Scope device credentials to reading their own request and writing their own status. The administrator can write requests and read status. Browser credentials cannot do either. Use the existing broker permission tooling and verify message visibility as well as publish permissions.

The request contains an ID and an exact release tag. An ID names one request and must not be reused. Validate the tag as a single safe URL path component. Keep the accepted request in persistent state while it runs. MQTT callbacks only hand off state; the update worker owns downloading and activation. After completion, consult the broker’s current retained request rather than replaying intermediate deliveries. Clearing a request does not cancel an accepted update.

Persist the activation attempt and the expected slot before switching boot slots. Reconcile the running slot and ESP-IDF OTA state at boot so the old app can report a rollback even if the candidate never connected to MQTT. Mark the boot valid before reporting success. Reconnecting must not restart a completed request. A fresh request ID can retry a failed tag. Publish the running release and the last outcome with its request ID; an absent report is not success.

## Release and boot

Use a fixed firmware asset name in the configured GitHub repository. Put the exact release tag into the app build metadata and check it against the request. Follow GitHub asset redirects only over verified HTTPS. Stream into the inactive slot and check the target, size, and image validity before changing the boot slot. These checks are not a separate release signature. Repository release permissions are part of the trust boundary.

Retry transient transport and service failures with bounded backoff. A missing asset, unsupported target, or invalid image fails the request. Local startup confirmation requires a loadable identity and settings and initialized recovery Settings. Bound the startup check so a candidate that hangs or fails validation reboots into the previous slot. Do not wait for broker connectivity or a P21.

Rollback restores the app, not NVS. Keep the boot-attempt record readable by both slots and avoid destructive migrations in this change. Intentional downgrades are allowed; the administrator must choose a release compatible with saved data.

## USB migration

Measure Carol’s flash and check the actual partition map and image size before flashing. Keep the existing NVS region at the same offset and size; choose two aligned app slots with headroom for the integrated build. Write the bootloader, partition table, initial app and only the required OTA metadata by USB without a full erase. Capture the identity and setup checks before migration and verify them afterward. Keep a known-good USB recovery image and do not touch Alice or Bob.
