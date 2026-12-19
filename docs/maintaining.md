# Looking after contributions

How Brent takes a pull request from someone else to a release, and the one-time setup that makes it work. Contributors follow [CONTRIBUTING.md](../CONTRIBUTING.md).

## When a pull request comes in

You don't need to watch for them. GitHub emails you, and a daily check posts any new or updated pull requests in the Kiwi-Rack project chat with a summary.

1. **First-time contributor? Let the checks run.** GitHub holds a newcomer's checks until you say so. Open the pull request, glance at **Files changed** for anything odd (especially in `.github/` or `packaging/`), then press **Approve and run workflows**.
2. **Wait for green.** The checks at the bottom of the pull request show:
   - **Linux build**, **Windows build**, **macOS build**: it builds and every test passes on all three.
   - **CodeQL**: GitHub's security scanner found nothing new.
   - A red ❌ means don't merge yet. Click **Details** to see why, or ask the contributor to fix it.
3. **Try it.** A comment called **Builds to try** has a download link for each system. Take the one for your computer:
   - Mac: unzip `NiceRack-…-macos-arm64.zip`, right-click **NiceRack** and choose **Open** the first time (it isn't notarized by Apple).
   - Linux (CachyOS): unzip, then `sudo pacman -U nice-rack-*.pkg.tar.zst`.
   - Windows: run `NiceRack-…-setup.exe`.

   Try what the contributor says it does, and anything you care about.
4. **Decide.**
   - Happy: **Files changed** → **Review changes** → **Approve**, then **Squash and merge**.
   - Not yet: **Review changes** → **Request changes**, and say what's wrong in plain words. The contributor pushes a fix, and everything above runs again.
   - Not for Nice Rack: close it with a short, kind note saying why.

Nothing reaches `main` without your approval and three green builds, once the setup below is done.

## Making a release

Each release is a GitHub Release with downloads for Linux, Windows and macOS, made by `release.yml` when a version tag is pushed. Versions follow [Semantic Versioning](https://semver.org): betas are `0.9.0-beta.1`, `0.9.0-beta.2` and so on, and **1.0.0** is the first finished one.

1. **Set the version** in `CMakeLists.txt`, in a pull request. The numbers go in the `project(KiwiRack VERSION 0.9.0 …)` line and a beta's suffix in `set(NICERACK_VERSION_SUFFIX "-beta.1")`; leave the suffix `""` for a final release. Everything else (About, `--version`, the installer, the Arch package, the Mac app and the downloads' names) reads it from there.
2. **Write the notes** in `CHANGELOG.md`, in the same pull request: move what's under **Unreleased** into a new `## [0.9.0-beta.2] - 2027-01-15` section, and add its link at the bottom.
3. **Merge it**, then tag that commit on `main` and push the tag:

   ```sh
   git checkout main && git pull
   git tag -a v0.9.0-beta.2 -m "Nice Rack 0.9.0-beta.2"
   git push origin v0.9.0-beta.2
   ```

4. **Wait about half an hour.** The **Release** workflow checks that the tag matches `CMakeLists.txt` and that `CHANGELOG.md` has a section for it, builds and tests all three systems, and publishes the release with this version's notes, the four downloads and their checksums. A version with a hyphen is marked as a **pre-release**, so GitHub doesn't offer it as the latest finished version.

If a build fails, fix it on `main`, then move the tag to the fixed commit (`git tag -fa v0.9.0-beta.2 -m …` and `git push -f origin v0.9.0-beta.2`) before anyone has downloaded it, or make the next beta. Re-running a failed **Release** run replaces the files of a release it already made.

## One-time setup

These are GitHub settings only you can change. Each takes a minute.

### 1. Hold newcomers' checks for you

**Settings → Actions → General → Approval for running fork pull request workflows from contributors** → choose **Require approval for all external contributors** → **Save**.

### 2. Protect `main`

**Settings → Rules → Rulesets → New ruleset → New branch ruleset**:

- Name: `main`. Enforcement status: **Active**.
- **Bypass list → Add bypass → Repository admin**, then set it to **For pull requests only**. This lets you merge your own pull requests (GitHub won't let you approve your own) while still going through a pull request.
- Target branches: **Add target → Include default branch**.
- Tick **Restrict deletions** and **Block force pushes**.
- Tick **Require a pull request before merging**, then under it: Required approvals **1**, **Dismiss stale pull request approvals when new commits are pushed**, **Require review from Code Owners**, **Require conversation resolution before merging**.
- Tick **Require status checks to pass**, then **Add checks** and add `Linux build`, `Windows build`, `macOS build` and `analyze (c-cpp)`. (They show in the list after they have run once on a pull request.)
- **Create**.

### 3. Private security reports and alerts

**Settings → Advanced Security** (or **Code security**): turn on **Private vulnerability reporting**, **Dependabot alerts** and **Dependabot security updates**. CodeQL needs nothing more; its workflow is already in the repository.

## What each workflow file does

| File | Runs on | Does |
|---|---|---|
| `arch.yml`, `windows.yml`, `macos.yml` | every push and pull request | Build, test, and make the downloadable builds. |
| `codeql.yml` | pull requests, `main`, weekly | Security scan of the C++ and the workflows. |
| `release.yml` | a pushed `v*` tag | Builds all three with the workflows above and publishes a GitHub Release. |
| `pr-builds.yml` | after each build of a pull request | Keeps the **Builds to try** comment up to date. |
| `pages.yml` | `site/` changes on `main` | Publishes the website. |
| `dependabot.yml` | monthly | Pull requests that update the actions the workflows use. |
