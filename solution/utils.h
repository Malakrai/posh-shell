#pragma once

#include <unistd.h>   // access(), fork(), execv()
#include <stddef.h>   // size_t

char *replaceAt(const char *command, const size_t i, const size_t n, const char *value);
char *replaceKey(const char *command, const char *key, const char *value);

/* Append src to the end of dest */
char *append(char *dest, const char *src);

/* ====== Posh: commandes simples + PATH ====== */

/* Initial PATH must be only /bin (call once at startup) */
void posh_init_path(void);

/* Return malloc()/strdup() path to executable if found, else NULL
   - if cmd starts with '.' or '/', don't search PATH
   - otherwise search PATH with access(X_OK)
   - prints "PATH empty or not set\n" if PATH missing/empty
*/
char *posh_resolve_executable(const char *cmd);

/* Run external command with fork + execv + waitpid
   - prints "Command not found or not executable: %s\n" if not runnable
   - returns exit code (0..255) or -1 on fork/wait error
*/
int posh_run_external(char *const argv[]);