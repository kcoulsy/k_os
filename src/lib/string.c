/*
 * string.c - String and memory utility functions
 */

#include "string.h"

void *memset(void *dest, int val, u32 count) {
    u8 *d = (u8 *)dest;

    /* Handle unaligned head */
    while (count && ((u32)d & 3)) {
        *d++ = (u8)val;
        count--;
    }

    /* Fill 4 bytes at a time using rep stosl */
    if (count >= 4) {
        u32 val32 = (u8)val;
        val32 |= val32 << 8;
        val32 |= val32 << 16;
        u32 dwords = count >> 2;
        /* rep stosl advances EDI automatically */
        __asm__ volatile(
            "cld\n\t"
            "rep stosl"
            : "+D"(d), "+c"(dwords)
            : "a"(val32)
            : "memory"
        );
        /* d is now advanced past the dwords region */
        count &= 3;
    }

    /* Handle remaining bytes */
    while (count--)
        *d++ = (u8)val;

    return dest;
}

void *memcpy(void *dest, const void *src, u32 count) {
    u8 *d = (u8 *)dest;
    const u8 *s = (const u8 *)src;

    /* Handle unaligned head */
    while (count && ((u32)d & 3)) {
        *d++ = *s++;
        count--;
    }

    /* Copy 4 bytes at a time using rep movsl */
    if (count >= 4) {
        u32 dwords = count >> 2;
        /* rep movsl advances EDI and ESI automatically */
        __asm__ volatile(
            "cld\n\t"
            "rep movsl"
            : "+D"(d), "+S"(s), "+c"(dwords)
            :
            : "memory"
        );
        /* d and s are now advanced past the dwords region */
        count &= 3;
    }

    /* Handle remaining bytes */
    while (count--)
        *d++ = *s++;

    return dest;
}

int memcmp(const void *a, const void *b, u32 count) {
    const u8 *pa = (const u8 *)a;
    const u8 *pb = (const u8 *)b;
    for (u32 i = 0; i < count; i++) {
        if (pa[i] != pb[i])
            return pa[i] - pb[i];
    }
    return 0;
}

u32 strlen(const char *str) {
    u32 len = 0;
    while (str[len])
        len++;
    return len;
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *(const u8 *)a - *(const u8 *)b;
}

int strncmp(const char *a, const char *b, u32 n) {
    for (u32 i = 0; i < n; i++) {
        if (a[i] != b[i])
            return (u8)a[i] - (u8)b[i];
        if (a[i] == '\0')
            return 0;
    }
    return 0;
}

char *strcpy(char *dest, const char *src) {
    char *d = dest;
    while ((*d++ = *src++))
        ;
    return dest;
}

char *strncpy(char *dest, const char *src, u32 n) {
    u32 i;
    for (i = 0; i < n && src[i]; i++)
        dest[i] = src[i];
    for (; i < n; i++)
        dest[i] = '\0';
    return dest;
}

char *strcat(char *dest, const char *src) {
    char *d = dest;
    while (*d)
        d++;
    while ((*d++ = *src++))
        ;
    return dest;
}
