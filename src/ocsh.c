/*
 * ocsh - Mini-shell en C
 * Compilation : gcc -Wall -Wextra -std=c11 -o ocsh ocsh.c
 *
 * Fonctionnalités :
 *  - exécution de commandes (fork / execvp)
 *  - pipes            : cmd1 | cmd2 | cmd3
 *  - redirections     : < fichier, > fichier, >> fichier
 *  - séquences        : cmd1 ; cmd2
 *  - arrière-plan     : cmd &
 *  - quotes           : 'littéral' et "avec $variables"
 *  - variables        : $VAR, $?, ~
 *  - builtins         : cd, pwd, exit, export, unset, help
 *  - signaux          : Ctrl-C n'arrête pas le shell, Ctrl-D quitte
 */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_CMDS 32

/* Types de jetons : 0 = mot, sinon le caractère d'opérateur ('A' = >>) */
typedef struct {
    char *s;
    int op;
} Tok;

typedef struct {
    char **argv;
    int argc;
    char *in;
    char *out;
    int append;
} Cmd;

typedef struct {
    Cmd cmds[MAX_CMDS];
    int n;
    int bg;
} Pipeline;

static int last_status = 0;

/* ---------- Buffer dynamique ---------- */

typedef struct {
    char *d;
    size_t len, cap;
} Buf;

static void buf_add(Buf *b, char c) {
    if (b->len + 2 > b->cap) {
        b->cap = b->cap ? b->cap * 2 : 32;
        b->d = realloc(b->d, b->cap);
        if (!b->d) { perror("realloc"); exit(1); }
    }
    b->d[b->len++] = c;
    b->d[b->len] = '\0';
}

static void buf_str(Buf *b, const char *s) {
    for (; *s; s++) buf_add(b, *s);
}

/* ---------- Lexer ---------- */

static void expand_var(const char *line, size_t *i, Buf *b) {
    /* line[*i] == '$' */
    char c = line[*i + 1];
    if (c == '?') {
        char tmp[16];
        snprintf(tmp, sizeof tmp, "%d", last_status);
        buf_str(b, tmp);
        *i += 2;
    } else if (isalpha((unsigned char)c) || c == '_') {
        size_t j = *i + 1;
        char name[256];
        size_t k = 0;
        while ((isalnum((unsigned char)line[j]) || line[j] == '_') && k < sizeof name - 1)
            name[k++] = line[j++];
        name[k] = '\0';
        const char *v = getenv(name);
        if (v) buf_str(b, v);
        *i = j;
    } else {
        buf_add(b, '$');
        (*i)++;
    }
}

/* Retourne le nombre de jetons, ou -1 en cas d'erreur de syntaxe. */
static int tokenize(const char *line, Tok **out) {
    Tok *toks = NULL;
    int n = 0, cap = 0;
    size_t i = 0;

#define PUSH(str, o)                                              \
    do {                                                          \
        if (n == cap) {                                           \
            cap = cap ? cap * 2 : 16;                             \
            toks = realloc(toks, cap * sizeof(Tok));              \
            if (!toks) { perror("realloc"); exit(1); }            \
        }                                                         \
        toks[n].s = (str);                                        \
        toks[n].op = (o);                                         \
        n++;                                                      \
    } while (0)

    while (line[i]) {
        if (isspace((unsigned char)line[i])) { i++; continue; }

        char c = line[i];
        if (c == '|' || c == '<' || c == '&' || c == ';') {
            PUSH(NULL, c);
            i++;
            continue;
        }
        if (c == '>') {
            if (line[i + 1] == '>') { PUSH(NULL, 'A'); i += 2; }
            else { PUSH(NULL, '>'); i++; }
            continue;
        }

        /* Mot */
        Buf b = {0};
        buf_add(&b, '\0'); b.len = 0;           /* garantit un buffer non NULL */
        while (line[i] && !isspace((unsigned char)line[i]) &&
               !strchr("|<>&;", line[i])) {
            if (line[i] == '\'') {
                i++;
                while (line[i] && line[i] != '\'') buf_add(&b, line[i++]);
                if (!line[i]) { fprintf(stderr, "ocsh: quote ' non fermée\n"); goto fail; }
                i++;
            } else if (line[i] == '"') {
                i++;
                while (line[i] && line[i] != '"') {
                    if (line[i] == '\\' && (line[i + 1] == '"' || line[i + 1] == '\\' ||
                                             line[i + 1] == '$')) {
                        buf_add(&b, line[i + 1]);
                        i += 2;
                    } else if (line[i] == '$') {
                        expand_var(line, &i, &b);
                    } else {
                        buf_add(&b, line[i++]);
                    }
                }
                if (!line[i]) { fprintf(stderr, "ocsh: quote \" non fermée\n"); goto fail; }
                i++;
            } else if (line[i] == '\\' && line[i + 1]) {
                buf_add(&b, line[i + 1]);
                i += 2;
            } else if (line[i] == '$') {
                expand_var(line, &i, &b);
            } else if (line[i] == '~' && b.len == 0 &&
                       (line[i + 1] == '\0' || line[i + 1] == '/' ||
                        isspace((unsigned char)line[i + 1]))) {
                const char *h = getenv("HOME");
                buf_str(&b, h ? h : "~");
                i++;
            } else {
                buf_add(&b, line[i++]);
            }
        }
        PUSH(b.d, 0);
    }
    *out = toks;
    return n;

fail:
    for (int k = 0; k < n; k++) free(toks[k].s);
    free(toks);
    return -1;
#undef PUSH
}

