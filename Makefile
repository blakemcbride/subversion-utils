# Subversion utilities — portable C build.
#
#   make              # build every tool for this platform
#   make install      # install to $(PREFIX)/bin   (PREFIX defaults to /usr/local)
#   make clean
#
# Cross-compile for Windows with MinGW-w64:
#   make CC=x86_64-w64-mingw32-gcc

CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
PREFIX  ?= /usr/local

TOOLS   = svn-branch svn-diff svn-is-clean svn-list svn-log svn-new svn-sync svn-tag
COMMON  = utils.c utils.h

all: $(TOOLS)

# Each tool is <name>.c linked with the shared utils.c.
%: %.c $(COMMON)
	$(CC) $(CFLAGS) -o $@ $*.c utils.c

install: all
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	cp $(TOOLS) $(DESTDIR)$(PREFIX)/bin/

clean:
	rm -f $(TOOLS)

.PHONY: all install clean
