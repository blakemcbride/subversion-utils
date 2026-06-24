/*
 * utils.c — cross-platform helper layer for the svn-* tools.
 *
 * This is the ONE file that knows about the operating system. Everything
 * platform-specific is confined to the #ifdef _WIN32 / #else block near the
 * bottom (process spawning, the UTF-8 console, getcwd, is_dir, paging). The
 * command programs (svn-branch.c, svn-diff.c, …) include only utils.h and
 * contain no platform code.
 *
 * Compile-tested: the POSIX path (Linux/macOS) with cc -Wall -Wextra. The
 * Windows path is written but builds only under MinGW-w64 / MSVC on Windows —
 * it is the part that still needs a real Windows build to verify.
 */

#if !defined(_WIN32)
#  define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>

#ifdef _WIN32
#  include <windows.h>
#  include <direct.h>
#  include <io.h>
#else
#  include <unistd.h>
#  include <fcntl.h>
#  include <sys/wait.h>
#  include <sys/stat.h>
#endif

#include "utils.h"

/* ======================================================================
 *  Common: error + memory  (identical on every platform)
 * ====================================================================== */

static const char *g_prog = "svn-tool";

void die(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "%s: ", g_prog);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(1);
}

void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p)
        die("out of memory");
    return p;
}

void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n ? n : 1);
    if (!q)
        die("out of memory");
    return q;
}

char *xstrdup(const char *s) {
    size_t n = strlen(s) + 1;
    char *r = xmalloc(n);
    memcpy(r, s, n);
    return r;
}

/* ======================================================================
 *  Common: strings
 * ====================================================================== */

char *str_fmt(const char *fmt, ...) {
    va_list ap, ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n < 0)
        die("vsnprintf failed");
    char *s = xmalloc((size_t)n + 1);
    vsnprintf(s, (size_t)n + 1, fmt, ap2);
    va_end(ap2);
    return s;
}

char *str_join(const char *a, const char *b) {
    return str_fmt("%s/%s", a, b);
}

/* Mirror bash ${s%%sep*}: prefix of s before the first `sep`, or all of s. */
char *str_before(const char *s, const char *sep) {
    const char *p = strstr(s, sep);
    size_t n = p ? (size_t)(p - s) : strlen(s);
    char *r = xmalloc(n + 1);
    memcpy(r, s, n);
    r[n] = '\0';
    return r;
}

int str_has_prefix(const char *s, const char *prefix) {
    return strncmp(s, prefix, strlen(prefix)) == 0;
}

int str_has_suffix(const char *s, const char *suffix) {
    size_t ls = strlen(s), lf = strlen(suffix);
    return lf <= ls && memcmp(s + ls - lf, suffix, lf) == 0;
}

char **str_split_lines(const char *s, int *n_out) {
    char *dup = xstrdup(s);
    int cap = 16, n = 0;
    char **arr = xmalloc(sizeof(char *) * cap);
    for (char *tok = strtok(dup, "\n"); tok; tok = strtok(NULL, "\n")) {
        size_t L = strlen(tok);
        while (L > 0 && tok[L - 1] == '\r')
            tok[--L] = '\0';
        if (n == cap) {
            cap *= 2;
            arr = xrealloc(arr, sizeof(char *) * cap);
        }
        arr[n++] = tok;
    }
    *n_out = n;
    return arr;
}

/* ======================================================================
 *  Common: purpose-built matchers (these replace POSIX regex entirely)
 * ====================================================================== */

/* True if `comp` appears in url followed by '/' or end — i.e. bash `comp(/|$)`. */
int path_has_component(const char *url, const char *comp) {
    size_t cl = strlen(comp);
    for (const char *p = strstr(url, comp); p; p = strstr(p + 1, comp)) {
        char after = p[cl];
        if (after == '/' || after == '\0')
            return 1;
    }
    return 0;
}

/* Segment that follows "comp/" — i.e. bash `comp/([^/]+)` — or NULL. */
char *path_component_after(const char *url, const char *comp) {
    char *needle = str_fmt("%s/", comp);
    const char *p = strstr(url, needle);
    size_t skip = strlen(needle);
    free(needle);
    if (!p)
        return NULL;
    p += skip;
    const char *e = strchr(p, '/');
    size_t n = e ? (size_t)(e - p) : strlen(p);
    if (n == 0)
        return NULL;
    char *r = xmalloc(n + 1);
    memcpy(r, p, n);
    r[n] = '\0';
    return r;
}

