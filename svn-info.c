/*
 * svn-info — `svn info` for the working copy, plus the project's locations.
 * Built on utils.[ch] and svncommon.[ch].
 *
 * Prints everything `svn info` reports, then adds the project root and a
 * layout-agnostic listing of every location beneath it (the same paths
 * svn-branch operates on, independent of trunk/branches/tags).
 */
#include <stdio.h>
#include <stdlib.h>
#include "utils.h"
#include "svncommon.h"

int main(int argc, char **argv) {
    utils_init("svn-info");
    (void)argc; (void)argv;

    /* Everything svn itself reports: URL, Relative URL, Repository Root, UUID,
     * revision, node kind, last-changed author / rev / date, and so on. */
    {
        char *av[] = { "svn", "info", NULL };
        int rc = proc_run(av);
        if (rc != 0)
            return rc;                          /* svn already printed the error */
    }

    /* Our additions: the project root and the locations beneath it. */
    svn_ctx ctx;
    svn_get_ctx(&ctx);

    printf("Project Root: %s\n", ctx.root_name);   /* svn info already ends with a blank line */
    printf("\nLocations:\n");

    char **locs = NULL;
    int nlocs = 0;
    svn_collect_targets(ctx.root_url, "", &locs, &nlocs);
    if (nlocs == 0)
        printf("  (none)\n");
    for (int i = 0; i < nlocs; i++)
        printf("  %s\n", locs[i]);
    return 0;
}
