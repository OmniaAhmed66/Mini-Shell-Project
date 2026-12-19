/*
 * Operating Systems - Final Project: Mini Shell
 * executor.c: runs the command table.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <sys/types.h>
#include <glob.h>

#include "command.h"

void log_init(void);
int yyparse(void);
//Ahmed hany
/* ================================================================== */
/* PART 2 - Execute the command table                                  */
/* ================================================================== */

void command_execute(Command *c)
{
    /* Empty line: nothing to do. */
    if (c->count == 0) {
        prompt();
        return;
    }

    command_print(c);

    /* Built-in commands */
    if (handle_builtin(c)) {
        command_clear(c);
        prompt();
        return;
    }

    int prev_read = -1;
    pid_t last_pid = -1;

    for (int i = 0; i < c->count; i++) {

        int pipefd[2] = {-1, -1};

        /* Create pipe if this is not the last command */
        if (i < c->count - 1) {
            if (pipe(pipefd) == -1) {
                perror("pipe");
                break;
            }
        }

        fflush(NULL);

        pid_t pid = fork();

        if (pid < 0) {
            perror("fork");

            if (pipefd[0] != -1)
                close(pipefd[0]);

            if (pipefd[1] != -1)
                close(pipefd[1]);

            break;
        }

        if (pid == 0) {

            /* Input: previous pipe */
            if (prev_read != -1) {
                dup2(prev_read, STDIN_FILENO);
            }

            /* Output: next pipe */
            if (pipefd[1] != -1) {
                dup2(pipefd[1], STDOUT_FILENO);
            }

            /* Close unused pipe descriptors */
            if (prev_read != -1)
                close(prev_read);

            if (pipefd[0] != -1)
                close(pipefd[0]);

            if (pipefd[1] != -1)
                close(pipefd[1]);

            /* Input redirection */
            if (i == 0 && c->in_file != NULL) {
                int fd = open_input_file(c->in_file);

                if (fd == -1)
                    exit(1);

                dup2(fd, STDIN_FILENO);
                close(fd);
            }

            /* Output redirection */
            if (i == c->count - 1 && c->out_file != NULL) {
                int fd = open_output_file(c->out_file, c->append);

                if (fd == -1)
                    exit(1);

                dup2(fd, STDOUT_FILENO);
                close(fd);
            }

            /* Error redirection */
            if (c->err_file != NULL) {
                int fd = open_output_file(c->err_file, c->append);

                if (fd == -1)
                    exit(1);

                dup2(fd, STDERR_FILENO);
                close(fd);
            }

            /* Execute command */
            exec_simple_command(c->cmds[i]);
        }

        /* Parent process */
        last_pid = pid;

        if (prev_read != -1)
            close(prev_read);

        if (pipefd[1] != -1)
            close(pipefd[1]);

        prev_read = pipefd[0];
    }

    /* Close remaining pipe read end */
    if (prev_read != -1)
        close(prev_read);

    /* Wait for the last command if foreground */
    if (!c->background && last_pid > 0) {
        int status;
        pid_t result;

        do {
            result = waitpid(last_pid, &status, 0);
        } while (result == -1 && errno == EINTR);

        if (result == last_pid)
            log_child_exit(last_pid, status);
    }

    command_clear(c);
    prompt();
}

/* ================================================================== */
/* PART 3 - Built-in commands                                          */
/* ================================================================== */

int handle_builtin(Command *c)
{
    char **args = c->cmds[0]->args;

    /* exit command */
    if (strcmp(args[0], "exit") == 0) {
        printf("Good bye!!\n");
        exit(0);
    }

    /* cd command */
    if (strcmp(args[0], "cd") == 0) {

        char *dir = args[1];

        if (dir == NULL)
            dir = getenv("HOME");

        if (dir == NULL) {
            fprintf(stderr, "cd: HOME not set\n");
        }
        else if (chdir(dir) == -1) {
            perror("cd");
        }

        return 1;
    }

    return 0;
}

/* ================================================================== */
/* PART 3 - Signals                                                    */
/* ================================================================== */

static void sigchld_handler(int sig)
{
    (void)sig;

    int saved_errno = errno;
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        log_child_exit(pid, status);
    }

    errno = saved_errno;
}

void setup_signals(void)
{
    /* Ignore Ctrl-C in the shell */
    signal(SIGINT, SIG_IGN);

    /* Handle finished child processes */
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));

    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;

    if (sigaction(SIGCHLD, &sa, NULL) == -1) {
        perror("sigaction");
    }
}

/* ================================================================== */
/* BONUS - Wildcards                                                   */
/* ================================================================== */

void add_arg_with_wildcards(SimpleCommand *sc, char *arg)
{
    if (strchr(arg, '*') == NULL &&
        strchr(arg, '?') == NULL) {

        simple_command_add_arg(sc, arg);
        return;
    }

    glob_t matches;

    memset(&matches, 0, sizeof(matches));

    int result = glob(arg, 0, NULL, &matches);

    if (result == 0 && matches.gl_pathc > 0) {

        for (size_t i = 0; i < matches.gl_pathc; i++) {
            simple_command_add_arg(
                sc,
                strdup(matches.gl_pathv[i])
            );
        }

        free(arg);
    }
    else {
        /* No matches: keep original argument */
        simple_command_add_arg(sc, arg);
    }

    globfree(&matches);
}

/* ================================================================== */

int main(void)
{
    log_init();
    setup_signals();
    prompt();
    yyparse();
    printf("\nGood bye!!\n");
    return 0;
}