/* ^[A-Za-z0-9._-]+$ */
int is_simple_name(const char *s) {
    if (!*s)
        return 0;
    for (; *s; s++) {
        char c = *s;
        int ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                 (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (!ok)
            return 0;
    }
    return 1;
}

/* One or more is_simple_name segments joined by '/', with no empty segments and
 * no "." or ".." — a safe relative path that cannot escape its base when
 * appended to a URL (no leading '/', no "..", no embedded "//"). */
int is_valid_path(const char *s) {
    if (!*s)
        return 0;
    for (const char *seg = s;;) {
        const char *slash = strchr(seg, '/');
        size_t len = slash ? (size_t)(slash - seg) : strlen(seg);
        if (len == 0)
            return 0;
        char *part = xmalloc(len + 1);
        memcpy(part, seg, len);
        part[len] = '\0';
        int ok = is_simple_name(part) && strcmp(part, ".") != 0 && strcmp(part, "..") != 0;
        free(part);
        if (!ok)
            return 0;
        if (!slash)
            return 1;
        seg = slash + 1;
    }
}

/* ======================================================================
 *  Common: console input
 * ====================================================================== */

int confirm(const char *prompt) {
    fputs(prompt, stdout);
    fflush(stdout);
    char line[256];
    if (!fgets(line, sizeof line, stdin))
        return 0;
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r' ||
                     line[n - 1] == ' '  || line[n - 1] == '\t'))
        line[--n] = '\0';
    return strcmp(line, "y") == 0 || strcmp(line, "Y") == 0;
}

/* ======================================================================
 *  Platform-specific: process spawning, paging, console init, fs queries
 * ====================================================================== */

#ifdef _WIN32
/* ----------------------------- Windows ------------------------------ */

/* A tiny growable string buffer, used only to build the command line. */
typedef struct { char *p; size_t len, cap; } sbuf;
static void sb_ch(sbuf *s, char c) {
    if (s->len + 1 >= s->cap) {
        s->cap = s->cap ? s->cap * 2 : 64;
        s->p = xrealloc(s->p, s->cap);
    }
    s->p[s->len++] = c;
    s->p[s->len] = '\0';
}
static void sb_str(sbuf *s, const char *t) {
    for (; *t; t++)
        sb_ch(s, *t);
}

/* Quote one argument per the Windows CommandLineToArgvW rules
 * (see "Everyone quotes command line arguments the wrong way"). */
