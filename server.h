/* What the server and the terminal code say to each other. */
#ifndef UNDER_SERVER_H
#define UNDER_SERVER_H

#include <sys/select.h>
#include <sys/types.h>
#include <time.h>

/* non-zero while the process is an underterm server */
extern int server_active;

/* per-terminal context, set before underterm_term_main runs in it */
extern char *term_cwd;
extern char **term_env;
extern int term_envc;
extern char *term_shell;

/* wlcode.c */
int underterm_term_main(int, char *[]);
void term_server_cleanup(void);

/* term.c */
void term_server_shutdown(void);

/* server.c */
int server_main(const char *);
int server_pselect(int, fd_set *, fd_set *, const struct timespec *);
void server_term_exit(int) __attribute__((noreturn));
void server_child_pid(pid_t);
int server_child_gone(void);
int server_child_code(void);

#endif
