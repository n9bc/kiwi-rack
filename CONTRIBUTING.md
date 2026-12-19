# Contributing to Nice Rack

Thanks for wanting to help. Nice Rack is a hobby project by Brent, N9BC, so changes go in when he has tried them on his own rack. This page says how to get a change from an idea to a release.

> [!WARNING]
> Nice Rack is beta software and a work in progress.

## 1. Start with an issue

[Open an issue](https://github.com/n9bc/kiwi-rack/issues/new/choose) describing the feature or the bug, and wait for a yes before you write much code. Some ideas go against a decision already made, and the [ADRs](docs/adr) say why. Small fixes, like a typo or an obvious crash, can go straight to a pull request.

## 2. Build it and make your change

Fork the repository, make a branch, and follow [docs/building.md](docs/building.md) for Linux, Windows or Mac.

- Use the project's words. [CONTEXT.md](CONTEXT.md) says what a Front End, a Favorite, a Stand-in and the rest mean, and the code, docs and screens all use them.
- Add a test where you can. The engine's tests in `engine/tests` use a fake Kiwi and a fake TCI radio, so they need no network and no radio.
- Run `ctest --test-dir build --output-on-failure` before you push.
- Keep one change to one pull request. A short pull request gets tried sooner.
- Don't add a dependency or downloaded code without saying why in the pull request.
- New source files start with the same two lines as the others: `SPDX-License-Identifier: GPL-3.0-or-later` and the copyright line.

## 3. Open a pull request

Fill in the template. Then these run on their own:

| Check | What it does |
|---|---|
| **Arch Linux**, **Windows**, **macOS** | Build Nice Rack, run every test, and make an installable build for each system. |
| **CodeQL** | GitHub's security scanner reads the C++ and the workflows. |
| **Builds to try** | Puts download links for the three builds in a comment on your pull request. |
| **Claude review** | A code review and a security review, posted as a comment. On a pull request from a fork it runs once Brent has looked at the change. |

The first time you contribute, GitHub waits for Brent to approve running the checks. That's normal.

If a check fails, open it to see why, push a fix to the same branch, and the checks run again.

## 4. Brent tries it, and it goes in

Brent downloads the build for his system from the pull request, tries it on his rack, and either asks for changes or approves and merges it. Then it's in the next release.

## License

Nice Rack is GPL-3.0-or-later (see [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md)). By opening a pull request you agree your contribution is licensed the same way.

## Security problems

Please don't open a public issue. See [SECURITY.md](SECURITY.md).
