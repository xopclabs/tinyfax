## 1. Recover USB without rebooting

- [x] 1.1 Exercise a failed write without detach at the P21 driver boundary. Implement bounded recovery and require a successful paper-free probe before reopening the inbox.
- [x] 1.2 Verify delayed completion and detach during recovery. Keep host-owned transfer buffers alive until completion.
- [x] 1.3 Verify that recovery does not repeat interrupted submissions and does not consume jobs that have not started.

## 2. Verify and record

- [x] 2.1 Build the ESP32 P21 firmware and record test conditions, results, and physical verification gaps in `results.md`.
