/*
 * editor.h - Text editor application
 */

#ifndef EDITOR_H
#define EDITOR_H

/* Open the text editor with a file path (absolute).
 * If the file exists, its contents are loaded. Otherwise starts empty. */
void editor_open(const char *path);

#endif
