/*
 * svn-branch — branch / switch / merge / rename helper for Subversion.
 *
 * Cross-platform C, built on utils.[ch]. Note what is NOT in this file:
 * no #ifdef, no fork/CreateProcess, no /dev/null vs NUL, no regex, no manual
 * malloc/strcpy buffer juggling. All of that lives once in utils.c, so this
 * reads like the Bash original — plain orchestration of `svn`.
 *
 * Layout-agnostic: it makes no assumption about trunk/branches/tags. Every
 * location is named by its path relative to the project root (the first path
 * component under the repository root), exactly as the no-option listing
 * prints it — e.g. "trunk", "branches/feature-x", "tags/v1.0", "vendor".
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"
#include "svncommon.h"

static const char *USAGE =
"svn-branch  —  branch / switch / merge / rename helper for Subversion\n"
"\n"
"Targets are named by their path relative to the project root, exactly as the\n"
"no-option listing prints them (e.g. trunk, branches/feature-x, tags/v1.0).\n"
"\n"
"Modes (choose one):\n"
"  -c <path>           create <path> as a copy of the current location, then switch to it\n"
"  -s <path>           switch working copy to <path>\n"
"  -m <path>           merge <path> → current location\n"
"  -d <path>           delete remote target <path> (prompts)\n"
"  -r <old> <new>      rename or move target <old> to path <new>\n"
"  (no option)         list every branch-like location in the project tree\n"
"\n"
"Other:\n"
"  -h, --help          show this help\n";

/* Project root URL (repo root + first path component); set in main(). */
static char *g_root_url;

static char *target_to_url(const char *path) {
    return str_join(g_root_url, path);
}

/* Resolve a list-name path to its URL, dying if it does not exist. */
static char *require_target(const char *path) {
    char *url = target_to_url(path);
    if (!svn_exists(url))
        die("Target '%s' not found at %s.", path, url);
    return url;
}

