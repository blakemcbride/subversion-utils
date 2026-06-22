/*
 * svn-branch — branch / switch / merge / pull / diff helper for Subversion.
 *
 * Cross-platform C, built on utils.[ch]. Note what is NOT in this file:
 * no #ifdef, no fork/CreateProcess, no /dev/null vs NUL, no regex, no manual
 * malloc/strcpy buffer juggling. All of that lives once in utils.c, so this
 * reads like the Bash original — plain orchestration of `svn`.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"

static const char *USAGE =
"svn-branch  —  branch / switch / merge / pull / diff helper for Subversion\n"
"\n"
"Modes (choose one):\n"
"  -c <branch>         create <branch> from current trunk/branch and switches to it\n"
"  -s <branch>         switch working copy to <branch>\n"
"  -m [target]         merge current branch → trunk (or → target branch)\n"
"  -p [source]         pull trunk (or source branch) → current branch\n"
"  -t                  switch working copy to trunk\n"
"  -d <branch>         delete remote branch <branch> (prompts)\n"
"  --diff A B          show a diff between refs A and B (each: trunk | branch)\n"
"  (no option)         list trunk and branches\n"
"\n"
"Other:\n"
"  -h, --help          show this help\n";

static int svn_exists(const char *url) {
    char *av[] = { "svn", "info", (char *)url, NULL };
    return proc_succeeds(av);
}

static void require_clean_wc(void) {
    char *dirty;
    char *av[] = { "svn", "status", NULL };
    proc_capture(av, &dirty);
    if (dirty[0]) {
        fprintf(stderr, "Working copy is not clean; offending lines:\n%s\n", dirty);
        die("Commit, revert, or ignore the above changes first.");
    }
}

/* Set in main(), read by ref_to_url(). */
static char *g_trunk_url, *g_branches_url;

static char *ref_to_url(const char *ref) {
    char *url = strcmp(ref, "trunk") == 0 ? g_trunk_url : str_join(g_branches_url, ref);
    if (!svn_exists(url)) die("Ref '%s' not found at %s.", ref, url);
    return url;
}

