/*
 * svn-sync — make the working copy's schedule match the filesystem.
 * C port of the original Bash script, built on utils.[ch].
 *
 *   1. Schedule every unversioned file/dir for addition.
 *   2. Schedule every missing (locally deleted) file/dir for deletion.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"

static const char *USAGE =
"svn-sync  —  Make working copy schedule match the current filesystem.\n"
"\n"
"Adds:\n"
"  * Any file or directory under the current working copy that is not yet\n"
"    versioned (honours auto-props).\n"
"\n"
"Deletes:\n"
"  * Any versioned file or directory that no longer exists on disk.\n"
"\n"
"Options\n"
"  -n      Dry-run. Show what would be added / deleted but do not schedule.\n"
"  -h      Show this help and exit.\n"
"\n"
"Typical workflow\n"
"  svn-sync           # stage adds & deletes\n"
"  svn status         # review\n"
"  svn commit -m \"Sync WC with filesystem\"\n";

/* Whitespace-delimited second field of a line (like awk $2), or NULL. */
static char *field2(const char *line) {
    const char *p = line;
    while (*p == ' ' || *p == '\t')
        p++;
    while (*p && *p != ' ' && *p != '\t')
        p++;   /* skip field 1 */
    while (*p == ' ' || *p == '\t')
        p++;
    if (!*p)
        return NULL;
    const char *s = p;
    while (*p && *p != ' ' && *p != '\t')
        p++;
    size_t n = (size_t)(p - s);
    char *r = xmalloc(n + 1);
    memcpy(r, s, n);
    r[n] = '\0';
    return r;
}

int main(int argc, char **argv) {
    utils_init("svn-sync");

    int dry_run = 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-n")) {
            dry_run = 1;
        } else if (!strcmp(a, "-h")) {
            fputs(USAGE, stdout);
            return 0;
        } else {
            fprintf(stderr, "svn-sync: unknown option %s\n", a);
            return 1;
        }
    }

    /* 1) schedule unversioned items for addition */
    if (dry_run) {
        char *out;
        char *av[] = { "svn", "status", "--no-ignore", NULL };
        proc_capture(av, &out);
        printf("Would add:\n");
        int n;
        char **lines = str_split_lines(out, &n);
        for (int i = 0; i < n; i++) {
            if (lines[i][0] == '?') {
                char *f = field2(lines[i]);
                if (f)
                    printf("  %s\n", f);
            }
        }
    } else {
        char *av[] = { "svn", "add", ".", "--force", "--depth", "infinity",
                       "--auto-props", NULL };
        proc_run(av);
    }

    /* 2) schedule missing items for deletion */
    char *status;
    {
        char *av[] = { "svn", "status", NULL };
        proc_capture(av, &status);
    }
    int n;
    char **lines = str_split_lines(status, &n);

    char **missing = xmalloc(sizeof(char *) * (n + 1));
    int nm = 0;
    for (int i = 0; i < n; i++) {
        if (lines[i][0] == '!') {
            char *f = field2(lines[i]);
            if (f)
                missing[nm++] = f;
        }
    }

    if (nm > 0) {
        if (dry_run) {
            printf("Would delete:\n");
            for (int i = 0; i < nm; i++)
                printf("  %s\n", missing[i]);
        } else {
            char **av = xmalloc(sizeof(char *) * (nm + 3));
            int k = 0;
            av[k++] = "svn";
            av[k++] = "delete";
            for (int i = 0; i < nm; i++)
                av[k++] = missing[i];
            av[k] = NULL;
            proc_run(av);
        }
    }

    if (dry_run)
        printf("\nDry-run complete. Nothing was modified.\n");
    else
        printf("\nScheduling complete. Review with 'svn status', then commit.\n");
    return 0;
}
