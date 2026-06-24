/*
 * svncommon.h — `svn`-specific helpers shared by the svn-* command programs.
 *
 * These build on utils.[ch] and orchestrate the `svn` client. They are NOT
 * OS-portability code — that lives in utils.c. This is where the "project root
 * + root-relative path" model (used by svn-branch, svn-diff and svn-info) is
 * defined once, so no command duplicates it.
 */
#ifndef SVNCOMMON_H
#define SVNCOMMON_H

/* Project / working-copy context, resolved from `svn info`. Every field is a
 * malloc'd string owned by the caller. */
typedef struct {
    char *repo_root;   /* repository root URL                                   */
    char *wc_url;      /* working-copy URL (trailing slash trimmed)             */
    char *root_url;    /* project root URL = repo_root + first path component    */
    char *root_name;   /* that first component, e.g. "Project1"                 */
    char *cur_rel;     /* wc location relative to root_url ("" if at the root)   */
} svn_ctx;

/* Fill *c from `svn info`; dies if this is not an SVN working copy. */
void svn_get_ctx(svn_ctx *c);

/* 1 if `url` resolves (svn info succeeds), else 0. */
int svn_exists(const char *url);

/* Die unless the working copy is clean (svn status prints nothing). */
void svn_require_clean_wc(void);

/* Recursively collect "location" directories under `url`. A directory that
 * directly contains at least one file is a location: it is recorded and not
 * descended into. A directory holding only sub-directories is descended into
 * but not recorded. This makes listings independent of the trunk/branches/tags
 * convention. `rel` is `url` relative to the project root ("" for the root
 * itself, which is never listed); matching paths are appended to *list, whose
 * length is tracked by *n. */
void svn_collect_targets(const char *url, const char *rel, char ***list, int *n);

#endif /* SVNCOMMON_H */
