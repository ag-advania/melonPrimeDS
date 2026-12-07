# Release Draft

`.github/workflows/release-draft.yml` builds all four platforms from `main` and
prepares a draft GitHub release. Publishing stays a manual step.

## How to release

1. Merge everything to be shipped into `main`.
2. Actions → **Release Draft** → **Run workflow** (branch `main`). Leave
   `version` empty to take the previous release + 1 (`3.4.9` → `3.5.0`).
3. When the run finishes, open the draft linked in the run summary.
4. Rewrite the `## Changes:` list for players
   (see [Release notes](release-notes.md)), then press **Publish release**.

GitHub creates the `ReleaseX.Y.Z` tag on the built commit at publish time.

## What the draft contains

- Title and tag `ReleaseX.Y.Z`
- `melonPrimeDS-windows-x86_64.zip`, `melonPrimeDS-macOS-all.zip`,
  `melonPrimeDS-linux-all.zip`, `melonPrimeDS-bsd-all.zip`
- Notes from `tools/ci/release/release-notes-template.md`, with `## Changes:`
  pre-filled with the subjects of non-merge commits since the previous release
  that touch shipped paths. Edit the template to change the standing text.

The builds are the same `workflow_call` jobs the
[nightly release](nightly-release.md) uses, and the payload passes the same
`verify-nightly-assets.py` gate before the draft is touched.

## Re-running and refusals

- Re-running for a version that is still a draft replaces the ZIPs and moves the
  target commit, but keeps the notes as they are. Delete the draft first to
  regenerate them.
- The run stops before building if it was not started from `main`, or if the
  version is already published or tagged.

The notes can be previewed locally:

```bash
python tools/ci/release/prepare-release-draft.py --notes /tmp/release-notes.md
```
