/*
 * string.h - String and memory utility functions
 */

#ifndef STRING_H
#define STRING_H

#include "types.h"

void *memset(void *dest, int val, u32 count);
void *memcpy(void *dest, const void *src, u32 count);
int memcmp(const void *a, const void *b, u32 count);

u32 strlen(const char *str);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, u32 n);
char *strcpy(char *dest, const char *src);
char *strncpy(char *dest, const char *src, u32 n);
char *strcat(char *dest, const char *src);

#endif