int main(int argc, char **argv) {
    utils_init("svn-branch");

    int create = 0, do_switch = 0, merge = 0, del = 0, ren = 0;
    const char *new_path = "", *switch_to = "", *merge_from = "", *del_path = "";
    const char *ren_old = "", *ren_new = "";

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            fputs(USAGE, stdout);
            return 0;
        } else if (!strcmp(a, "-c")) {
            create = 1;
            if (i + 1 >= argc)
                die("-c needs a target path");
            new_path = argv[++i];
        } else if (!strcmp(a, "-s")) {
            do_switch = 1;
            if (i + 1 >= argc)
                die("-s needs a target path");
            switch_to = argv[++i];
        } else if (!strcmp(a, "-m")) {
            merge = 1;
            if (i + 1 >= argc || argv[i + 1][0] == '-')
                die("-m needs a source path");
            merge_from = argv[++i];
        } else if (!strcmp(a, "-d")) {
            del = 1;
            if (i + 1 >= argc)
                die("-d needs a target path");
            del_path = argv[++i];
        } else if (!strcmp(a, "-r")) {
            ren = 1;
            if (i + 2 >= argc)
                die("-r needs an old path and a new path");
            ren_old = argv[++i];
            ren_new = argv[++i];
        } else {
            die("Unknown option '%s'.  See -h.", a);
        }
    }

    if (create + do_switch + merge + del + ren > 1)
        die("Choose only one of -c, -s, -m, -d, or -r.");

    /* ---- locate repo context (project root + current location) ---- */
    svn_ctx ctx;
    svn_get_ctx(&ctx);
    char *wc_path       = current_dir();
    g_root_url          = ctx.root_url;
    char *cur_url       = ctx.wc_url;            /* normalized working-copy URL */
    const char *cur_rel = ctx.cur_rel;          /* current location relative to root */

    /* ---- dispatch ---- */
    if (create) {
        if (!is_valid_path(new_path))
            die("Invalid target path '%s'.", new_path);
        char *dest = target_to_url(new_path);
        if (svn_exists(dest))
            die("Target '%s' already exists.", new_path);
        svn_require_clean_wc();
        char *wc_rev;
        {
            char *av[] = { "svn", "info", "--show-item", "revision", wc_path, NULL };
            if (proc_capture(av, &wc_rev) != 0 || !wc_rev[0])
                die("Unable to determine current working-copy revision.");
        }
        char *msg = str_fmt("Create %s from r%s", new_path, wc_rev);
        char *av[]  = { "svn", "copy", "--parents", "-r", wc_rev, cur_url, dest, "-m", msg, NULL };
        if (proc_run(av))
            die("svn copy failed.");
        char *av2[] = { "svn", "switch", dest, wc_path, NULL };
        if (proc_run(av2))
            die("svn switch failed.");
        printf("✅  Created '%s' from r%s and switched to it.\n", new_path, wc_rev);
        return 0;
    }

    if (do_switch) {
        if (!is_valid_path(switch_to))
            die("Invalid target path '%s'.", switch_to);
        if (cur_rel[0] && !strcmp(cur_rel, switch_to)) {
            printf("✅  Already on '%s'.\n", switch_to);
            return 0;
        }
        char *dest = require_target(switch_to);
        svn_require_clean_wc();
        char *av[] = { "svn", "switch", dest, wc_path, NULL };
        if (proc_run(av))
            die("svn switch failed.");
        printf("✅  Now on '%s'.\n", switch_to);
        return 0;
    }

    if (merge) {
        if (!is_valid_path(merge_from))
            die("Invalid source path '%s'.", merge_from);
        char *src = require_target(merge_from);
        if (!strcmp(src, cur_url))
            die("Source and destination are the same.");
        svn_require_clean_wc();
        char *prompt = str_fmt("Merge %s into current location? [y/N] ", merge_from);
        if (!confirm(prompt))
            die("Aborted.");
        char *av[] = { "svn", "merge", src, wc_path, NULL };
        if (proc_run(av))
            die("svn merge failed.");
        printf("✅  Merge complete.  Review & commit.\n");
        return 0;
    }

    if (del) {
        if (!is_valid_path(del_path))
            die("Invalid target path '%s'.", del_path);
        if (cur_rel[0]) {
            char *del_slash = str_fmt("%s/", del_path);
            if (!strcmp(cur_rel, del_path) || str_has_prefix(cur_rel, del_slash))
                die("Your working copy is at '%s', inside the target you're deleting; "
                    "switch elsewhere first (svn-branch -s <path>).", cur_rel);
        }
        char *dest = require_target(del_path);
        char *prompt = str_fmt("Permanently delete remote target '%s'? [y/N] ", del_path);
        if (!confirm(prompt))
            die("Aborted.");
        char *msg = str_fmt("Delete %s", del_path);
        char *av[] = { "svn", "delete", dest, "-m", msg, NULL };
        if (proc_run(av))
            die("svn delete failed.");
        printf("✅  Deleted remote target '%s'.\n", del_path);
        return 0;
    }

    if (ren) {
        if (!is_valid_path(ren_old))
            die("Invalid old path '%s'.", ren_old);
        if (!is_valid_path(ren_new))
            die("Invalid new path '%s'.", ren_new);
        if (!strcmp(ren_old, ren_new))
            die("Old and new paths are the same.");

        char *old_url = require_target(ren_old);
        char *new_url = target_to_url(ren_new);
        if (svn_exists(new_url))
            die("Target '%s' already exists.", ren_new);

        /* If the working copy is on or inside the path being moved, its old
         * URL will vanish, so relocate it onto the new path afterward. */
        const char *suffix = NULL;
        if (cur_rel[0]) {
            char *old_slash = str_fmt("%s/", ren_old);
            if (!strcmp(cur_rel, ren_old))
                suffix = "";
            else if (str_has_prefix(cur_rel, old_slash))
                suffix = cur_rel + strlen(ren_old);
        }
        if (suffix)
            svn_require_clean_wc();

        char *prompt = str_fmt("Rename '%s' to '%s'? [y/N] ", ren_old, ren_new);
        if (!confirm(prompt))
            die("Aborted.");
        char *msg = str_fmt("Rename %s to %s", ren_old, ren_new);
        char *av[] = { "svn", "move", "--parents", old_url, new_url, "-m", msg, NULL };
        if (proc_run(av))
            die("svn move failed.");

        if (suffix) {
            char *here_url = target_to_url(str_fmt("%s%s", ren_new, suffix));
            char *av2[] = { "svn", "switch", here_url, wc_path, NULL };
            if (proc_run(av2))
                die("svn switch failed.");
        }
        printf("✅  Renamed '%s' to '%s'.\n", ren_old, ren_new);
        return 0;
    }

    /* ---- list (default) ---- */
    char **targets = NULL;
    int ntargets = 0;
    svn_collect_targets(g_root_url, "", &targets, &ntargets);

    if (ntargets == 0)
        printf("  (none found)\n");
    for (int i = 0; i < ntargets; i++) {
        if (cur_rel[0] && !strcmp(targets[i], cur_rel))
            printf("%s *\n", targets[i]);
        else
            printf("%s\n", targets[i]);
    }
    return 0;
}
