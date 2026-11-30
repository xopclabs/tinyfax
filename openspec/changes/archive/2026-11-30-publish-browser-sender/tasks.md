# Tasks

## 1. Static sender build

- [x] 1.1 Package the sender and the locked MQTT browser bundle using an allowlist. Verify that all linked assets load from a nested project path and that the artifact contains no credentials or local configuration.
- [x] 1.2 Show only enrollment on the hosted sender until approval. Verify manual paste, automatic link handoff, pending enrollment retry, and normal workspace restore. Verify that token entry and key export do not appear in the hosted UI.
- [x] 1.3 Remove mock readiness and counts without changing recipient selection. Verify People on desktop and narrow screens, including the selectable self row in the member pipeline.

## 2. GitHub Pages deployment

- [x] 2.1 Add the Pages workflow and verify that it uploads only the tested static artifact. Confirm the target project and publishing access before deployment.
- [x] 2.2 With publishing approval, deploy and verify the live HTTPS path, asset loads, and WSS broker connection. Record the URL, conditions, and gaps in `results.md` and hand off the URL for Carol's provisioning. Keep the enrollment walkthrough in its own change.
