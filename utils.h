/*
 * utils.h — small cross-platform helper layer for the svn-* tools.
 *
 * Every platform #ifdef lives in utils.c. Command programs include this
 * header and stay completely platform-agnostic: no fork/CreateProcess, no
 * /dev/null vs NUL, no regex, no manual buffer juggling.
 */
#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>

/* ---- error + memory ---- */
void  die(const char *fmt, ...);   /* prints "<progname>: …" to stderr, exit(1) */
void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);

/* One-time setup. Records the program name for die() and, on Windows, switches
 * the console to UTF-8 so the ✅/🧾 output renders correctly. */
void  utils_init(const char *progname);

/* ---- subprocess: THE portability core ----
 * argv is NULL-terminated; argv[0] is the program, looked up on PATH.
 * No shell is involved, so argument quoting is handled internally per-OS. */
int   proc_run(char *const argv[]);                  /* inherit stdio; returns exit code */
int   proc_capture(char *const argv[], char **out);  /* capture stdout (trimmed); stderr discarded */
int   proc_succeeds(char *const argv[]);             /* run silent; 1 if it exits 0 */
int   proc_run_paged(char *const argv[]);            /* like proc_run, but page through `less` on a TTY */

/* ---- strings (the other half of the cleanup) ---- */
char  *str_fmt(const char *fmt, ...);                /* asprintf-style; returns malloc'd */
char  *str_join(const char *a, const char *b);       /* a + "/" + b */
char  *str_before(const char *s, const char *sep);   /* bash ${s%%sep*} */
int    str_has_prefix(const char *s, const char *prefix);
int    str_has_suffix(const char *s, const char *suffix);
char **str_split_lines(const char *s, int *n_out);   /* malloc'd array, trailing \r stripped */

/* ---- purpose-built matchers that REPLACE regex entirely ---- */
int   path_has_component(const char *url, const char *comp);   /* "comp" followed by '/' or end */
char *path_component_after(const char *url, const char *comp); /* segment after "comp/" or NULL */
int   is_simple_name(const char *s);                 /* ^[A-Za-z0-9._-]+$ */
int   is_valid_path(const char *s);                  /* is_simple_name segments joined by '/'; no "." ".." or empty */

/* ---- filesystem + console ---- */
char *current_dir(void);             /* portable getcwd; returns malloc'd */
int   is_dir(const char *path);      /* 1 if path is a directory */
int   confirm(const char *prompt);   /* prompt, read a line; y/Y -> 1 */

#endif /* UTILS_H */
