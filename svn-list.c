/*
 * svn-list — display repository layout (trunk / branches / tags).
 * C port of the original Bash script, built on utils.[ch].
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"

static int svn_info_ok(const char *url) {
    char *av[] = { "svn", "info", (char *)url, NULL };
    return proc_succeeds(av);
}

/* Print the contents of `url` (one entry per line, trailing '/' stripped,
 * indented), or "    (none)" if the path does not exist. */
static void list_under(const char *url) {
    char *out;
    char *av[] = { "svn", "list", (char *)url, NULL };
    if (proc_capture(av, &out) != 0) {
        printf("    (none)\n");
        return;
    }
    int n;
    char **lines = str_split_lines(out, &n);
    for (int i = 0; i < n; i++) {
        char *name = lines[i];
        size_t L = strlen(name);
        while (L > 0 && name[L - 1] == '/') name[--L] = '\0';
        if (L == 0) continue;
        printf("    %s\n", name);
    }
}

int main(int argc, char **argv) {
    utils_init("svn-list");
    (void)argc; (void)argv;

    char *repo_root, *url;
    {
        char *av[] = { "svn", "info", "--show-item", "repos-root-url", NULL };
        if (proc_capture(av, &repo_root) != 0 || !repo_root[0])
            die("not an SVN working copy (svn info failed)");
    }
    {
        char *av[] = { "svn", "info", "--show-item", "url", NULL };
        if (proc_capture(av, &url) != 0 || !url[0])
            die("unable to determine Repository Root or URL from svn info");
    }

    /* Infer the project root that should contain trunk/branches/tags. */
    char *project;
    if (str_has_suffix(url, "/trunk")) {
        project = xstrdup(url);
        project[strlen(project) - strlen("/trunk")] = '\0';
    } else if (strstr(url, "/branches/")) {
        project = str_before(url, "/branches/");
    } else if (strstr(url, "/tags/")) {
        project = str_before(url, "/tags/");
    } else {
        project = xstrdup(url);
    }

    /* project relative to repo root, no leading slash. */
    const char *rel = project;
    if (str_has_prefix(project, repo_root)) rel = project + strlen(repo_root);
    while (*rel == '/') rel++;

    char *trunk_url    = str_fmt("%s/trunk", project);
    char *branches_url = str_fmt("%s/branches", project);
    char *tags_url     = str_fmt("%s/tags", project);

    printf("Repository root: %s\n", repo_root);
    printf("Project root:    %s\n", rel);
    printf("\n");
    printf("Layout:\n");

    if (svn_info_ok(trunk_url)) printf("  trunk:   trunk\n");
    else                        printf("  trunk:   (missing)\n");

    printf("  branches:\n");
    list_under(branches_url);

    printf("  tags:\n");
    list_under(tags_url);
    return 0;
}
