# Looking after contributions

How Brent takes a pull request from someone else to a release, and the one-time setup that makes it work. Contributors follow [CONTRIBUTING.md](../CONTRIBUTING.md).

## When a pull request comes in

You don't need to watch for them. GitHub emails you, and a daily check posts any new or updated pull requests in the Kiwi-Rack project chat with a summary.

1. **First-time contributor? Let the checks run.** GitHub holds a newcomer's checks until you say so. Open the pull request, glance at **Files changed** for anything odd (especially in `.github/` or `packaging/`), then press **Approve and run workflows**.
2. **Wait for green.** The checks at the bottom of the pull request show:
   - **Linux build**: it builds and every test passes on Linux. To keep pull requests quick, Windows and macOS don't build on their own here.
   - **Windows build**, **macOS build** (only if you want them before merging): open **Actions**, pick **Windows** or **macOS**, **Run workflow**, choose the pull request's branch, and **Run workflow**. They take 10 to 15 minutes and then show in the **Builds to try** comment. This works for branches in this repository; a contributor's fork is built on Windows and Mac once it's merged.
   - **CodeQL**: GitHub's security scanner found nothing new.
   - A red ❌ means don't merge yet. Click **Details** to see why, or ask the contributor to fix it.
3. **Try it.** A comment called **Builds to try** has a download link for the Linux build, and for Windows and Mac if you ran them. Take the one for your computer:
   - Mac: unzip `NiceRack-…-macos-arm64.zip`, then the first time, **System Settings → Privacy & Security → Open Anyway** (or `xattr -dr com.apple.quarantine NiceRack.app`), because only signed releases skip that.
   - Linux (CachyOS): unzip, then `sudo pacman -U nice-rack-*.pkg.tar.zst`.
   - Windows: run `NiceRack-…-setup.exe`.

   Try what the contributor says it does, and anything you care about.
4. **Decide.**
   - Happy: **Files changed** → **Review changes** → **Approve**, then **Squash and merge**.
   - Not yet: **Review changes** → **Request changes**, and say what's wrong in plain words. The contributor pushes a fix, and everything above runs again.
   - Not for Nice Rack: close it with a short, kind note saying why.

Nothing reaches `main` without your approval and a green Linux build, once the setup below is done. Every push to `main` then builds Windows and macOS too, so a break there shows up straight away, and a release builds all three again before it publishes anything.

## Making a release

Each release is a GitHub Release with downloads for Linux, Windows and macOS, made by `release.yml` when a version tag is pushed. Versions follow [Semantic Versioning](https://semver.org): betas are `0.9.0-beta.1`, `0.9.0-beta.2` and so on, and **1.0.0** is the first finished one.

1. **Set the version** in `CMakeLists.txt`, in a pull request. The numbers go in the `project(KiwiRack VERSION 0.9.0 …)` line and a beta's suffix in `set(NICERACK_VERSION_SUFFIX "-beta.1")`; leave the suffix `""` for a final release. Everything else (About, `--version`, the installer, the Arch package, the Mac app and the downloads' names) reads it from there.
2. **Bring the docs up to date** in the same pull request: the README, the website (`site/`), `docs/` and the in-app Help must match this build, and so must every picture in them. Retake any screenshot that shows something that has changed (how is at the end of this file).
3. **Write the notes** in `CHANGELOG.md`, in the same pull request: move what's under **Unreleased** into a new `## [0.9.0-beta.2] - 2027-01-15` section, and add its link at the bottom.
4. **Merge it**, then tag that commit on `main` and push the tag:

   ```sh
   git checkout main && git pull
   git tag -a v0.9.0-beta.2 -m "Nice Rack 0.9.0-beta.2"
   git push origin v0.9.0-beta.2
   ```

5. **Wait about half an hour.** The **Release** workflow checks that the tag matches `CMakeLists.txt` and that `CHANGELOG.md` has a section for it, builds and tests all three systems, and publishes the release with this version's notes, the four downloads and their checksums. A version with a hyphen is marked as a **pre-release**, so GitHub doesn't offer it as the latest finished version.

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
- Tick **Require status checks to pass**, then **Add checks** and add `Linux build` and `analyze (c-cpp)`. Don't add `Windows build` or `macOS build`: they don't run on pull requests, so a pull request would wait for them forever. (They show in the list after they have run once on a pull request.)
- **Create**.

### 3. Private security reports and alerts

**Settings → Advanced Security** (or **Code security**): turn on **Private vulnerability reporting**, **Dependabot alerts** and **Dependabot security updates**. CodeQL needs nothing more; its workflow is already in the repository.

### 4. Sign and notarize the Mac app

Each release's Mac app is signed with your Developer ID and notarized by Apple, so it opens with a double-click. GitHub's Mac signs it with your certificate and an App Store Connect API key, kept as secrets of an environment called `release` that only `v*` tags can use: pull requests, `main` and hand-run builds never see them, and stay signed only ad hoc. This is optional: without the five secrets below, releases ship the unsigned app (**Privacy & Security → Open Anyway** the first time), and the release notes say so. With only some of them, the release stops, so a typo doesn't quietly ship an unsigned app.

