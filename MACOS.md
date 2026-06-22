# Installing Subversion on macOS

These utilities require the Subversion command-line client (`svn`).

**Apple no longer ships `svn`.** Subversion was removed from Xcode and the Xcode
Command Line Tools starting with Xcode 11 (macOS 10.15 Catalina), so modern macOS
has no system `svn`. Install it with a package manager.

## Option 1 — Homebrew (recommended)

If you don't already have Homebrew, install it:

```bash
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
```

Then install Subversion:

```bash
brew install subversion
```

Homebrew puts `svn` on your `PATH` (`/opt/homebrew/bin` on Apple Silicon,
`/usr/local/bin` on Intel). If a freshly opened shell can't find `svn`, make sure
Homebrew's `bin` directory is on your `PATH` (`brew --prefix` shows the location).

## Option 2 — MacPorts

```bash
sudo port install subversion
```

## Verify

```bash
svn --version
```

You should see the client version and the supported repository-access modules.

## Notes

- Xcode Command Line Tools (`xcode-select --install`) provide the C compiler and
  `make` needed to *build* these utilities (`make`), but they do **not** include
  `svn` — that still comes from Homebrew or MacPorts.
