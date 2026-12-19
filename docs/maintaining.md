# Looking after contributions

How Brent takes a pull request from someone else to a release, and the one-time setup that makes it work. Contributors follow [CONTRIBUTING.md](../CONTRIBUTING.md).

## When a pull request comes in

You don't need to watch for them. GitHub emails you, and a daily check posts any new or updated pull requests in the Kiwi-Rack project chat with a summary.

1. **First-time contributor? Let the checks run.** GitHub holds a newcomer's checks until you say so. Open the pull request, glance at **Files changed** for anything odd (especially in `.github/` or `packaging/`), then press **Approve and run workflows**.
2. **Ask Claude for its review, if you want one.** Comment `/review` on the pull request. Within a few minutes Claude posts one comment with a verdict, a code review, a security review, and a list of what to test. It only runs when you ask, so it uses your Claude plan only then. Comment `/review` again for a fresh one, after new commits for example.
3. **Wait for green.** The checks at the bottom of the pull request show:
   - **Linux build**, **Windows build**, **macOS build**: it builds and every test passes on all three.
   - **CodeQL**: GitHub's security scanner found nothing new.
   - A red ❌ means don't merge yet. Click **Details** to see why, or ask the contributor to fix it.
4. **Try it.** A comment called **Builds to try** has a download link for each system. Take the one for your computer:
   - Mac: unzip `NiceRack-…-macos-arm64.zip`, right-click **NiceRack** and choose **Open** the first time (it isn't notarized by Apple).
   - Linux (CachyOS): unzip, then `sudo pacman -U nice-rack-*.pkg.tar.zst`.
   - Windows: run `NiceRack-…-setup.exe`.

   Try what Claude's "What Brent should test" list says, plus anything you care about.
5. **Decide.**
   - Happy: **Files changed** → **Review changes** → **Approve**, then **Squash and merge**.
   - Not yet: **Review changes** → **Request changes**, and say what's wrong in plain words. The contributor pushes a fix, and everything above runs again.
   - Not for Nice Rack: close it with a short, kind note saying why.

Nothing reaches `main` without your approval and three green builds, once the setup below is done.

## One-time setup

These are GitHub settings only you can change. Each takes a minute.

### 1. Give Claude review a key

Claude review runs on the Claude plan you already have, with no API charges; each `/review` counts toward your plan's usage like any other Claude Code session. On a computer with Claude Code, run `claude setup-token` and copy the token it prints. Then in GitHub: **Settings → Secrets and variables → Actions → New repository secret**, name `CLAUDE_CODE_OAUTH_TOKEN`, paste the token, **Add secret**.

(An Anthropic API key works too, as a secret named `ANTHROPIC_API_KEY`, and is billed per use instead.)

The Claude GitHub app must be installed on the repository for Claude to comment. If the first review fails saying so, install it from [github.com/apps/claude](https://github.com/apps/claude).

### 2. Hold newcomers' checks for you

**Settings → Actions → General → Approval for running fork pull request workflows from contributors** → choose **Require approval for all external contributors** → **Save**.

### 3. Protect `main`

**Settings → Rules → Rulesets → New ruleset → New branch ruleset**:

- Name: `main`. Enforcement status: **Active**.
- **Bypass list → Add bypass → Repository admin**, then set it to **For pull requests only**. This lets you merge your own pull requests (GitHub won't let you approve your own) while still going through a pull request.
- Target branches: **Add target → Include default branch**.
- Tick **Restrict deletions** and **Block force pushes**.
- Tick **Require a pull request before merging**, then under it: Required approvals **1**, **Dismiss stale pull request approvals when new commits are pushed**, **Require review from Code Owners**, **Require conversation resolution before merging**.
- Tick **Require status checks to pass**, then **Add checks** and add `Linux build`, `Windows build`, `macOS build` and `Analyze (c-cpp)`. (They show in the list after they have run once on a pull request.) Leave Claude review out: it's advice, not a gate.
- **Create**.

### 4. Private security reports and alerts

**Settings → Advanced Security** (or **Code security**): turn on **Private vulnerability reporting**, **Dependabot alerts** and **Dependabot security updates**. CodeQL needs nothing more; its workflow is already in the repository.

## What each workflow file does

| File | Runs on | Does |
|---|---|---|
| `arch.yml`, `windows.yml`, `macos.yml` | every push and pull request | Build, test, and make the downloadable builds. |
| `codeql.yml` | pull requests, `main`, weekly | Security scan of the C++ and the workflows. |
| `claude-review.yml` | `/review` from you on a pull request | Code and security review comment. Never approves or merges. It reads the change but never builds or runs it, and has read-only access to the code. |
| `pr-builds.yml` | after each build of a pull request | Keeps the **Builds to try** comment up to date. |
| `pages.yml` | `site/` changes on `main` | Publishes the website. |
| `dependabot.yml` | monthly | Pull requests that update the actions the workflows use. |
