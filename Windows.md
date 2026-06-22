# Installing Subversion on Windows

These utilities require the Subversion command-line client (`svn.exe`) to be on
your `PATH`. The Apache project does not ship Windows binaries itself; it points
to third-party builds. The two that matter are **SlikSVN** and **TortoiseSVN**.

## Option 1 — SlikSVN (recommended for command-line use)

SlikSVN is a **command-line-only** Subversion client for Windows. The installer
provides `svn`, `svnadmin`, `svnsync`, `svnserve`, and `svnmucc`, and adds its
`bin` directory to `PATH`. No GUI, ideal for build/deploy scripts and these tools.

Download the 64-bit MSI from <https://sliksvn.com/download/> and run it.

## Option 2 — TortoiseSVN (if you also want the Explorer GUI)

TortoiseSVN is the popular Windows Explorer integration. It can also install the
command-line client, **but that feature is OFF by default** — during setup you
must explicitly select **"command line client tools"**. Enabling it installs
`svn.exe` and adds the `bin` directory to `PATH`.

> If `svn` is "not found," the usual cause is installing TortoiseSVN without this
> feature enabled.

## Option 3 — Package managers

```bat
winget install TortoiseSVN.TortoiseSVN
```

(The MSI's command-line feature is selectable through winget.) If you use Scoop
or Chocolatey, the common equivalents are `scoop install subversion` or
`choco install tortoisesvn`.

## Verify

Open a **new** terminal first — `PATH` changes do not reach already-open
`cmd`/PowerShell windows — then run:

```bat
where svn
svn --version
```

`where svn` should print a path ending in `svn.exe`. Once it does, the `svn-*`
tools (which locate `svn` on `PATH`) will work.

## Notes

- To *build* these utilities on Windows, use MinGW-w64 (`make CC=x86_64-w64-mingw32-gcc`)
  or MSVC from a Developer Command Prompt (`nmake /f Makefile.msvc`). See the
  project `README.md`.

## References

- [Apache Subversion Binary Packages](https://subversion.apache.org/packages.html)
- [SlikSVN download](https://sliksvn.com/download/)
