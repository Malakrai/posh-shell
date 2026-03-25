#include "posh.h"
#include "dynamic_array.h"
#include "utils.h"
#include "hash_map.h"
#include "pipeline.h"

#include <stdio.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int rc;
HashMap *alias_hm = NULL;
static DynamicArray *history_da = NULL;
static char *virtual_pwd = NULL;
static FILE *current_input = NULL;

/***************************************************
 * Forward declarations
 ***************************************************/
static void dispatch(char **argv, int argc, const char *cmdline);
static void run_shell(FILE *input, int interactive);

/***************************************************
 * Helper Functions
 ***************************************************/
/**
 * @Brief Free any allocated global resources
 */
void posh_free(void)
{
  if (current_input != NULL && current_input != stdin)
  {
    fclose(current_input);
    current_input = NULL;
  }

  if (alias_hm != NULL)   { hm_free(alias_hm);  alias_hm = NULL; }
  if (history_da != NULL) { da_free(history_da); history_da = NULL; }

  free(virtual_pwd);
  virtual_pwd = NULL;
}

/**
 * @Brief Cleanly exit the shell after freeing resources
 *
 * @param return_code The exit code to return
 */
void clean_exit(int return_code)
{
  posh_free();
  exit(return_code);
}

/**
 * @Brief Print a warning message to stderr and set the return code
 *
 * @param msg The warning message format string
 * @param ... Additional arguments for the format string
 */
void posh_warn(const char *msg, ...)
{
  va_list args;
  va_start(args, msg);

  vfprintf(stderr, msg, args);
  va_end(args);
  rc = EXIT_FAILURE;
}

/**
 * @Brief Main entry point for the shell
 *
 * @param argc Number of arguments
 * @param argv Array of argument strings
 * @return
 */
int main(int argc, char **argv)
{
  if (argc > 2)
  {
    posh_warn(INVALID_POSH_USE);
    return EXIT_FAILURE;
  }

  rc = EXIT_SUCCESS;
  alias_hm = hm_create();
  history_da = da_create(16);
  setenv("PATH", "/bin", 1);

  if (argc == 2)
  {
    /* Batch mode: read commands from file */
    current_input = fopen(argv[1], "r");
    if (!current_input)
    {
      perror("fopen");
      posh_free();
      return EXIT_FAILURE;
    }
    run_shell(current_input, 0);
  }
  else
  {
    /* Interactive mode: read commands from stdin */
    current_input = stdin;
    run_shell(current_input, 1);
  }

  posh_free();
  return rc;
}

/***************************************************
 * Shell Loop
 ***************************************************/

/**
 * @Brief Main shell read loop.
 * In interactive mode, prints the prompt before each read.
 * In batch mode, reads silently from the file.
 *
 * @param input The input stream (stdin or a batch file)
 * @param interactive 1 if interactive mode, 0 if batch
 */
static void run_shell(FILE *input, int interactive)
{
  char line[MAX_LINE];
  char *argv[MAX_ARGS + 1];
  int argc;

  while (1)
  {
    if (interactive)
    {
      printf(PROMPT);
      fflush(stdout);
    }

    if (!fgets(line, MAX_LINE, input))
    {
      if (interactive && !feof(input))
        fprintf(stderr, "fgets error\n");
      break;
    }

    parseline_no_subst(line, argv, &argc);
    if (argc == 0)
      continue;

    dispatch(argv, argc, line);

    /* Store in history after execution (strip trailing newline) */
    char *hist_entry = strdup(line);
    if (hist_entry)
    {
      size_t hlen = strlen(hist_entry);
      if (hlen > 0 && hist_entry[hlen - 1] == '\n')
        hist_entry[hlen - 1] = '\0';
      da_put(history_da, hist_entry);
      free(hist_entry);
    }

    /* Free parsed arguments (exit builtin frees its own before calling clean_exit) */
    for (int i = 0; i < argc; i++)
      free(argv[i]);
  }
}

/***************************************************
 * Built-in implementations
 ***************************************************/

static void builtin_alias(char **argv, int argc)
{
  if (argc == 1)
  {
    hm_print_sorted(alias_hm);
    rc = EXIT_SUCCESS;
    return;
  }

  /* alias name = 'value' => argc==4 with argv[2]=="="
     alias name =        => argc==3 with argv[2]=="=" (empty command) */
  if (argc == 4 && strcmp(argv[2], "=") == 0)
  {
    hm_put(alias_hm, argv[1], argv[3]);
    rc = EXIT_SUCCESS;
    return;
  }

  if (argc == 3 && strcmp(argv[2], "=") == 0)
  {
    hm_put(alias_hm, argv[1], "");
    rc = EXIT_SUCCESS;
    return;
  }

  posh_warn(INVALID_ALIAS_USE);
}