**a. The Developer ID certificate.** On your Mac, open **Keychain Access → login → My Certificates** and look for **Developer ID Application: Your Name (TEAMID)**. If it isn't there, make one: **Xcode → Settings → Accounts →** your Apple ID **→ Manage Certificates → + → Developer ID Application**. Then:

1. Right-click the certificate (with its private key under the arrow) → **Export…** → format **Personal Information Exchange (.p12)** → save it as `cert.p12` and choose a strong password.
2. In Terminal: `base64 -i cert.p12 | pbcopy`. That's the certificate on your clipboard, as text.

**b. The API key for notarizing.** At [App Store Connect → Users and Access → Integrations → App Store Connect API](https://appstoreconnect.apple.com/access/integrations/api) → **Team Keys** → **+**. Name it `Nice Rack notarize`, access **Developer**, **Generate**. Note the **Issuer ID** at the top and the key's **Key ID**, then **Download** the `AuthKey_….p8` file (Apple lets you download it only once). You can revoke it here any time without touching your Apple ID.

**c. The environment.** **Settings → Environments → New environment** → name `release` → **Configure environment**:

- **Deployment branches and tags → Selected branches and tags → Add deployment branch or tag rule → Ref type: Tag**, pattern `v*` → **Add rule**.
- Optional: tick **Required reviewers** and add yourself, so each release waits for your OK before it signs.
- Under **Environment secrets → Add environment secret**, add these five:

| Name | Value |
|---|---|
| `MACOS_CERTIFICATE_P12` | Paste from step a.2 (the long text). |
| `MACOS_CERTIFICATE_PASSWORD` | The password you chose in step a.1. |
| `APPLE_API_KEY_P8` | The whole `AuthKey_….p8` file, opened in TextEdit, from `-----BEGIN PRIVATE KEY-----` to `-----END PRIVATE KEY-----`. |
| `APPLE_API_KEY_ID` | The Key ID, such as `2X9R4HXF34`. |
| `APPLE_API_ISSUER_ID` | The Issuer ID, such as `57246542-96fe-1a63-e053-0824d011072a`. |

Then delete `cert.p12` and keep the `.p8` file somewhere safe (or delete it too: you can always make a new key). If either ever leaks, revoke the key in App Store Connect and the certificate at [developer.apple.com → Certificates](https://developer.apple.com/account/resources/certificates/list), and make new ones.

To sign on your own Mac instead, after a build: `packaging/macos/bundle.sh build dist/NiceRack.app`, then `packaging/macos/sign.sh dist/NiceRack.app "Developer ID Application: Your Name (TEAMID)"`, then `xcrun notarytool submit` and `xcrun stapler staple` as `macos.yml` does.

## What each workflow file does

| File | Runs on | Does |
|---|---|---|
| `arch.yml` | pull requests, `main`, releases, by hand | Linux build, tests and package. The quick one, so it's the pull request check. |
| `windows.yml`, `macos.yml` | `main`, releases, by hand | Windows and Mac builds, tests and downloads. For a release, `macos.yml` also signs and notarizes the app. |
| `codeql.yml` | pull requests, `main`, weekly | Security scan of the C++ and the workflows. |
| `release.yml` | a pushed `v*` tag | Builds all three with the workflows above and publishes a GitHub Release. |
| `pr-builds.yml` | after each build of a pull request | Keeps the **Builds to try** comment up to date. |

| `pages.yml` | `site/` changes on `main` | Publishes the website. |
| `dependabot.yml` | monthly | Pull requests that update the actions the workflows use. |

The three build workflows keep their compiled files between runs with [ccache](https://ccache.dev) in GitHub's Actions cache, so a change recompiles only what it touched. Each build's log ends its **Build** step with how much ccache saved. To start a build afresh, delete the `ccache-…` entries under **Actions → Caches**.

## Keep the docs current

When a change adds or moves something you can see or press, update these in the same pull request:

| What | Where |
|---|---|
| What changed | `CHANGELOG.md`, under **Unreleased**. |
| Every control | `docs/user-guide.md`, and `site/docs.html` to match. |
| Every screen | `docs/walkthrough.md`, then `site/walkthrough.html` to match (it says so at the top). |
| First steps | `docs/howto.md` and `site/howto.html`. |
| In the program | `frontend/qml/HelpDialogs.qml`: Set up Nice Rack, Mouse and keys and About. |
| The front page | `README.md` and `site/index.html`. |

To retake the screenshots, run the six fake Kiwis, the engine and the window as in [Try it without a radio](user-guide.md#try-it-without-a-radio), with a 1600×1000 window. `NICERACK_SCREENSHOT=shot.png:12 build/bin/nicerack --no-engine` saves the whole window after 12 seconds and quits. For menus and windows, open them by hand and take a screenshot. On a Linux machine with no screen, `Xvfb :99 -screen 0 1700x1100x24` with `DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1` works, and `xdotool` can click. Screenshots go in `site/img/`, named `screen-….png` for one window and `guide-….png` for the labelled ones. The faceplate pictures `hl2-….jpg` come from `build/bin/nicerack-snapshot <style> out.png 3188 939`, with the styles blackTouch (7760), ts990 (990), panel7851, panel9000d, walnut5000 (Robyn) and compactBlue (DUO); `hl2-…-in-rack.jpg` are crops of each radio zoomed in.

