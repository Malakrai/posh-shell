#include "posh.h"
#include "dynamic_array.h"
#include "utils.h"
#include "hash_map.h"

#include <stdio.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

int rc;
HashMap *alias_hm = NULL;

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
  // Free any allocated resources here
  if (alias_hm != NULL) { hm_free(alias_hm); alias_hm = NULL; }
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
  alias_hm = hm_create();
  setenv("PATH", "/bin", 1);

  if (argc == 2)
  {
    /* Batch mode: read commands from file */
    FILE *f = fopen(argv[1], "r");
    if (!f)
    {
      perror("fopen");
      posh_free();
      return EXIT_FAILURE;
    }
    run_shell(f, 0);
    fclose(f);
  }
  else
  {
    /* Interactive mode: read commands from stdin */
    run_shell(stdin, 1);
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
 * @param input      The input stream (stdin or a batch file)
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

    /* Free parsed arguments (exit builtin frees its own before calling clean_exit) */
    for (int i = 0; i < argc; i++)
      free(argv[i]);
  }
}

/**
 * @Brief Dispatch a parsed command to the appropriate handler.
 *
 * @param argv    Parsed argument array (NULL-terminated)
 * @param argc    Number of arguments
 * @param cmdline Original unparsed command line (needed for pipeline detection)
 */
static void dispatch(char **argv, int argc, const char *cmdline)
{
  /* --- Built-in: exit --- */
  if (strcmp(argv[0], "exit") == 0)
  {
    if (argc > 1)
    {
      posh_warn(INVALID_EXIT_USE);
      return;
    }
    /* Free args before exiting since the loop won't get a chance to */
    for (int i = 0; i < argc; i++)
      free(argv[i]);
    clean_exit(rc);
  }

  /* TODO: handle remaining built-ins (alias, unalias, which, path, cd, history) */

  /* TODO: detect '|' in cmdline and call execute_pipeline(cmdline) */

  /* TODO: call execute_command(argv) for simple external commands */
  (void)cmdline; /* suppress unused-parameter warning until TODO is filled */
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
  /* Replace trailing newline with space */
  const size_t len = strlen(buf);
  if (len > 0 && buf[len - 1] == '\n')
    buf[len - 1] = ' ';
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
    p++; /* skip leading spaces */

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
        /* Handle missing closing quote - Print `Missing closing quote` to stderr */
        posh_warn(MISSING_CLOSING_QUOTE);
        free(buf);
        for (int i = 0; i < count; i++) free(argv[i]);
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
    if (!argv[count]) {
      perror("strdup");
      for (int i = 0; i < count; i++) free(argv[i]);
      free(buf);
      clean_exit(EXIT_FAILURE);
    }
    count++;
    while (*p && (*p == ' '))
      p++;
  }
  argv[count] = NULL;
  *argc = count;
  free(buf);
}
