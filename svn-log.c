/*
 * svn-log — "svn log" with automatic paging.
 * C port of the original Bash script. All arguments are forwarded untouched
 * to `svn log`; output is paged through `less` when stdout is a terminal.
 */
#include <stdlib.h>
#include "utils.h"

int main(int argc, char **argv) {
    utils_init("svn-log");

    /* svn log <forwarded args...> */
    char **av = xmalloc(sizeof(char *) * (argc + 2));
    int k = 0;
    av[k++] = "svn";
    av[k++] = "log";
    for (int i = 1; i < argc; i++)
        av[k++] = argv[i];
    av[k] = NULL;

    return proc_run_paged(av);
}