static void builtin_unalias(char **argv, int argc)
{
  if (argc != 2)
  {
    posh_warn(INVALID_UNALIAS_USE);
    return;
  }

  hm_delete(alias_hm, argv[1]);
  rc = EXIT_SUCCESS;
}

static int is_builtin(const char *name)
{
  static const char *builtins[] = {
    "exit", "alias", "unalias", "which", "path", "cd", "history", "pwd", NULL
  };

  for (int i = 0; builtins[i]; i++)
  {
    if (strcmp(name, builtins[i]) == 0)
      return 1;
  }

  return 0;
}

static void builtin_which(char **argv, int argc)
{
  int saved_rc = rc;

  if (argc != 2)
  {
    posh_warn(INVALID_WHICH_USE);
    rc = saved_rc;
    return;
  }

  const char *name = argv[1];

  char *alias_val = hm_get(alias_hm, name);
  if (alias_val)
  {
    printf(WHICH_ALIAS, name, alias_val);
    rc = EXIT_SUCCESS;
    return;
  }

  if (is_builtin(name))
  {
    printf(WHICH_BUILTIN, name);
    rc = EXIT_SUCCESS;
    return;
  }

  char *path = posh_resolve_executable(name);
  if (path)
  {
    printf(WHICH_EXTERNAL, name, path);
    free(path);
    rc = EXIT_SUCCESS;
    return;
  }

  printf(WHICH_NOT_FOUND, name);
  rc = EXIT_SUCCESS;
}

static void builtin_path(char **argv, int argc)
{
  if (argc == 1)
  {
    const char *p = getenv("PATH");
    printf("%s\n", p ? p : "");
    fflush(stdout);
    rc = EXIT_SUCCESS;
    return;
  }

  if (argc == 2)
  {
    if (setenv("PATH", argv[1], 1) != 0)
    {
      perror("setenv");
      rc = EXIT_FAILURE;
    }
    else
    {
      rc = EXIT_SUCCESS;
    }
    return;
  }

  posh_warn(INVALID_PATH_USE);
}

static void builtin_cd(char **argv, int argc)
{
  if (argc > 2)
  {
    posh_warn(INVALID_CD_USE);
    return;
  }

  const char *dir;
  int using_home = 0;

  if (argc == 1)
  {
    dir = getenv("HOME");
    if (!dir)
    {
      posh_warn(CD_NO_HOME);
      return;
    }
    using_home = 1;
  }
  else
  {
    dir = argv[1];
  }

  if (chdir(dir) == 0)
  {
    free(virtual_pwd);
    virtual_pwd = NULL;
    rc = EXIT_SUCCESS;
    return;
  }

  if (using_home && errno == EACCES)
  {
    free(virtual_pwd);
    virtual_pwd = strdup(dir);
    if (virtual_pwd == NULL)
    {
      perror("strdup");
      rc = EXIT_FAILURE;
      return;
    }
    rc = EXIT_SUCCESS;
    return;
  }

  perror("cd");
  rc = EXIT_FAILURE;
}

static void builtin_history(char **argv, int argc)
{
  if (argc > 2)
  {
    posh_warn(INVALID_HISTORY_USE);
    return;
  }

  size_t total = history_da->size;
  if (argc == 1)
  {
    for (size_t i = 0; i < total; i++)
      printf("%s\n", da_get(history_da, i));
    rc = EXIT_SUCCESS;
    return;
  }

  char *end;
  long n = strtol(argv[1], &end, 10);
  if (*end != '\0' || n < 1 || (size_t)n > total)
  {
    posh_warn(HISTORY_INVALID_ARG);
    return;
  }

  printf("%s\n", da_get(history_da, (size_t)n - 1));
  rc = EXIT_SUCCESS;
}

static void builtin_pwd(char **argv, int argc)
{
  if (argc != 1)
  {
    rc = posh_run_external(argv);
    return;
  }

  if (virtual_pwd != NULL)
  {
    printf("%s\n", virtual_pwd);
    rc = EXIT_SUCCESS;
    return;
  }

  char cwd[4096];
  if (getcwd(cwd, sizeof(cwd)) != NULL)
  {
    printf("%s\n", cwd);
    rc = EXIT_SUCCESS;
  }
  else
  {
    perror("pwd");
    rc = EXIT_FAILURE;
  }
}

/**
 * @Brief Dispatch a parsed command to the appropriate handler.
 *
 * @param argv Parsed argument array (NULL-terminated)
 * @param argc Number of arguments
 * @param cmdline Original unparsed command line (needed for pipeline detection)
 */
