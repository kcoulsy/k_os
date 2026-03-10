/*
 * types.h - Basic type definitions for k_os
 *
 * No standard library, so we define our own fixed-width types.
 * These match what i686-elf-gcc gives us.
 */

#ifndef TYPES_H
#define TYPES_H

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;

typedef signed char        s8;
typedef signed short       s16;
typedef signed int         s32;

#ifndef __SIZE_TYPE__
typedef u32 size_t;
#endif

#ifndef NULL
#define NULL ((void *)0)
#endif

#endif
