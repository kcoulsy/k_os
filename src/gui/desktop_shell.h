/*
 * desktop_shell.h - Desktop shell (taskbar + desktop background)
 */

#ifndef DESKTOP_SHELL_H
#define DESKTOP_SHELL_H

/* Initialize the desktop shell (taskbar window) */
void desktop_shell_init(void);

/* Update the taskbar (call each frame from compositor) */
void desktop_shell_update(void);

#endif