static void dispatch(char **argv, int argc, const char *cmdline)
{
  /* --- Pipeline execution --- */
  for (int i = 0; cmdline[i]; i++)
  {
    if (cmdline[i] == '|')
    {
      char *copy = strdup(cmdline);
      if (copy)
      {
        execute_pipeline(copy);
        free(copy);
      }
      return;
    }
  }

  /* --- Built-in: exit --- */
  if (strcmp(argv[0], "exit") == 0)
  {
    if (argc > 1)
    {
      posh_warn(INVALID_EXIT_USE);
      return;
    }

    for (int i = 0; i < argc; i++)
      free(argv[i]);

    clean_exit(rc);
  }

  /* --- Built-in: alias --- */
  if (strcmp(argv[0], "alias") == 0)
  {
    builtin_alias(argv, argc);
    return;
  }

  /* --- Built-in: unalias --- */
  if (strcmp(argv[0], "unalias") == 0)
  {
    builtin_unalias(argv, argc);
    return;
  }

  /* --- Built-in: which --- */
  if (strcmp(argv[0], "which") == 0)
  {
    builtin_which(argv, argc);
    return;
  }

  /* --- Built-in: path --- */
  if (strcmp(argv[0], "path") == 0)
  {
    builtin_path(argv, argc);
    return;
  }

  /* --- Built-in: cd --- */
  if (strcmp(argv[0], "cd") == 0)
  {
    builtin_cd(argv, argc);
    return;
  }

  /* --- Built-in: history --- */
  if (strcmp(argv[0], "history") == 0)
  {
    builtin_history(argv, argc);
    return;
  }

  /* --- Built-in: pwd --- */
  if (strcmp(argv[0], "pwd") == 0)
  {
    builtin_pwd(argv, argc);
    return;
  }

  /* --- Alias substitution --- */
  char *alias_val = hm_get(alias_hm, argv[0]);
  if (alias_val)
  {
    size_t len = strlen(alias_val) + 1;
    for (int i = 1; i < argc; i++)
      len += strlen(argv[i]) + 1;

    char *new_cmd = malloc(len + 1);
    if (!new_cmd)
    {
      perror("malloc");
      return;
    }

    strcpy(new_cmd, alias_val);
    for (int i = 1; i < argc; i++)
    {
      strcat(new_cmd, " ");
      strcat(new_cmd, argv[i]);
    }

    char **new_argv = malloc((MAX_ARGS + 1) * sizeof(char *));
    int new_argc = 0;
    if (new_argv)
    {
      parseline_no_subst(new_cmd, new_argv, &new_argc);
      if (new_argc > 0)
      {
        dispatch(new_argv, new_argc, new_cmd);
        for (int i = 0; i < new_argc; i++)
          free(new_argv[i]);
      }
      free(new_argv);
    }

    free(new_cmd);
    return;
  }

  /* --- External command execution --- */
  rc = posh_run_external(argv);
}

/***************************************************
 * Parsing
 ***************************************************/

/**
 * @Brief Parse a command line into arguments without doing
 * any alias substitutions.
 * Handles single quotes to allow spaces within arguments.
 *
 * @param cmdline The command line to parse
 * @param argv Array to store the parsed arguments (must be preallocated)
 * @param argc Pointer to store the number of parsed arguments
 */
void parseline_no_subst(const char *cmdline, char **argv, int *argc)
{
  if (!cmdline)
  {
    *argc = 0;
    argv[0] = NULL;
    return;
  }

  char *buf = strdup(cmdline);
  if (!buf)
  {
    perror("strdup");
    clean_exit(EXIT_FAILURE);
  }

  const size_t len = strlen(buf);
  if (len > 0 && buf[len - 1] == '\n')
  {
    buf[len - 1] = ' ';
  }
  else
  {
    char *new_buf = realloc(buf, len + 2);
    if (!new_buf)
    {
      perror("realloc");
      free(buf);
      clean_exit(EXIT_FAILURE);
    }
    buf = new_buf;
    strcat(buf, " ");
  }

  int count = 0;
  char *p = buf;
  while (*p && *p == ' ')
    p++;

  while (*p)
  {
    char *token_start = p;
    char *token = NULL;

    if (*p == '\'')
    {
      token_start = ++p;
      token = strchr(p, '\'');
      if (!token)
      {
        posh_warn(MISSING_CLOSING_QUOTE);
        free(buf);
        for (int i = 0; i < count; i++)
          free(argv[i]);
        *argc = 0;
        argv[0] = NULL;
        return;
      }
      *token = '\0';
      p = token + 1;
    }
    else
    {
      token = strchr(p, ' ');
      if (!token)
        break;
      *token = '\0';
      p = token + 1;
    }

    argv[count] = strdup(token_start);
    if (!argv[count])
    {
      perror("strdup");
      for (int i = 0; i < count; i++)
        free(argv[i]);
      free(buf);
      clean_exit(EXIT_FAILURE);
    }

    count++;
    while (*p && *p == ' ')
      p++;
  }

  argv[count] = NULL;
  *argc = count;
  free(buf);
}