static void argv_quote(sbuf *sb, const char *arg) {
    int needs = (arg[0] == '\0');
    for (const char *p = arg; *p && !needs; p++)
        if (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\v' || *p == '"')
            needs = 1;
    if (!needs) {
        sb_str(sb, arg);
        return;
    }
    sb_ch(sb, '"');
    for (const char *p = arg;;) {
        unsigned nbs = 0;
        while (*p == '\\') {
            nbs++;
            p++;
        }
        if (*p == '\0') {
            for (unsigned i = 0; i < 2 * nbs; i++)
                sb_ch(sb, '\\');
            break;
        } else if (*p == '"') {
            for (unsigned i = 0; i < 2 * nbs + 1; i++)
                sb_ch(sb, '\\');
            sb_ch(sb, '"');
        } else {
            for (unsigned i = 0; i < nbs; i++)
                sb_ch(sb, '\\');
            sb_ch(sb, *p);
        }
        p++;
    }
    sb_ch(sb, '"');
}

static char *build_cmdline(char *const argv[]) {
    sbuf sb = {0};
    for (int i = 0; argv[i]; i++) {
        if (i)
            sb_ch(&sb, ' ');
        argv_quote(&sb, argv[i]);
    }
    return sb.p ? sb.p : xstrdup("");
}

/* Resolve a bare program name (e.g. "svn") to its full path on PATH.
 *
 * CreateProcess with a NULL application name does not search PATH or apply
 * PATHEXT the way a shell does, so a bare "svn" yields ERROR_FILE_NOT_FOUND.
 * SearchPath honours PATH and appends ".exe" when no extension is present.
 * Returns a pointer to a static buffer, or NULL to let CreateProcess try the
 * command line's first token unchanged (e.g. when an explicit path is given). */
static const char *resolve_prog(const char *prog) {
    static char full[1024];
    if (strpbrk(prog, "\\/:"))
        return prog;          /* already a path */
    DWORD n = SearchPathA(NULL, prog, ".exe", (DWORD)sizeof full, full, NULL);
    return (n > 0 && n < sizeof full) ? full : NULL;
}

static int win_spawn(char *const argv[], int silence_out, int silence_err, char **capture) {
    char *cmd = build_cmdline(argv);
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE rd = NULL, wr = NULL, nul = INVALID_HANDLE_VALUE;

    STARTUPINFOA si;
    ZeroMemory(&si, sizeof si);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput  = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError  = GetStdHandle(STD_ERROR_HANDLE);

    if (silence_out || silence_err)
        nul = CreateFileA("NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                          &sa, OPEN_EXISTING, 0, NULL);
    if (capture) {
        if (!CreatePipe(&rd, &wr, &sa, 0))
            die("CreatePipe failed");
        SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);  /* keep read end private */
        si.hStdOutput = wr;
    } else if (silence_out && nul != INVALID_HANDLE_VALUE) {
        si.hStdOutput = nul;
    }
    if (silence_err && nul != INVALID_HANDLE_VALUE)
        si.hStdError = nul;

    const char *app = resolve_prog(argv[0]);
    PROCESS_INFORMATION pi;
    if (!CreateProcessA(app, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
        die("could not run '%s' (CreateProcess error %lu)",
            argv[0], (unsigned long)GetLastError());
    if (wr)
        CloseHandle(wr);  /* parent never writes the pipe */

    if (capture) {
        sbuf sb = {0};
        char tmp[4096];
        DWORD got;
        while (ReadFile(rd, tmp, sizeof tmp, &got, NULL) && got > 0)
            for (DWORD i = 0; i < got; i++)
                sb_ch(&sb, tmp[i]);
        CloseHandle(rd);
        size_t len = sb.len;
        while (len > 0 && (sb.p[len - 1] == '\n' || sb.p[len - 1] == '\r'))
            len--;
        if (sb.p)
            sb.p[len] = '\0';
        *capture = sb.p ? sb.p : xstrdup("");
    }

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    if (nul != INVALID_HANDLE_VALUE)
        CloseHandle(nul);
    free(cmd);
    return (int)code;
}

int proc_run(char *const argv[])                 { return win_spawn(argv, 0, 0, NULL); }
int proc_capture(char *const argv[], char **out) { return win_spawn(argv, 0, 1, out); }
int proc_succeeds(char *const argv[])            { return win_spawn(argv, 1, 1, NULL) == 0; }

/* Windows: `less` is rarely present and `more` ignores the -F/-R/-S flags, so
 * we do not page here — output goes straight to the console. Pipe to a pager
 * manually if you want one. */
int proc_run_paged(char *const argv[]) { return proc_run(argv); }

void utils_init(const char *progname) {
    if (progname)
        g_prog = progname;
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
}

char *current_dir(void) {
    char *b = _getcwd(NULL, 0);   /* MS extension: allocates the buffer */
    if (!b)
        die("getcwd failed");
    return b;
}

int is_dir(const char *path) {
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

#else
/* ------------------------------ POSIX ------------------------------- */

/* One spawn primitive; the three public entry points are thin wrappers.
 * No shell, so argv is passed straight to execvp — zero quoting concerns. */
static int spawn_wait(char *const argv[], int silence_out, int silence_err, char **capture) {
    int fds[2] = { -1, -1 };
    if (capture && pipe(fds) != 0)
        die("pipe failed");

    pid_t pid = fork();
    if (pid < 0)
        die("fork failed");
    if (pid == 0) {
        if (capture) {
            dup2(fds[1], STDOUT_FILENO);
            close(fds[0]);
            close(fds[1]);
        }
        if (silence_out || silence_err) {
            int dn = open("/dev/null", O_WRONLY);
            if (dn >= 0) {
                if (silence_out && !capture)
                    dup2(dn, STDOUT_FILENO);
                if (silence_err)
                    dup2(dn, STDERR_FILENO);
                close(dn);
            }
        }
        execvp(argv[0], argv);
        _exit(127);
    }

    if (capture) {
        close(fds[1]);
        size_t cap = 4096, len = 0;
        char *buf = xmalloc(cap);
        ssize_t n;
        while ((n = read(fds[0], buf + len, cap - len)) > 0) {
            len += (size_t)n;
            if (len == cap) {
                cap *= 2;
                buf = xrealloc(buf, cap);
            }
        }
        close(fds[0]);
        while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
            len--;
        buf[len] = '\0';
        *capture = buf;
    }

    int st;
    waitpid(pid, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : 1;
}

int proc_run(char *const argv[])                 { return spawn_wait(argv, 0, 0, NULL); }
int proc_capture(char *const argv[], char **out) { return spawn_wait(argv, 0, 1, out); }
int proc_succeeds(char *const argv[])            { return spawn_wait(argv, 1, 1, NULL) == 0; }

/* Page the command's stdout through `less -F -R -S` when stdout is a terminal,
 * exactly like the original Bash wrappers; otherwise run it directly. */
int proc_run_paged(char *const argv[]) {
    if (!isatty(STDOUT_FILENO))
        return proc_run(argv);

    int fds[2];
    if (pipe(fds) != 0)
        die("pipe failed");

    pid_t cmd = fork();
    if (cmd < 0)
        die("fork failed");
    if (cmd == 0) {                       /* writer: the svn command */
        dup2(fds[1], STDOUT_FILENO);
        close(fds[0]);
        close(fds[1]);
        execvp(argv[0], argv);
        _exit(127);
    }

    pid_t pager = fork();
    if (pager < 0)
        die("fork failed");
    if (pager == 0) {                     /* reader: the pager */
        dup2(fds[0], STDIN_FILENO);
        close(fds[0]);
        close(fds[1]);
        char *less[] = { "less", "-F", "-R", "-S", NULL };
        execvp("less", less);
        char *cat[] = { "cat", NULL };    /* fallback if less is absent */
        execvp("cat", cat);
        _exit(127);
    }

    close(fds[0]);
    close(fds[1]);
    int st;
    waitpid(cmd, &st, 0);
    waitpid(pager, NULL, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : 1;
}

void utils_init(const char *progname) {
    if (progname)
        g_prog = progname;   /* terminals are UTF-8 already */
}

char *current_dir(void) {
    size_t n = 4096;
    char *b = xmalloc(n);
    while (!getcwd(b, n)) {
        if (errno != ERANGE)
            die("getcwd failed");
        n *= 2;
        b = xrealloc(b, n);
    }
    return b;
}

int is_dir(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

#endif /* _WIN32 */
