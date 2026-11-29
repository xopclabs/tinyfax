# Design

## Context

`browser/server.cjs` maps `/mqtt.js` to the installed MQTT browser bundle and serves the local sender. GitHub Pages serves files under the repository's project path. It does not run that Node server.

## Goals / Non-Goals

**Goals:** Publish a reproducible build that opens the enrolled or first-visit sender on a phone over HTTPS.

**Non-goals:** Redesign Paper, implement printer telemetry, or change MQTT ACLs and enrollment authority.

## Decisions

- Build the Pages artifact from an explicit allowlist of browser entry assets and their dependencies. Install the MQTT dependency from the lockfile and copy its browser bundle to the path referenced by `index.html`. Keep asset references relative to the project path. Exclude local config, firmware, Scratch files, and secrets.
- Keep the local server for development. Use the hosted entry point for the owner flow and keep any manual bench setup outside it. Test the built files under a project-style subpath so incorrect root-relative links fail before deployment.
- Preserve the enrollment fragment and pending-key retry path. Until approval, show only enrollment. A fresh visit accepts a full enrollment link or its fragment pasted into a masked input. An enrollment link starts automatically and is removed from the address bar. An approved identity opens the workspace. The enrollment change owns the approval refresh and revoked-key recovery behavior.
- Remove placeholder readiness icons and counts. Bring them back only if the device or product can supply their defined values.
- Use GitHub Pages deployment from an approved GitHub Actions workflow. Verify the artifact before publication and smoke-test the live HTTPS URL after it is deployed. Do not commit credentials or include them as build inputs.

## Risks / Trade-offs

- The hosted origin has different browser storage from localhost. Test enrollment from a fresh profile and provision Carol's sender URL before the owner walkthrough.
- Both open changes touch People and Settings. Preserve self-send, live discovery, and enrollment states when reconciling their deltas. Do not overwrite either change's behavior when syncing specs.
