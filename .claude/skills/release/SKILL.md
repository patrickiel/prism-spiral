---
name: release
description: Cut a new Prism Spiral release. Picks the version, writes the changelog, runs scripts/release.sh (bump, build, test, commit, tag), pushes after confirmation, watches the GitHub Actions build for Windows/macOS/Linux, and checks the published release. Use when asked to release, ship a version, publish a build, or make a new version available to users.
---

# Releasing Prism Spiral

A release is driven by a git tag `vX.Y.Z`. Pushing it makes `.github/workflows/build.yml`
build, test and package Windows, macOS and Linux, then publish a GitHub Release whose notes
are that version's section of `CHANGELOG.md`.

## 1. Pre-flight (stop and report if any of these fail)

- `gh auth status` succeeds, and `git remote get-url origin` points at the GitHub repo.
  If there is no remote yet, see "First-time setup" below.
- On `main`, and `git status --porcelain` is empty. Run `git pull --ff-only` first.
- CI is green on the current `main`:
  `gh run list --branch main --workflow build.yml --limit 1`. Don't release from a red build.
  If it's still running, `gh run watch <id>`.

## 2. Pick the version

- Last release: `git describe --tags --abbrev=0` (none means this is the first release, so use
  the version already in `CMakeLists.txt`).
- Changes since then: `git log <last-tag>..HEAD --oneline`.
- Semver: **patch** for fixes and sound tweaks that keep presets and sessions compatible,
  **minor** for new features or controls, **major** for anything that breaks saved sessions
  (renaming or removing a parameter ID in `PluginProcessor.cpp`, or changing a parameter's range).
- If the user named a version, use it. Otherwise propose one with the reason and confirm.

## 3. Changelog

- `CHANGELOG.md` must have entries under `## [Unreleased]`, grouped as `### Added`,
  `### Changed` and `### Fixed`. They're written for musicians, not developers:
  "Magic trails now decay more smoothly", not "refactor loop AGC".
- If it's empty or missing things from the git log, draft the entries, show them to the user,
  then commit: `git commit -am "Update changelog"`.

## 4. Prepare locally

    scripts/release.sh X.Y.Z

This checks the tree, bumps `project(... VERSION ...)` in `CMakeLists.txt`, moves Unreleased
into `## [X.Y.Z] - date`, builds, runs the render/stress test and the host test, then commits
`Release vX.Y.Z` and creates an annotated tag. If anything fails, it restores both files and
makes no commit. Fix the cause, commit the fix, and rerun.

## 5. Publish (confirm with the user first: this is public)

Show the user the version, the changelog section and the commit about to go out, and ask
before pushing. Then:

    git push origin main --follow-tags

## 6. Watch and verify

- `gh run list --workflow build.yml --limit 3` to find the tag's run, then
  `gh run watch <id> --exit-status`.
- Then `gh release view vX.Y.Z` should list three zips:
  `PrismSpiral-X.Y.Z-{Windows,macOS,Linux}.zip`.
- Give the user the release URL: `gh release view vX.Y.Z --json url -q .url`.

## If the CI run fails after the tag was pushed

- Read the failing step: `gh run view <id> --log-failed`.
- If no GitHub Release was created (the release job only runs after all three builds pass),
  the clean fix is a new patch version: commit the fix and release `X.Y.(Z+1)`.
- Re-using the same version means deleting the pushed tag
  (`git push origin :refs/tags/vX.Y.Z` and `git tag -d vX.Y.Z`). Only do that with the user's
  explicit OK, and never for a tag whose release has already been published.

## First-time setup (once per repo)

- `git init -b main` (already done if `.git` exists), then make the first commit.
- Ask the user for the repo name and whether it should be public or private, then
  `gh repo create <name> --source . --push --private` (or `--public`).
- Repo **Settings → Actions → General → Workflow permissions** must allow
  "Read and write" (or keep the default and rely on the workflow's `permissions:` block,
  which grants `contents: write` to the release job only).

## Notes

- macOS builds are ad-hoc signed but not notarized, and Windows builds aren't signed.
  `packaging/INSTALL.md` (shipped in every zip) explains the Gatekeeper and SmartScreen workarounds.
  Real signing needs an Apple Developer ID ($99/yr) and a Windows code-signing certificate,
  added as repo secrets.
- Before the first public release, the repo needs a `LICENSE`. JUCE 8 is AGPLv3 unless you
  hold a commercial JUCE licence, so an open-source release should be AGPLv3.
