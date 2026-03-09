#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>     // access, fork, execv
#include <sys/wait.h>   // waitpid
#include <errno.h>
#include <stdbool.h>
#include <sys/types.h>  // pid_t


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
  return replaceAt(command, found - command, strlen(key), value);
}

/* Append src to the end of dest */
char *append(char *dest, const char *src)
{
  if (!src) return dest;
  size_t dest_len = dest ? strlen(dest) : 0;
  size_t src_len  = strlen(src);

  char *new_str = realloc(dest, dest_len + src_len + 1);
  if (!new_str)
  {
    perror("realloc");
    free(dest);
    return NULL;
  }

  memcpy(new_str + dest_len, src, src_len + 1); // copy including '\0'
  return new_str;
}
////////////////////////////////////////////////////////////

// --- 1) Init PATH=/bin ---
void posh_init_path(void)
{
  // initial PATH must have only /bin
  if (setenv("PATH", "/bin", 1) != 0)
  {
    perror("setenv");
    // selon la spec, on ne crash pas forcément; mais ici si PATH init fail,
    // c'est critique. Tu peux choisir de continuer si vous préférez.
  }
}

// helper: vrai si cmd est chemin absolu/relatif (commence par / ou .)
static bool is_path_like(const char *cmd)
{
  if (!cmd || cmd[0] == '\0') return false;
  return (cmd[0] == '/') || (cmd[0] == '.');
}

// helper: check exécutable
static bool is_executable(const char *path)
{
  return path && access(path, X_OK) == 0;
}

// --- 2) Resolve executable ---
char *posh_resolve_executable(const char *cmd)
{
  if (!cmd || cmd[0] == '\0') return NULL;

  // cas: chemin fourni directement (./prog ou /usr/bin/ls)
  if (is_path_like(cmd))
  {
    if (is_executable(cmd)) return strdup(cmd);
    return NULL;
  }

  // sinon: chercher dans PATH
  const char *path_env = getenv("PATH");
  if (!path_env || path_env[0] == '\0')
  {
    // spec: PATH empty or not set
    fprintf(stderr, "PATH empty or not set\n");
    return NULL;
  }

  // on va dupliquer PATH pour le tokenizer
  char *path_copy = strdup(path_env);
  if (!path_copy)
  {
    perror("strdup");
    return NULL;
  }

  char *saveptr = NULL;
  for (char *dir = strtok_r(path_copy, ":", &saveptr);
       dir != NULL;
       dir = strtok_r(NULL, ":", &saveptr))
  {
    // construire dir/cmd
    // attention: si dir vide, on ignore
    if (dir[0] == '\0') continue;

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
      return full; // full est malloc() : OK
    }

    free(full);
  }

  free(path_copy);
  return NULL;
}

// --- 3) Run external command ---
int posh_run_external(char *const argv[])
{
  if (!argv || !argv[0] || argv[0][0] == '\0')
    return -1;

  // resolve executable
  char *exe = posh_resolve_executable(argv[0]);
  if (!exe)
  {
    // spec: Command not found or not executable: %s\n
    fprintf(stderr, "Command not found or not executable: %s\n", argv[0]);
    return 127;
  }

  pid_t pid = fork();
  if (pid < 0)
  {
    perror("fork");
    free(exe);
    return -1;
  }

  if (pid == 0)
  {
    // child
    execv(exe, argv);

    // si execv retourne => erreur
    // spec: utiliser perror("...") possible, mais message demandé
    // On respecte la spec de base:
    fprintf(stderr, "Command not found or not executable: %s\n", argv[0]);
    _exit(127);
  }

  // parent
  int status = 0;
  if (waitpid(pid, &status, 0) < 0)
  {
    perror("waitpid");
    free(exe);
    return -1;
  }

  free(exe);

  if (WIFEXITED(status)) return WEXITSTATUS(status);
  if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
  return 0;
}
