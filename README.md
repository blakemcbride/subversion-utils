# Subversion Utility Commands

A collection of small command-line utilities that simplify and streamline common
**Subversion (SVN)** operations — creating branches and tags, listing repository
structure, examining logs, syncing working copies, and more.

These tools are written in portable **C** and run on **Linux, macOS, and
Windows**. Each one is a thin, native wrapper around the `svn` client; all of the
operating-system differences (process spawning, console encoding, paths) are
isolated in a single shared file, `utils.c`.

All of the commands accept a `-h` / `--help` option to display a help message.

---

## Building

You need a C compiler and `make`.

```bash
make
```

This builds one native executable per command, each linked with the shared
`utils.c`. There is no interpreter or runtime to install — only the `svn` client
needs to be present at run time.

### Windows

With **MinGW-w64** (GNU make):

```bash
make CC=x86_64-w64-mingw32-gcc
```

With **MSVC**, from a *Developer Command Prompt for VS*, using `nmake`:

```bat
nmake /f Makefile.msvc
```

(The Windows process-spawning path in `utils.c` compiles under MinGW-w64 / MSVC
but should be exercised on Windows before relying on it.)

---

## Installing

```bash
sudo make install            # installs to /usr/local/bin
make install PREFIX=~/.local # or anywhere on your PATH
```

Verify:

```bash
svn-list
```

---

## Included Commands

### `svn-branch`
Create, switch, merge, pull, delete, and list branches. Shows the current branch.

### `svn-tag`
Create, switch, delete, diff, and list tags.

### `svn-diff`
Pager-friendly `svn diff`: pages through `less` on a terminal, accepts a single
revision (`svn-diff 10572`), and diffs `trunk`/`<branch>` against your working
copy.

### `svn-list`
Display repository layout (`trunk`, `branches`, `tags`).

### `svn-log`
`svn log` with automatic paging.

### `svn-new`
Create a fresh `trunk` / `branches` / `tags` layout in one commit.

### `svn-sync`
Schedule unversioned files for addition and missing files for deletion, bringing
the working copy in sync with the filesystem (`-n` for a dry run).

### `svn-is-clean`
Report whether a working copy is clean. Return codes: `0` clean, `1` dirty,
`2` not a working copy.

---

## Requirements

- A C compiler and `make`
- Subversion client (`svn`)
- Standard repository layout (`trunk/`, `branches/`, `tags/`)

See platform-specific instructions for installing the `svn` client:
[Linux](Linux.md) · [macOS](MACOS.md) · [Windows](Windows.md).

---

## Source Layout

| File | Purpose |
|---|---|
| `svn-*.c` | one file per command |
| `utils.c` / `utils.h` | shared cross-platform layer (the only OS-specific code) |
| `Makefile` | build / install / clean |

---

## Subversion vs. GIT

See the file `SVN-vs-GIT.md` for a comparison of Subversion and GIT.

## Acknowledgment

These utilities were created and enhanced by Blake McBride — originally as Bash
scripts (with the assistance of ChatGPT) and later ported to portable C (with the
assistance of Claude Code).
