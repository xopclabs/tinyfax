# Sender deployment verification

The static build produced nine allowlisted files, including the MQTT bundle from the locked dependency. A local HTTP server served only those files under `/tinyfax/`. Chromium loaded all assets without the Tinyfax development server. No token entry, signing-key export, mock readiness, or mock counts were present in the hosted entry or People.

A fixture MQTT 5 broker verified first-visit guidance, a rejected enrollment attempt followed by retry with the same public key, restoration after reload, desktop self-send to the member inbox, and narrow-screen self-selection. The existing localhost workspace integration and three Node tests passed. The tests used localhost as a secure browser context and did not exercise HTTPS hosting or a live broker from the hosted origin.

The workflow targets `xopclabs/tinyfax` and deploys only the generated artifact on manual dispatch from `main`. Repository access reported administrator and push permission. The Pages site API returned 404 before setup. No push, Pages configuration change, workflow run, or live HTTPS test has occurred.
