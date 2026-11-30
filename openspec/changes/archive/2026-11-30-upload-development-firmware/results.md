# Development firmware upload verification

## CLI fixture and broker permissions

A loopback MQTT 5 fixture exercised the signed manifest and validated the CLI's chunk offsets and bytes. The CLI ignored a stale acknowledgment and exited unsuccessfully when the fixture dropped the connection during transfer. The fixture did not exercise flash or reboot behavior.

Four MQTT 5 clients on flespi tested Carol's non-retained upload and acknowledgment topics. The developer could send only to Carol, and Carol's credential could publish her acknowledgment. The browser and Bob's printer neither observed the probes nor published to Carol's topics. Alice and Bob's ACLs were unchanged.

## Carol bootstrap and reinstall

Carol installed the temporary bench image through the existing GitHub release path. The local diagnostic reported `query_write_ok`; the build retained USB battery queries and removed the periodic test publisher. The old retained keepalive report was cleared. No P21 print commands were sent.

An upload of the 1,194,880-byte bench binary over flespi reported `installed` with the matching upload ID and the same running version after reboot. This verified reinstallation. The image used for this test had also been published for bootstrap. The CLI used one 4,096-byte chunk at a time. It took several minutes on the live broker.

## Rejection, interruption, and rollback

Carol rejected a manifest with an invalid signature. A client disconnected after staging part of an image. While waiting for the incomplete upload to expire, it sent no activation frame. Another attempt sent the same offset twice and got the same acknowledged byte count. Altered image bytes then produced a retained `failed` outcome and did not change the running release. Some live attempts timed out without a printer response and were retried with new upload IDs.

Carol installed a subsequent bootstrap revision over GitHub after the development reinstall. That revision then received a signed 190,672-byte startup-stall fixture solely over MQTT. The fixture had no GitHub release. Carol reported `rolled_back` with the matching upload ID and the previous release running.

## Remaining checks

A signed bench image with no GitHub release installed over MQTT. A still-retained GitHub request then replaced it: boot reconciliation treated a completed release request as new after a development outcome. The next bootstrap stores the last completed release ID separately. Attempts to verify that fix on Carol timed out, including one after more than 1 MiB was acknowledged. The retained GitHub request was cleared. Carol remained on the latest bootstrap and reported `query_write_ok`. The corrected downgrade has not passed a full hardware run. A diagnostic build reproduced a software reset after an upload expired, without an MQTT disconnect or a dropped receive frame. The worker treated the previous completed GitHub attempt as active after the development failure replaced the latest outcome. After both worker and boot reconciliation checks were updated to honor the stored release ID, Carol rejected an invalid signature, let an interrupted upload expire, and rejected corrupted bytes without restarting. The completed GitHub request remained retained during those probes. Uptime advanced from 19 to 67 seconds with one MQTT connection and no disconnects. The request was cleared after verification. Follow-up attempts timed out waiting for the printer. The administrator CLI also saw a broker CONNACK timeout during these checks. The loopback CLI test still passed. The retained release request was cleared again and the local P21 status reported `query_write_ok`. Wi-Fi, PIN presence, and broker connectivity were visible in Settings; a byte-for-byte setup comparison was not performed.

## Network trace

A full 1,196,512-byte MQTT reinstall succeeded with no connection errors before activation. A separate 1,196,640-byte test stalled after acknowledging more than 327 KiB. The ESP32 stayed up, recorded no Wi-Fi disassociation or receive-queue drops, and logged ESP-TLS `0x8008` (`ESP_ERR_ESP_TLS_TCP_CLOSED_FIN`). This indicates a TCP close on the MQTT connection, but does not identify why the connection closed. The printer reconnected and did not activate the incomplete image. A completed development activation record could also become active again after a different outcome replaced it. The diagnostic revision clears completed activation records; the interrupted run did not verify that cleanup across a successful upload.

A downgrade retry with a completed GitHub request retained acknowledged at least 196,608 bytes before timing out. Carol's uptime continued and the Wi-Fi disassociation and receive-drop counters stayed at zero. The MQTT disconnect count increased, and ESP-TLS reported `0x801d` (`ESP_ERR_MBEDTLS_SSL_READ_FAILED`) with stack code `0x50`. The test cleared the retained GitHub request after the failure.

The flespi MQTT API recorded two Carol session closures with MQTT 5 reason code 144 (`Topic Name invalid`) and the broker reason `failed to publish message`. Both records identify Carol's `firmware/upload-ack` topic. The same topic successfully carried earlier acknowledgments, so the log does not establish why the broker rejected those publishes. One closure occurred after 57 publishes by that connection and the other after 95. The broker records explain the TCP close and missing acknowledgment but do not establish a quota or an ACL failure.

## Acknowledgment comparison

MQTT.js delivered 350 of 350 QoS 1 probe acknowledgments using Carol's credential and acknowledgment topic. Carol also returned 350 of 350 QoS 1 acknowledgments for rejected manifests without staging or activating any firmware. Neither isolated test reproduced the broker rejection observed during image transfer.

With transient acknowledgments at QoS 0 and the retained outcome still at QoS 1, Carol reinstalled a 1,196,640-byte image and reported `installed` for the matching upload ID. The CLI fixture verified retransmission of a chunk after losing its acknowledgment and termination on disconnect. The successful reinstall supports this workaround but does not establish the cause of the earlier QoS 1 failures.

A second 1,196,640-byte transfer installed `tinyfax-dev-bench-qos0` without a GitHub release. The completed GitHub request for the previous version stayed retained for a 30-second observation after installation. The new image remained selected and the request was then cleared. Settings still reported saved Wi-Fi, PIN presence, MQTT connectivity, and started enrollment. The local USB status was `waiting_for_p21` after reboot, so this run did not verify battery queries after activation.

Carol then accepted the exact previous 1,196,640-byte binary over MQTT and reported `installed` for `tinyfax-dev-ack-qos0`. A separate retained status read confirmed the downgrade. The P21 still had not enumerated. These tests verified the OTA workaround on Carol, not USB reconnection or the root cause of flespi's earlier QoS 1 rejections.
