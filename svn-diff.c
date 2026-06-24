/*
 * svn-diff — pager-friendly wrapper around "svn diff".
 * C port of the original Bash script, built on utils.[ch].
 *
 *   • Pages through `less -F -R -S` when stdout is a terminal.
 *   • A single REV / rREV argument becomes  -c REV.
 *   • A single path argument (e.g. trunk, branches/x) diffs that repository
 *     target against the local working copy (reverse with -v/--reverse).
 *   • Everything else is forwarded to `svn diff` unchanged.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"
#include "svncommon.h"

static const char *USAGE =
"svn-diff — pager-friendly wrapper around \"svn diff\"\n"
"\n"
"USAGE\n"
"  svn-diff [svn diff options]   Behaves like \"svn diff\", paged when appropriate.\n"
"  svn-diff REV                  Show one revision (REV or rREV)  ->  svn diff -c REV\n"
"  svn-diff <path>               Diff repository target <path> vs your working copy.\n"
"  svn-diff --reverse <path>     Reverse direction:   svn diff . <path>\n"
"  svn-diff -- <path>            Stop option parsing; pass the rest through.\n"
"\n"
"OPTIONS\n"
"  -v, --reverse   Reverse direction for the single-path shorthand.\n"
"  -h, --help      Show this help text and exit.\n"
"\n"
"EXAMPLES\n"
"  svn-diff                  Diff your working copy (paged if long).\n"
"  svn-diff 10572            Show the patch introduced by revision 10572.\n"
"  svn-diff -r 120:125       Cumulative changes from r120 through r125.\n"
"  svn-diff trunk            How your working copy differs from trunk.\n"
"  svn-diff -v branches/x    Reverse the diff vs branches/x.\n"
"\n"
"NOTES\n"
"  A single numeric argument is treated as a revision; a single non-numeric\n"
"  argument is a root-relative target path (e.g. trunk, branches/x, tags/v1).\n"
"  Paging (less -F -R -S) applies only when stdout is a terminal.\n";

/* Matches ^r?[0-9]+$ */
static int is_rev(const char *s) {
    if (*s == 'r')
        s++;
    if (!*s)
        return 0;
    for (; *s; s++)
        if (*s < '0' || *s > '9')
            return 0;
    return 1;
}

int main(int argc, char **argv) {
    utils_init("svn-diff");

    int reverse = 0;
    int after_dashdash = 0;
    char **args = xmalloc(sizeof(char *) * (argc + 4));
    int na = 0;

    for (int i = 1; i < argc; i++) {
        char *a = argv[i];
        if (!after_dashdash) {
            if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
                fputs(USAGE, stdout);
                return 0;
            }
            if (!strcmp(a, "-v") || !strcmp(a, "--reverse")) {
                reverse = 1;
                continue;
            }
            if (!strcmp(a, "--")) {
                after_dashdash = 1;
                continue;
            }
        }
        args[na++] = a;
    }

    /* Single numeric argument -> -c REV */
    if (na == 1 && args[0][0] != '-' && is_rev(args[0])) {
        char *rev = args[0];
        if (rev[0] == 'r')
            rev++;
        args[0] = "-c";
        args[1] = rev;
        na = 2;
    }
    /* Single non-numeric argument -> diff that repository target vs working copy */
    else if (na == 1 && args[0][0] != '-' && !is_rev(args[0])) {
        const char *path = args[0];
        if (!is_valid_path(path))
            die("Invalid target path '%s'.", path);
        svn_ctx ctx;
        svn_get_ctx(&ctx);
        char *target_url = str_join(ctx.root_url, path);
        if (!svn_exists(target_url))
            die("Target '%s' not found at %s.", path, target_url);
        if (reverse) {
            args[0] = ".";
            args[1] = target_url;
        } else {
            args[0] = target_url;
            args[1] = ".";
        }
        na = 2;
    }

    /* svn diff <args...> */
    char **av = xmalloc(sizeof(char *) * (na + 3));
    int k = 0;
    av[k++] = "svn";
    av[k++] = "diff";
    for (int j = 0; j < na; j++)
        av[k++] = args[j];
    av[k] = NULL;

    return proc_run_paged(av);
}
