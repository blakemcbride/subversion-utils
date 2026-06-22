# Installing Subversion on Linux

These utilities require the Subversion command-line client (`svn`). On Linux it
ships in every major distribution's package repositories under the package name
**`subversion`**, and installs the `svn` binary onto your `PATH` automatically.

Install it with your distribution's package manager:

| Distribution | Command |
|---|---|
| Debian, Ubuntu, Mint | `sudo apt update && sudo apt install subversion` |
| Fedora, RHEL, Rocky, AlmaLinux | `sudo dnf install subversion` |
| Arch, Manjaro | `sudo pacman -S subversion` |
| openSUSE | `sudo zypper install subversion` |
| Alpine | `sudo apk add subversion` |
| Gentoo | `sudo emerge dev-vcs/subversion` |

## Verify

```bash
svn --version
```

You should see the client version and a list of supported repository-access
modules (`ra_local`, `ra_svn`, `ra_serf`, …).

## Notes

- To work with `svn+ssh://` or `https://` repositories you generally need no
  extra packages on modern distributions; the access modules are bundled.
- If you also want to *build* these utilities from source, install a C compiler
  and `make` (e.g. `sudo dnf install gcc make` or `sudo apt install build-essential`),
  then run `make`. See the project `README.md`.
