/*
 * svn-new — initialise a new project layout (trunk/branches/tags) in a repo.
 * C port of the original Bash script, built on utils.[ch].
 *
 *   svn-new [-m "Log message"] <REPO-URL>
 *
 * Creates <URL>/trunk, <URL>/branches and <URL>/tags in one commit.
 * Aborts if any of them already exist.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"

static const char *USAGE =
"svn-new  —  Initialise a new project layout in an SVN repository\n"
"\n"
"Creates, in one atomic commit:\n"
"    <URL>/trunk\n"
"    <URL>/branches\n"
"    <URL>/tags\n"
"\n"
"Usage\n"
"    svn-new [-m \"Log message\"] <REPO-URL>\n"
"\n"
"Options\n"
"    -m MSG      Commit log message (default: \"Initial project layout\")\n"
"    -h, --help  Show this help and exit.\n";

int main(int argc, char **argv) {
    utils_init("svn-new");

    const char *log_msg = "Initial project layout";
    const char *base = NULL;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            fputs(USAGE, stdout);
            return 0;
        } else if (!strcmp(a, "-m")) {
            if (i + 1 >= argc) {
                fputs(USAGE, stdout);
                return 1;
            }
            log_msg = argv[++i];
        } else if (a[0] == '-' && a[1] == 'm' && a[2] != '\0') {
            log_msg = a + 2;                       /* -mMSG */
        } else if (!strncmp(a, "--", 2)) {
            fprintf(stderr, "svn-new: invalid option %s\n", a);
            return 1;
        } else if (a[0] == '-') {
            fprintf(stderr, "svn-new: unknown option %s\n", a);
            fputs(USAGE, stdout);
            return 1;
        } else if (!base) {
            base = a;
        } else {
            fputs(USAGE, stdout);                   /* more than one positional */
            return 1;
        }
    }

    if (!base) {
        fputs(USAGE, stdout);
        return 1;
    }

    char *trunk_url    = str_fmt("%s/trunk", base);
    char *branches_url = str_fmt("%s/branches", base);
    char *tags_url     = str_fmt("%s/tags", base);

    /* Abort if any sub-directory already exists. */
    char *subs[] = { trunk_url, branches_url, tags_url };
    for (int i = 0; i < 3; i++) {
        char *av[] = { "svn", "info", subs[i], NULL };
        if (proc_succeeds(av)) {
            fprintf(stderr, "svn-new: '%s' already exists — aborting.\n", subs[i]);
            return 1;
        }
    }

    printf("Creating project layout under %s …\n", base);
    {
        char *av[] = { "svn", "mkdir", "--parents",
                       trunk_url, branches_url, tags_url,
                       "-m", (char *)log_msg, NULL };
        if (proc_run(av))
            die("svn mkdir failed.");
    }

    printf("✅  Done.\n");
    printf("    %s\n", trunk_url);
    printf("    %s\n", branches_url);
    printf("    %s\n", tags_url);
    return 0;
}
