/*
 * svncommon.c — `svn`-specific helpers shared by the svn-* command programs.
 * See svncommon.h. Built on utils.[ch]; contains no OS-specific code.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"
#include "svncommon.h"

int svn_exists(const char *url) {
    char *av[] = { "svn", "info", (char *)url, NULL };
    return proc_succeeds(av);
}

void svn_require_clean_wc(void) {
    char *dirty;
    char *av[] = { "svn", "status", NULL };
    proc_capture(av, &dirty);
    if (dirty[0]) {
        fprintf(stderr, "Working copy is not clean; offending lines:\n%s\n", dirty);
        die("Commit, revert, or ignore the above changes first.");
    }
}

void svn_get_ctx(svn_ctx *c) {
    char *repo_root, *wc_url;
    {
        char *av[] = { "svn", "info", "--show-item", "repos-root-url", NULL };
        if (proc_capture(av, &repo_root) != 0 || !repo_root[0])
            die("Not an SVN working copy.");
    }
    {
        char *av[] = { "svn", "info", "--show-item", "url", NULL };
        if (proc_capture(av, &wc_url) != 0 || !wc_url[0])
            die("Unable to determine working-copy URL.");
    }

    size_t L = strlen(wc_url);                   /* normalize: trim trailing slash */
    if (L > 0 && wc_url[L - 1] == '/')
        wc_url[L - 1] = '\0';

    /* Project root = repository root + the first path component of the URL
     * (the "Project1" in ^/Project1/branches/...). */
    char *rel = wc_url;
    if (str_has_prefix(rel, repo_root))
        rel += strlen(repo_root);
    while (*rel == '/')
        rel++;

    size_t rc = strcspn(rel, "/");              /* length of the root component */
    char *root_name = xmalloc(rc + 1);
    memcpy(root_name, rel, rc);
    root_name[rc] = '\0';

    const char *cur = rel + rc;                 /* current location relative to root */
    while (*cur == '/')
        cur++;

    c->repo_root = repo_root;
    c->wc_url    = wc_url;
    c->root_url  = str_join(repo_root, root_name);
    c->root_name = root_name;
    c->cur_rel   = xstrdup(cur);
}

void svn_collect_targets(const char *url, const char *rel, char ***list, int *n) {
    char *out;
    char *av[] = { "svn", "ls", (char *)url, NULL };
    if (proc_capture(av, &out) != 0)
        return;                                     /* unreadable — skip quietly */

    int nlines;
    char **lines = str_split_lines(out, &nlines);

    int has_file = 0;
    for (int i = 0; i < nlines; i++)
        if (lines[i][0] && !str_has_suffix(lines[i], "/")) {
            has_file = 1;
            break;
        }

    if (has_file) {                                 /* a target: record, do not descend */
        if (rel[0]) {                               /* never list the root itself */
            *list = xrealloc(*list, (*n + 1) * sizeof **list);
            (*list)[(*n)++] = xstrdup(rel);
        }
        return;
    }

    for (int i = 0; i < nlines; i++) {              /* container: descend into sub-dirs */
        char *name = lines[i];
        size_t L = strlen(name);
        if (L == 0 || name[L - 1] != '/')
            continue;
        name[L - 1] = '\0';                          /* strip trailing slash */
        char *child_url = str_join(url, name);
        char *child_rel = rel[0] ? str_fmt("%s/%s", rel, name) : xstrdup(name);
        svn_collect_targets(child_url, child_rel, list, n);
        free(child_url);
        free(child_rel);
    }
}
