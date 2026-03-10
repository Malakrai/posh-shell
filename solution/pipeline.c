#include "posh.h"
#include "pipeline.h"
#include "dynamic_array.h"
#include "utils.h"
#include "hash_map.h"

#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

extern HashMap *alias_hm;

int is_blank(char *c)
{
    while (*c != '\0')
    {
        if (*c != ' ') return 0;
        c++;
    }
    return 1;
}

void execute_pipeline(char *cmdline)
{
    /* --- Split cmdline by '|' into segments --- */
    DynamicArray *da = da_create(1);
    char *token = strtok(cmdline, "|");
    while (token != NULL)
    {
        if (is_blank(token))
        {
            posh_warn(EMPTY_PIPE_SEGMENT);
            da_free(da);
            return;
        }
        da_put(da, token);
        token = strtok(NULL, "|");
    }

    int n = (int)da->size;
    if (n == 0) { da_free(da); return; }

    /* --- Parse each segment into argv --- */
    char ***argvs = malloc(n * sizeof(char **));
    int *argcs   = malloc(n * sizeof(int));
    if (!argvs || !argcs)
    {
        perror("malloc");
        da_free(da);
        free(argvs); free(argcs);
        return;
    }

    for (int i = 0; i < n; i++)
    {
        argvs[i] = malloc((MAX_ARGS + 1) * sizeof(char *));
        if (!argvs[i]) { perror("malloc"); da_free(da); return; }
        argcs[i] = 0;
        parseline_no_subst(da_get(da, (size_t)i), argvs[i], &argcs[i]);
        if (argcs[i] == 0)
        {
            posh_warn(EMPTY_PIPE_SEGMENT);
            for (int j = 0; j <= i; j++) free(argvs[j]);
            free(argvs); free(argcs); da_free(da);
            return;
        }

        /* --- Alias substitution for first token of segment --- */
        char *alias_val = hm_get(alias_hm, argvs[i][0]);
        if (alias_val)
        {
            size_t len = strlen(alias_val) + 1;
            for (int j = 1; j < argcs[i]; j++) len += strlen(argvs[i][j]) + 1;
            char *new_seg = malloc(len + 1);
            if (new_seg)
            {
                strcpy(new_seg, alias_val);
                for (int j = 1; j < argcs[i]; j++)
                {
                    strcat(new_seg, " ");
                    strcat(new_seg, argvs[i][j]);
                }
                for (int j = 0; argvs[i][j]; j++) free(argvs[i][j]);
                argcs[i] = 0;
                parseline_no_subst(new_seg, argvs[i], &argcs[i]);
                free(new_seg);
            }
            if (argcs[i] == 0)
            {
                posh_warn(EMPTY_PIPE_SEGMENT);
                for (int j = 0; j <= i; j++) { for (int k = 0; argvs[j][k]; k++) free(argvs[j][k]); free(argvs[j]); }
                free(argvs); free(argcs); da_free(da);
                return;
            }
        }
    }

    /* --- Validate all commands exist before executing --- */
    char **paths = malloc(n * sizeof(char *));
    if (!paths) { perror("malloc"); da_free(da); return; }

    int all_found = 1;
    for (int i = 0; i < n; i++)
    {
        paths[i] = posh_resolve_executable(argvs[i][0]);
        if (!paths[i])
        {
            posh_warn(CMD_NOT_FOUND, argvs[i][0]);
            all_found = 0;
        }
    }

    if (!all_found)
    {
        for (int i = 0; i < n; i++) { free(paths[i]); for (int j = 0; argvs[i][j]; j++) free(argvs[i][j]); free(argvs[i]); }
        free(paths); free(argvs); free(argcs); da_free(da);
        return;
    }

    /* --- Create n-1 pipes --- */
    int (*pipes)[2] = NULL;
    if (n > 1)
    {
        pipes = malloc((size_t)(n - 1) * sizeof(int[2]));
        if (!pipes) { perror("malloc"); da_free(da); return; }
    }

    for (int i = 0; i < n - 1; i++)
    {
        if (pipe(pipes[i]) < 0)
        {
            perror("pipe");
            for (int j = 0; j < i; j++) { close(pipes[j][0]); close(pipes[j][1]); }
            free(pipes); da_free(da);
            return;
        }
    }

    /* --- Fork one child per segment --- */
    pid_t *pids = malloc(n * sizeof(pid_t));
    if (!pids) { perror("malloc"); da_free(da); return; }

    for (int i = 0; i < n; i++)
    {
        pids[i] = fork();
        if (pids[i] < 0)
        {
            perror("fork");
            for (int j = 0; j < i; j++) waitpid(pids[j], NULL, 0);
            for (int j = 0; j < n - 1; j++) { close(pipes[j][0]); close(pipes[j][1]); }
            free(pids); free(pipes); da_free(da);
            return;
        }

        if (pids[i] == 0)
        {
            /* Redirect stdin from previous pipe */
            if (i > 0)
                dup2(pipes[i - 1][0], STDIN_FILENO);
            /* Redirect stdout to next pipe */
            if (i < n - 1)
                dup2(pipes[i][1], STDOUT_FILENO);

            /* Close all pipe fds in child */
            for (int j = 0; j < n - 1; j++) { close(pipes[j][0]); close(pipes[j][1]); }

            execv(paths[i], argvs[i]);
            fprintf(stderr, CMD_NOT_FOUND, argvs[i][0]);
            _exit(127);
        }
    }

    /* --- Parent: close all pipe fds --- */
    for (int i = 0; i < n - 1; i++) { close(pipes[i][0]); close(pipes[i][1]); }

    /* --- Wait for all children --- */
    int last_status = 0;
    for (int i = 0; i < n; i++)
    {
        int status;
        waitpid(pids[i], &status, 0);
        if (i == n - 1)
            last_status = WIFEXITED(status) ? WEXITSTATUS(status) : EXIT_FAILURE;
    }
    rc = last_status;

    /* --- Cleanup --- */
    free(pids);
    free(pipes);
    for (int i = 0; i < n; i++)
    {
        free(paths[i]);
        for (int j = 0; argvs[i][j]; j++) free(argvs[i][j]);
        free(argvs[i]);
    }
    free(paths); free(argvs); free(argcs);
    da_free(da);
}