int main(int argc, char **argv) {
    utils_init("svn-branch");

    int create = 0, do_switch = 0, merge = 0, pull = 0, trunk = 0, del = 0, diff = 0;
    const char *new_br = "", *switch_to = "", *merge_to = "", *pull_from = "", *del_br = "";
    const char *diff_a = "", *diff_b = "";

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            fputs(USAGE, stdout);
            return 0;
        } else if (!strcmp(a, "-c")) {
            create = 1;
            if (i + 1 >= argc) die("-c needs a branch name");
            new_br = argv[++i];
        } else if (!strcmp(a, "-s")) {
            do_switch = 1;
            if (i + 1 >= argc) die("-s needs a branch name");
            switch_to = argv[++i];
        } else if (!strcmp(a, "-m")) {
            merge = 1;
            if (i + 1 < argc && argv[i + 1][0] != '-') merge_to = argv[++i];
        } else if (!strcmp(a, "-p")) {
            pull = 1;
            if (i + 1 < argc && argv[i + 1][0] != '-') pull_from = argv[++i];
        } else if (!strcmp(a, "-t") || !strcmp(a, "--trunk")) {
            trunk = 1;
        } else if (!strcmp(a, "-d")) {
            del = 1;
            if (i + 1 >= argc) die("-d needs a branch name");
            del_br = argv[++i];
        } else if (!strcmp(a, "--diff")) {
            diff = 1;
            if (i + 2 >= argc) die("--diff needs two refs (trunk or branch names)");
            diff_a = argv[++i];
            diff_b = argv[++i];
        } else {
            die("Unknown option '%s'.  See -h.", a);
        }
    }

    if (create + do_switch + merge + pull + trunk + del + diff > 1)
        die("Choose only one of -c, -s, -m, -p, -t, -d, or --diff.");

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
        char *base = str_before(wc_url, "/trunk");
        g_branches_url = str_fmt("%s/branches", base);
        g_trunk_url    = str_fmt("%s/trunk", base);
    } else if (path_has_component(wc_url, "/branches")) {
        char *base = str_before(wc_url, "/branches/");
        g_branches_url = str_fmt("%s/branches", base);
        g_trunk_url    = str_fmt("%s/trunk", base);
    } else {
        g_branches_url = str_fmt("%s/branches", repo_root);
        g_trunk_url    = str_fmt("%s/trunk", repo_root);
    }

    char *current_branch = path_component_after(wc_url, "/branches");

    /* ---- dispatch ---- */
    if (trunk) {
        require_clean_wc();
        if (path_has_component(wc_url, "/trunk")) {
            printf("✅  Already on trunk.\n");
        } else {
            char *av[] = { "svn", "switch", g_trunk_url, wc_path, NULL };
            if (proc_run(av)) die("svn switch failed.");
            printf("✅  Now on trunk.\n");
        }
        return 0;
    }

    if (do_switch) {
        char *dest = str_join(g_branches_url, switch_to);
        if (!svn_exists(dest)) die("Branch '%s' does not exist.", switch_to);
        require_clean_wc();
        char *av[] = { "svn", "switch", dest, wc_path, NULL };
        if (proc_run(av)) die("svn switch failed.");
        printf("✅  Now on branch '%s'.\n", switch_to);
        return 0;
    }

    if (create) {
        char *dest = str_join(g_branches_url, new_br);
        if (svn_exists(dest)) die("Branch '%s' already exists.", new_br);
        require_clean_wc();
        char *wc_rev;
        {
            char *av[] = { "svn", "info", "--show-item", "revision", wc_path, NULL };
            if (proc_capture(av, &wc_rev) != 0 || !wc_rev[0])
                die("Unable to determine current working-copy revision.");
        }
        char *msg = str_fmt("Create branch %s from r%s", new_br, wc_rev);
        char *av[]  = { "svn", "copy", "-r", wc_rev, wc_url, dest, "-m", msg, NULL };
        if (proc_run(av)) die("svn copy failed.");
        char *av2[] = { "svn", "switch", dest, wc_path, NULL };
        if (proc_run(av2)) die("svn switch failed.");
        printf("✅  Created branch '%s' from r%s and switched to it.\n", new_br, wc_rev);
        return 0;
    }

    if (merge) {
        if (!current_branch) die("You are on trunk; nothing to merge.");
        require_clean_wc();
        char *dest;
        const char *target;
        if (!merge_to[0]) {
            dest = g_trunk_url;
            target = "trunk";
        } else {
            dest = str_join(g_branches_url, merge_to);
            target = str_fmt("branch '%s'", merge_to);
            if (!svn_exists(dest)) die("Target %s does not exist.", target);
        }
        char *prompt = str_fmt("Merge current branch → %s? [y/N] ", target);
        if (!confirm(prompt)) die("Aborted.");
        char *av[]  = { "svn", "switch", dest, wc_path, NULL };
        if (proc_run(av)) die("svn switch failed.");
        char *av2[] = { "svn", "merge", wc_url, wc_path, NULL };
        if (proc_run(av2)) die("svn merge failed.");
        printf("✅  Merge complete.  Review & commit.\n");
        return 0;
    }

    if (pull) {
        require_clean_wc();
        char *src;
        const char *label;
        if (!pull_from[0]) {
            src = g_trunk_url;
            label = "trunk";
        } else {
            src = str_join(g_branches_url, pull_from);
            label = str_fmt("branch '%s'", pull_from);
            if (!svn_exists(src)) die("Source %s does not exist.", label);
        }
        if (strcmp(src, wc_url) == 0) die("Source and destination are the same.");
        char *prompt = str_fmt("Pull %s into current branch? [y/N] ", label);
        if (!confirm(prompt)) die("Aborted.");
        char *av[] = { "svn", "merge", src, wc_path, NULL };
        if (proc_run(av)) die("svn merge failed.");
        printf("✅  Pull complete.  Review & commit.\n");
        return 0;
    }

    if (del) {
        if (!is_simple_name(del_br)) die("Invalid branch name '%s'.", del_br);
        if (!strcmp(del_br, "trunk")) die("Refusing to delete 'trunk'.");
        char *dest = str_join(g_branches_url, del_br);
        if (!svn_exists(dest)) die("Branch '%s' does not exist.", del_br);
        if (current_branch && !strcmp(current_branch, del_br)) {
            require_clean_wc();
            printf("You are currently on branch '%s'.\n", del_br);
            if (!confirm("Switch to trunk before deleting? [y/N] ")) die("Aborted.");
            char *av[] = { "svn", "switch", g_trunk_url, wc_path, NULL };
            if (proc_run(av)) die("svn switch to trunk failed.");
            printf("🡒 Switched to trunk.\n");
        }
        char *prompt = str_fmt("Permanently delete remote branch '%s'? [y/N] ", del_br);
        if (!confirm(prompt)) die("Aborted.");
        char *msg = str_fmt("Delete branch %s", del_br);
        char *av[] = { "svn", "delete", dest, "-m", msg, NULL };
        if (proc_run(av)) die("svn delete failed.");
        printf("✅  Deleted remote branch '%s'.\n", del_br);
        return 0;
    }

    if (diff) {
        char *url_a = ref_to_url(diff_a);
        char *url_b = ref_to_url(diff_b);
        if (!strcmp(url_a, url_b)) {
            printf("Both refs resolve to the same URL:\n  %s\nNothing to diff.\n", url_a);
            return 0;
        }
        printf("🧾 Diff between '%s' and '%s':\n    %s\n    %s\n",
               diff_a, diff_b, url_a, url_b);
        char *av[] = { "svn", "diff", url_a, url_b, NULL };
        if (proc_run(av)) die("svn diff failed.");
        return 0;
    }

    /* ---- list (default) ---- */
    char *nu = xstrdup(wc_url);                  /* normalized: trailing slash trimmed */
    {
        size_t L = strlen(nu);
        if (L > 0 && nu[L - 1] == '/') nu[L - 1] = '\0';
    }
    char *nt_slash = str_fmt("%s/", g_trunk_url);
    char *nb_slash = str_fmt("%s/", g_branches_url);

    const char *current_ref = NULL;
    if (!strcmp(nu, g_trunk_url) || str_has_prefix(nu, nt_slash)) {
        current_ref = "trunk";
    } else if (str_has_prefix(nu, nb_slash)) {
        const char *rest = nu + strlen(nb_slash);
        const char *e = strchr(rest, '/');
        size_t n = e ? (size_t)(e - rest) : strlen(rest);
        char *seg = xmalloc(n + 1);
        memcpy(seg, rest, n);
        seg[n] = '\0';
        current_ref = seg;
    }

    printf("Branches in %s:\n", g_branches_url);
    fputs(current_ref && !strcmp(current_ref, "trunk") ? "trunk *\n" : "trunk\n", stdout);

    char *ls_out;
    {
        char *av[] = { "svn", "ls", g_branches_url, NULL };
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
