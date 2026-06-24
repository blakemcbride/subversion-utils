/*
 * svn-is-clean — report whether a Subversion working copy is clean.
 * C port of the original Bash script, built on utils.[ch].
 *
 * Return codes:
 *   0 = clean
 *   1 = dirty
 *   2 = not a subversion repository (or bad usage)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"

static const char *HELP =
"Usage: svn-is-clean [-h|--help|-q] [DIRECTORY]\n"
"\n"
"Checks whether a Subversion working copy is \"clean\" (i.e., `svn status`\n"
"returns nothing).\n"
"\n"
"Options:\n"
"  -h, --help   Show this help message and exit with code 0\n"
"  -q           Quiet mode; print nothing (use return code only)\n"
"\n"
"Arguments:\n"
"  DIRECTORY    Directory to check (default: current directory)\n"
"\n"
"Return codes:\n"
"  0  Subversion repository is clean\n"
"  1  Subversion repository is dirty\n"
"  2  Not a subversion repository (or invalid usage)\n";

int main(int argc, char **argv) {
    utils_init("svn-is-clean");

    int quiet = 0;
    const char *dir = NULL;
    int end_opts = 0;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!end_opts && (!strcmp(a, "-h") || !strcmp(a, "--help"))) {
            fputs(HELP, stdout);
            return 0;
        } else if (!end_opts && !strcmp(a, "-q")) {
            quiet = 1;
        } else if (!end_opts && !strcmp(a, "--")) {
            end_opts = 1;
        } else if (!end_opts && a[0] == '-') {
            if (!quiet) {
                fprintf(stderr, "Unknown option: %s\n", a);
                fprintf(stderr, "Try: svn-is-clean --help\n");
            }
            return 2;
        } else if (!dir) {
            dir = a;
        } else {
            if (!quiet) {
                fprintf(stderr, "Too many arguments.\n");
                fprintf(stderr, "Try: svn-is-clean --help\n");
            }
            return 2;
        }
    }

    if (!dir)
        dir = ".";

    if (!is_dir(dir)) {
        if (!quiet)
            fprintf(stderr, "Not a directory: %s\n", dir);
        return 2;
    }

    {
        char *av[] = { "svn", "info", (char *)dir, NULL };
        if (!proc_succeeds(av)) {
            if (!quiet)
                printf("Not a subversion repository\n");
            return 2;
        }
    }

    char *status;
    {
        char *av[] = { "svn", "status", (char *)dir, NULL };
        proc_capture(av, &status);
    }

    if (status[0] == '\0') {
        if (!quiet)
            printf("Subversion repository is clean\n");
        return 0;
    }
    if (!quiet)
        printf("Subversion repository is dirty\n");
    return 1;
}
