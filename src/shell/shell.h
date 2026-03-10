/*
 * shell.h - Kernel shell
 *
 * Simple command-line shell with built-in commands.
 * Runs in Ring 0 for now; can be moved to user mode later.
 */

#ifndef SHELL_H
#define SHELL_H

/* Initialize the shell */
void shell_init(void);

/* Enter the shell command loop (does not return) */
void shell_run(void);

#endif