/* ---------- Parser ---------- */

static void free_pipeline(Pipeline *p) {
    for (int i = 0; i < p->n; i++) free(p->cmds[i].argv);
    p->n = 0;
}

/*
 * Analyse un pipeline à partir de toks[*pos].
 * Retourne 1 si OK, 0 si pipeline vide, -1 si erreur de syntaxe.
 * Les chaînes restent possédées par le tableau de jetons.
 */
static int parse_pipeline(Tok *toks, int n, int *pos, Pipeline *p) {
    memset(p, 0, sizeof *p);
    p->n = 1;
    Cmd *cur = &p->cmds[0];
    cur->argv = calloc(n + 1, sizeof(char *));
    int any = 0;

    for (; *pos < n; (*pos)++) {
        Tok *t = &toks[*pos];
        if (t->op == 0) {
            cur->argv[cur->argc++] = t->s;
            any = 1;
        } else if (t->op == '<' || t->op == '>' || t->op == 'A') {
            if (*pos + 1 >= n || toks[*pos + 1].op != 0) {
                fprintf(stderr, "ocsh: erreur de syntaxe près d'une redirection\n");
                goto err;
            }
            char *file = toks[++(*pos)].s;
            if (t->op == '<') cur->in = file;
            else { cur->out = file; cur->append = (t->op == 'A'); }
            any = 1;
        } else if (t->op == '|') {
            if (cur->argc == 0 || p->n == MAX_CMDS) {
                fprintf(stderr, "ocsh: erreur de syntaxe près de '|'\n");
                goto err;
            }
            cur = &p->cmds[p->n++];
            cur->argv = calloc(n + 1, sizeof(char *));
        } else if (t->op == '&') {
            p->bg = 1;
            (*pos)++;
            break;
        } else if (t->op == ';') {
            (*pos)++;
            break;
        }
    }
    if (!any) { free_pipeline(p); return 0; }
    if (cur->argc == 0) {
        fprintf(stderr, "ocsh: commande manquante\n");
        goto err;
    }
    return 1;
err:
    free_pipeline(p);
    return -1;
}

/* ---------- Builtins ---------- */

static int is_builtin(const char *s) {
    static const char *names[] = {"cd", "pwd", "exit", "export", "unset", "help", NULL};
    for (int i = 0; names[i]; i++)
        if (strcmp(s, names[i]) == 0) return 1;
    return 0;
}

static int run_builtin(Cmd *c) {
    char **a = c->argv;
    if (strcmp(a[0], "cd") == 0) {
        const char *target = a[1];
        char old[4096];
        if (!getcwd(old, sizeof old)) old[0] = '\0';
        if (!target) target = getenv("HOME");
        else if (strcmp(target, "-") == 0) {
            target = getenv("OLDPWD");
            if (target) puts(target);
        }
        if (!target || chdir(target) != 0) {
            fprintf(stderr, "ocsh: cd: %s: %s\n", target ? target : "(null)", strerror(errno));
            return 1;
        }
        setenv("OLDPWD", old, 1);
        char cwd[4096];
        if (getcwd(cwd, sizeof cwd)) setenv("PWD", cwd, 1);
        return 0;
    }
    if (strcmp(a[0], "pwd") == 0) {
        char cwd[4096];
        if (!getcwd(cwd, sizeof cwd)) { perror("pwd"); return 1; }
        puts(cwd);
        return 0;
    }
    if (strcmp(a[0], "exit") == 0) {
        int code = a[1] ? atoi(a[1]) : last_status;
        exit(code);
    }
    if (strcmp(a[0], "export") == 0) {
        for (int i = 1; i < c->argc; i++) {
            char *eq = strchr(a[i], '=');
            if (!eq) continue;
            *eq = '\0';
            setenv(a[i], eq + 1, 1);
            *eq = '=';
        }
        return 0;
    }
    if (strcmp(a[0], "unset") == 0) {
        for (int i = 1; i < c->argc; i++) unsetenv(a[i]);
        return 0;
    }
    if (strcmp(a[0], "help") == 0) {
        puts("ocsh - builtins : cd [dir|-], pwd, exit [n], export VAR=val, unset VAR, help\n"
             "Opérateurs : |  <  >  >>  ;  &   Variables : $VAR $?");
        return 0;
    }
    return 1;
}

/* ---------- Exécution ---------- */

static void setup_redirs(Cmd *c) {
    if (c->in) {
        int fd = open(c->in, O_RDONLY);
        if (fd < 0) { fprintf(stderr, "ocsh: %s: %s\n", c->in, strerror(errno)); _exit(1); }
        dup2(fd, STDIN_FILENO);
        close(fd);
    }
    if (c->out) {
        int flags = O_WRONLY | O_CREAT | (c->append ? O_APPEND : O_TRUNC);
        int fd = open(c->out, flags, 0644);
        if (fd < 0) { fprintf(stderr, "ocsh: %s: %s\n", c->out, strerror(errno)); _exit(1); }
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }
}

