# Tasks

## 1. Reset command

- [x] 1.1 Add scoped reset request and reply permissions. Verify that only authorized reset administrators can request a reset for the target.
- [x] 1.2 Implement request validation and the persisted reset sequence. Clear the broker-visible approvals and name before clearing Wi-Fi. Preserve permanent identity and suppress duplicate requests after setup resumes.
- [x] 1.3 Add the administrator command and document its inputs, permissions, and acknowledgment and timeout behavior.

## 2. Verification

- [x] 2.1 Verify the CLI and broker boundary with disposable credentials. Cover denial, target isolation, stale requests, duplicate delivery, and acknowledgment versus timeout.
- [x] 2.2 Install a combined first-run and reset build on Alice. Issue one remote reset, confirm the first-run sheet and Settings, and verify that the same identity reconnects after setup. Record outcomes and gaps in `results.md`.
