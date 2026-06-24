# Subversion utilities — portable C build.
#
#   make                      # build every tool for this platform
#   make install BINDIR=DIR   # copy every executable into DIR (BINDIR is required)
#   make clean
#
# Cross-compile for Windows with MinGW-w64:
#   make CC=x86_64-w64-mingw32-gcc

CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra

# Install destination — required, with no default, so a forgotten BINDIR fails
# loudly instead of writing into a system directory. Set it explicitly, e.g.:
#   make install BINDIR=~/bin
BINDIR  ?=

TOOLS   = svn-branch svn-diff svn-info svn-is-clean svn-log svn-new svn-sync
COMMON  = utils.c utils.h svncommon.c svncommon.h

all: $(TOOLS)

# Each tool is <name>.c linked with the shared utils.c and svncommon.c.
%: %.c $(COMMON)
	$(CC) $(CFLAGS) -o $@ $*.c utils.c svncommon.c

# Install is just a copy: drop every executable into BINDIR. The guard makes a
# forgotten BINDIR fail with instructions instead of installing somewhere
# unintended; paths are quoted so directories with spaces work.
install: all
	@$(if $(strip $(BINDIR)),,$(error BINDIR is not set — name the destination, e.g. `make install BINDIR=~/bin`))
	mkdir -p "$(DESTDIR)$(BINDIR)"
	cp $(TOOLS) "$(DESTDIR)$(BINDIR)/"
	@echo "Installed $(words $(TOOLS)) executables to $(BINDIR)"

clean:
	rm -f $(TOOLS)

.PHONY: all install clean
