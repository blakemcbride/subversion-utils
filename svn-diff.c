/*
 * svn-diff — pager-friendly wrapper around "svn diff".
 * C port of the original Bash script, built on utils.[ch].
 *
 *   • Pages through `less -F -R -S` when stdout is a terminal.
 *   • A single REV / rREV argument becomes  -c REV.
 *   • A single "trunk" or branch-name argument diffs that repo ref against the
 *     local working copy (reverse with -V/--reverse).
 *   • Everything else is forwarded to `svn diff` unchanged.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"

static const char *USAGE =
"svn-diff — pager-friendly wrapper around \"svn diff\"\n"
"\n"
"USAGE\n"
"  svn-diff [svn diff options]   Behaves like \"svn diff\", paged when appropriate.\n"
"  svn-diff REV                  Show one revision (REV or rREV)  ->  svn diff -c REV\n"
"  svn-diff trunk                Diff repository trunk against your working copy.\n"
"  svn-diff <branch>             Diff branches/<branch> against your working copy.\n"
"  svn-diff --reverse trunk      Reverse direction:   svn diff . <URL>\n"
"  svn-diff -- <path>            Stop option parsing; pass the rest through.\n"
"\n"
"OPTIONS\n"
"  -V, --reverse   Reverse direction for the trunk/<branch> shorthand.\n"
"  -h, --help      Show this help text and exit.\n"
"\n"
"EXAMPLES\n"
"  svn-diff                  Diff your working copy (paged if long).\n"
"  svn-diff 10572            Show the patch introduced by revision 10572.\n"
"  svn-diff -r 120:125       Cumulative changes from r120 through r125.\n"
"  svn-diff trunk            How your working copy differs from trunk.\n"
"  svn-diff -V multitenant   Reverse the diff vs branches/multitenant.\n"
"\n"
"NOTES\n"
"  A single numeric argument is treated as a revision; a single non-numeric\n"
"  argument is treated as \"trunk\" or branches/<name>. Paging (less -F -R -S)\n"
"  applies only when stdout is a terminal.\n";

/* Matches ^r?[0-9]+$ */
static int is_rev(const char *s) {
    if (*s == 'r') s++;
    if (!*s) return 0;
    for (; *s; s++)
        if (*s < '0' || *s > '9') return 0;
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
            if (!strcmp(a, "-h") || !strcmp(a, "--help")) { fputs(USAGE, stdout); return 0; }
            if (!strcmp(a, "-V") || !strcmp(a, "--reverse")) { reverse = 1; continue; }
            if (!strcmp(a, "--")) { after_dashdash = 1; continue; }
        }
        args[na++] = a;
    }

    /* Single numeric argument -> -c REV */
    if (na == 1 && args[0][0] != '-' && is_rev(args[0])) {
        char *rev = args[0];
        if (rev[0] == 'r') rev++;
        args[0] = "-c";
        args[1] = rev;
        na = 2;
    }
    /* Single non-numeric argument -> trunk/branch shorthand vs working copy */
    else if (na == 1 && args[0][0] != '-' && !is_rev(args[0])) {
        const char *ref = args[0];
        char *wc_url;
        {
            char *av[] = { "svn", "info", "--show-item", "url", NULL };
            if (proc_capture(av, &wc_url) != 0 || !wc_url[0]) {
                fprintf(stderr, "svn-diff: not a Subversion working copy "
                                "(can't read working copy URL)\n");
                return 2;
            }
        }

        char *base = NULL;
        if (str_has_suffix(wc_url, "/trunk")) {
            base = xstrdup(wc_url);
            base[strlen(base) - strlen("/trunk")] = '\0';
        } else if (strstr(wc_url, "/branches/")) {
            base = str_before(wc_url, "/branches/");
        } else if (strstr(wc_url, "/tags/")) {
            base = str_before(wc_url, "/tags/");
        }

        if (!base) {
            fprintf(stderr, "svn-diff: can't infer project base from URL: %s\n", wc_url);
            fprintf(stderr, "svn-diff: expected URL ending in /trunk or containing "
                            "/branches/ or /tags/\n");
            return 2;
        }

        char *target_url = !strcmp(ref, "trunk")
                               ? str_fmt("%s/trunk", base)
                               : str_fmt("%s/branches/%s", base, ref);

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
    for (int j = 0; j < na; j++) av[k++] = args[j];
    av[k] = NULL;

    return proc_run_paged(av);
}
