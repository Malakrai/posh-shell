#include "utils.h"
#include "posh.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>
#include <stdbool.h>
#include <sys/types.h>

/* Replace `n` characters from position `i` with the given string (`value`) in `command` */
char *replaceAt(const char *command, const size_t i, const size_t n, const char *value)
{
  size_t prefixLength = i;
  size_t valueLength = strlen(value);
  size_t suffixLength = strlen(command + i + n);
  size_t newResultLength = prefixLength + valueLength + suffixLength + 1;

  char *new_result = malloc(newResultLength);
  if (new_result == NULL)
  {
    perror("malloc");
    exit(-1);
  }

  memcpy(new_result, command, prefixLength);
  memcpy(new_result + prefixLength, value, valueLength);
  memcpy(new_result + prefixLength + valueLength, command + i + n, suffixLength + 1);

  return new_result;
}

/* Replace first occurrence of the key in command with the given value.
   (If the key isn’t found, simply return a duplicate of the command.) */
char *replaceKey(const char *command, const char *key, const char *value)
{
  char *found = strstr(command, key);
  if (!found)
    return strdup(command);

  return replaceAt(command, (size_t)(found - command), strlen(key), value);
}

/* Append src to the end of dest */
char *append(char *dest, const char *src)
{
  if (!src)
    return dest;

  size_t dest_len = dest ? strlen(dest) : 0;
  size_t src_len = strlen(src);

  char *new_str = realloc(dest, dest_len + src_len + 1);
  if (!new_str)
  {
    perror("realloc");
    free(dest);
    return NULL;
  }

  memcpy(new_str + dest_len, src, src_len + 1);
  return new_str;
}

/* Initial PATH must contain only /bin */
void posh_init_path(void)
{
  if (setenv("PATH", "/bin", 1) != 0)
  {
    perror("setenv");
  }
}

/* Return true if cmd is an absolute or relative path */
static bool is_path_like(const char *cmd)
{
  if (!cmd || cmd[0] == '\0')
    return false;

  return (cmd[0] == '/') || (cmd[0] == '.');
}

/* Return true if path exists and is executable */
static bool is_executable(const char *path)
{
  return path != NULL && access(path, X_OK) == 0;
}

/* Resolve a command to its executable path */
char *posh_resolve_executable(const char *cmd)
{
  if (!cmd || cmd[0] == '\0')
    return NULL;

  /* Absolute or relative path: do not search PATH */
  if (is_path_like(cmd))
  {
    if (is_executable(cmd))
      return strdup(cmd);
    return NULL;
  }

  /* Search in PATH */
  const char *path_env = getenv("PATH");
  if (!path_env || path_env[0] == '\0')
  {
    return NULL;
  }

  char *path_copy = strdup(path_env);
  if (!path_copy)
  {
    perror("strdup");
    return NULL;
  }

  char *saveptr = NULL;
  char *dir = strtok_r(path_copy, ":", &saveptr);

  while (dir != NULL)
  {
    if (dir[0] != '\0')
    {
      size_t need = strlen(dir) + 1 + strlen(cmd) + 1;
      char *full = malloc(need);
      if (!full)
      {
        perror("malloc");
        free(path_copy);
        return NULL;
      }

      snprintf(full, need, "%s/%s", dir, cmd);

      if (is_executable(full))
      {
        free(path_copy);
        return full;
      }

      free(full);
    }

    dir = strtok_r(NULL, ":", &saveptr);
  }

  free(path_copy);
  return NULL;
}

/* Run an external command with fork + execv + waitpid */
int posh_run_external(char *const argv[])
{
  if (!argv || !argv[0] || argv[0][0] == '\0')
    return -1;

  /* If command is not an absolute/relative path, and PATH is empty, print PATH error */
  if (argv[0][0] != '/' && argv[0][0] != '.')
  {
    const char *path_env = getenv("PATH");
    if (!path_env || path_env[0] == '\0')
    {
      fprintf(stderr, EMPTY_PATH);
      return 1;
    }
  }

  char *exe = posh_resolve_executable(argv[0]);
  if (!exe)
  {
    fprintf(stderr, CMD_NOT_FOUND, argv[0]);
    return 1;
  }

  fflush(stdout);
  fflush(stderr);

  pid_t pid = fork();
  if (pid < 0)
  {
    perror("fork");
    free(exe);
    return -1;
  }

  if (pid == 0)
  {
    execv(exe, argv);

    fprintf(stderr, CMD_NOT_FOUND, argv[0]);
    free(exe);
    _exit(1);
  }

  int status = 0;
  if (waitpid(pid, &status, 0) < 0)
  {
    perror("waitpid");
    free(exe);
    return -1;
  }

  free(exe);

  if (WIFEXITED(status))
    return WEXITSTATUS(status);

  if (WIFSIGNALED(status))
    return 128 + WTERMSIG(status);

  return 0;
}