static void execute(Pipeline *p) {
    /* Builtin seul, sans redirection : exécuté dans le shell lui-même */
    if (p->n == 1 && !p->bg && is_builtin(p->cmds[0].argv[0]) &&
        !p->cmds[0].in && !p->cmds[0].out) {
        last_status = run_builtin(&p->cmds[0]);
        return;
    }

    pid_t pids[MAX_CMDS];
    int prev_fd = -1;

    for (int i = 0; i < p->n; i++) {
        int fds[2] = {-1, -1};
        if (i < p->n - 1 && pipe(fds) < 0) {
            perror("ocsh: pipe");
            last_status = 1;
            break;
        }

        pid_t pid = fork();
        if (pid < 0) {
            perror("ocsh: fork");
            last_status = 1;
            break;
        }
        if (pid == 0) {
            signal(SIGINT, p->bg ? SIG_IGN : SIG_DFL);
            signal(SIGQUIT, SIG_DFL);
            if (p->bg && prev_fd < 0) {
                int dn = open("/dev/null", O_RDONLY);
                if (dn >= 0) { dup2(dn, STDIN_FILENO); close(dn); }
            }
            if (prev_fd >= 0) { dup2(prev_fd, STDIN_FILENO); close(prev_fd); }
            if (fds[1] >= 0) { dup2(fds[1], STDOUT_FILENO); close(fds[0]); close(fds[1]); }
            setup_redirs(&p->cmds[i]);
            if (is_builtin(p->cmds[i].argv[0])) _exit(run_builtin(&p->cmds[i]));
            execvp(p->cmds[i].argv[0], p->cmds[i].argv);
            fprintf(stderr, "ocsh: %s: %s\n", p->cmds[i].argv[0],
                    errno == ENOENT ? "commande introuvable" : strerror(errno));
            _exit(errno == ENOENT ? 127 : 126);
        }
        pids[i] = pid;
        if (prev_fd >= 0) close(prev_fd);
        if (fds[1] >= 0) close(fds[1]);
        prev_fd = fds[0];
    }
    if (prev_fd >= 0) close(prev_fd);

    if (p->bg) {
        printf("[bg] pid %d\n", (int)pids[p->n - 1]);
        return;
    }
    for (int i = 0; i < p->n; i++) {
        int st;
        if (pids[i] <= 0) continue;
        while (waitpid(pids[i], &st, 0) < 0 && errno == EINTR) {}
        if (i == p->n - 1) {
            if (WIFEXITED(st)) last_status = WEXITSTATUS(st);
            else if (WIFSIGNALED(st)) {
                last_status = 128 + WTERMSIG(st);
                if (WTERMSIG(st) == SIGINT) putchar('\n');
            }
        }
    }
}

static void reap_background(void) {
    int st;
    pid_t pid;
    while ((pid = waitpid(-1, &st, WNOHANG)) > 0)
        printf("[bg] pid %d terminé\n", (int)pid);
}

/* ---------- Boucle principale ---------- */

static void run_segment(const char *line) {
    Tok *toks = NULL;
    int n = tokenize(line, &toks);
    if (n <= 0) { free(toks); return; }

    int pos = 0;
    while (pos < n) {
        Pipeline p;
        int r = parse_pipeline(toks, n, &pos, &p);
        if (r < 0) { last_status = 2; break; }
        if (r == 0) continue;
        execute(&p);
        free_pipeline(&p);
    }
    for (int i = 0; i < n; i++) free(toks[i].s);
    free(toks);
}

/* Découpe la ligne sur les ';' hors quotes, pour que $? et les variables
 * soient développés commande après commande. */
static void run_line(const char *line) {
    char *copy = strdup(line);
    if (!copy) return;
    char quote = 0;
    char *start = copy;
    for (char *p = copy;; p++) {
        if (*p == '\\' && quote != '\'' && p[1]) { p++; continue; }
        if (quote) { if (*p == quote) quote = 0; }
        else if (*p == '\'' || *p == '"') quote = *p;
        if ((*p == ';' && !quote) || *p == '\0') {
            char end = *p;
            *p = '\0';
            run_segment(start);
            if (!end) break;
            start = p + 1;
        }
    }
    free(copy);
}

int main(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = SIG_IGN;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGQUIT, &sa, NULL);

    char *line = NULL;
    size_t cap = 0;
    int interactive = isatty(STDIN_FILENO);

    for (;;) {
        reap_background();
        if (interactive) {
            char cwd[4096];
            if (!getcwd(cwd, sizeof cwd)) strcpy(cwd, "?");
            printf("ocsh:%s$ ", cwd);
            fflush(stdout);
        }
        ssize_t r = getline(&line, &cap, stdin);
        if (r < 0) {
            if (interactive) putchar('\n');
            break;
        }
        run_line(line);
    }
    free(line);
    return last_status;
}
