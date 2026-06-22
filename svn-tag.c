/*
 * svn-tag — tag / switch / delete / diff helper for Subversion.
 * C port of the original Bash script, built on utils.[ch].
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"

static const char *USAGE =
"svn-tag  —  tag / switch / delete / diff helper for Subversion\n"
"\n"
"Modes (choose one):\n"
"  -c <tag>            create <tag> from current trunk/branch/tag\n"
"  -s <tag>            switch working copy to <tag>\n"
"  -t                  switch working copy to trunk\n"
"  -d <tag>            delete remote tag <tag> (prompts)\n"
"  --diff A B          diff refs A and B (each: trunk | tag)\n"
"  (no option)         list trunk and tags\n";

static char *g_trunk_url, *g_tags_url;

static int svn_exists(const char *url) {
    char *av[] = { "svn", "info", (char *)url, NULL };
    return proc_succeeds(av);
}

static void require_clean_wc(void) {
    char *dirty;
    char *av[] = { "svn", "status", NULL };
    proc_capture(av, &dirty);
    if (dirty[0]) {
        fprintf(stderr, "Working copy not clean:\n%s\n", dirty);
        die("Commit/revert first.");
    }
}

static char *ref_to_url(const char *ref) {
    char *url = strcmp(ref, "trunk") == 0 ? g_trunk_url : str_join(g_tags_url, ref);
    if (!svn_exists(url)) die("Ref '%s' not found at %s.", ref, url);
    return url;
}

int main(int argc, char **argv) {
    utils_init("svn-tag");

    int create = 0, do_switch = 0, trunk = 0, del = 0, diff = 0;
    const char *new_tag = "", *switch_to = "", *del_tag = "";
    const char *diff_a = "", *diff_b = "";

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            fputs(USAGE, stdout);
            return 0;
        } else if (!strcmp(a, "-c")) {
            create = 1;
            if (i + 1 >= argc) die("-c needs a tag name");
            new_tag = argv[++i];
        } else if (!strcmp(a, "-s")) {
            do_switch = 1;
            if (i + 1 >= argc) die("-s needs a tag name");
            switch_to = argv[++i];
        } else if (!strcmp(a, "-t") || !strcmp(a, "--trunk")) {
            trunk = 1;
        } else if (!strcmp(a, "-d")) {
            del = 1;
            if (i + 1 >= argc) die("-d needs a tag name");
            del_tag = argv[++i];
        } else if (!strcmp(a, "--diff")) {
            diff = 1;
            if (i + 2 >= argc) die("--diff needs two refs");
            diff_a = argv[++i];
            diff_b = argv[++i];
        } else {
            die("Unknown option '%s'. See -h.", a);
        }
    }

    if (create + do_switch + trunk + del + diff > 1)
        die("Choose only one main mode.");

    /* ---- locate repo context ---- */
    char *repo_root, *wc_url;
    {
        char *av[] = { "svn", "info", "--show-item", "repos-root-url", NULL };
        if (proc_capture(av, &repo_root) != 0 || !repo_root[0])
            die("Not an SVN working copy.");
    }
    {
        char *av[] = { "svn", "info", "--show-item", "url", NULL };
        if (proc_capture(av, &wc_url) != 0)
            die("Unable to determine working-copy URL.");
    }
    char *wc_path = current_dir();

    if (path_has_component(wc_url, "/trunk")) {
        g_tags_url  = str_fmt("%s/tags",  str_before(wc_url, "/trunk"));
        g_trunk_url = str_fmt("%s/trunk", str_before(wc_url, "/trunk"));
    } else if (path_has_component(wc_url, "/tags")) {
        g_tags_url  = str_fmt("%s/tags",  str_before(wc_url, "/tags/"));
        g_trunk_url = str_fmt("%s/trunk", str_before(wc_url, "/tags/"));
    } else if (path_has_component(wc_url, "/branches")) {
        g_tags_url  = str_fmt("%s/tags",  str_before(wc_url, "/branches/"));
        g_trunk_url = str_fmt("%s/trunk", str_before(wc_url, "/branches/"));
    } else {
        g_tags_url  = str_fmt("%s/tags",  repo_root);
        g_trunk_url = str_fmt("%s/trunk", repo_root);
    }

    char *current_tag = path_component_after(wc_url, "/tags");

    /* ---- dispatch ---- */
    if (trunk) {
        require_clean_wc();
        if (path_has_component(wc_url, "/trunk")) {
            printf("Already on trunk.\n");
        } else {
            char *av[] = { "svn", "switch", g_trunk_url, wc_path, NULL };
            if (proc_run(av)) die("switch failed");
            printf("Now on trunk.\n");
        }
        return 0;
    }

    if (do_switch) {
        char *dest = str_join(g_tags_url, switch_to);
        if (!svn_exists(dest)) die("Tag '%s' does not exist.", switch_to);
        require_clean_wc();
        char *av[] = { "svn", "switch", dest, wc_path, NULL };
        if (proc_run(av)) die("switch failed");
        printf("Now on tag '%s'.\n", switch_to);
        return 0;
    }

    if (create) {
        char *dest = str_join(g_tags_url, new_tag);
        if (svn_exists(dest)) die("Tag '%s' already exists.", new_tag);
        require_clean_wc();
        char *msg = str_fmt("Create tag %s", new_tag);
        char *av[]  = { "svn", "copy", wc_url, dest, "-m", msg, NULL };
        if (proc_run(av)) die("svn copy failed");
        char *av2[] = { "svn", "switch", dest, wc_path, NULL };
        if (proc_run(av2)) die("switch failed");
        printf("Created and switched to tag '%s'.\n", new_tag);
        return 0;
    }

    if (del) {
        if (!strcmp(del_tag, "trunk")) die("Refusing to delete trunk.");
        char *dest = str_join(g_tags_url, del_tag);
        if (!svn_exists(dest)) die("Tag '%s' does not exist.", del_tag);
        if (current_tag && !strcmp(current_tag, del_tag)) {
            require_clean_wc();
            printf("You are currently on tag '%s'.\n", del_tag);
            if (!confirm("Switch to trunk first? [y/N] ")) die("Aborted.");
            char *av[] = { "svn", "switch", g_trunk_url, wc_path, NULL };
            if (proc_run(av)) die("switch failed");
            printf("Switched to trunk.\n");
        }
        if (!confirm(str_fmt("Delete tag '%s'? [y/N] ", del_tag))) die("Aborted.");
        char *msg = str_fmt("Delete tag %s", del_tag);
        char *av[] = { "svn", "delete", dest, "-m", msg, NULL };
        if (proc_run(av)) die("delete failed");
        printf("Deleted tag '%s'.\n", del_tag);
        return 0;
    }

    if (diff) {
        char *url_a = ref_to_url(diff_a);
        char *url_b = ref_to_url(diff_b);
        if (!strcmp(url_a, url_b)) {
            printf("Both refs resolve to same URL:\n  %s\n", url_a);
            return 0;
        }
        printf("Diff between '%s' and '%s':\n  %s\n  %s\n", diff_a, diff_b, url_a, url_b);
        char *av[] = { "svn", "diff", url_a, url_b, NULL };
        if (proc_run(av)) die("diff failed");
        return 0;
    }

    /* ---- list (default) ---- */
    char *nu = xstrdup(wc_url);
    {
        size_t L = strlen(nu);
        if (L > 0 && nu[L - 1] == '/') nu[L - 1] = '\0';
    }
    char *tags_slash = str_fmt("%s/", g_tags_url);

    const char *current_ref = NULL;
    if (!strcmp(nu, g_trunk_url)) {
        current_ref = "trunk";
    } else if (str_has_prefix(nu, tags_slash)) {
        const char *rest = nu + strlen(tags_slash);
        const char *e = strchr(rest, '/');
        size_t n = e ? (size_t)(e - rest) : strlen(rest);
        char *seg = xmalloc(n + 1);
        memcpy(seg, rest, n);
        seg[n] = '\0';
        current_ref = seg;
    }

    printf("Tags in %s:\n", g_tags_url);
    fputs(current_ref && !strcmp(current_ref, "trunk") ? "trunk *\n" : "trunk\n", stdout);

    char *ls_out;
    {
        char *av[] = { "svn", "ls", g_tags_url, NULL };
        proc_capture(av, &ls_out);
    }
    int nlines;
    char **lines = str_split_lines(ls_out, &nlines);
    for (int i = 0; i < nlines; i++) {
        char *name = lines[i];
        size_t L = strlen(name);
        while (L > 0 && (name[L - 1] == '/' || name[L - 1] == ' ' || name[L - 1] == '\t'))
            name[--L] = '\0';
        if (L == 0) continue;
        if (current_ref && !strcmp(name, current_ref)) printf("%s *\n", name);
        else                                           printf("%s\n", name);
    }
    return 0;
}
