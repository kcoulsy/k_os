/*
 * elf.h - ELF format definitions and loader
 *
 * 32-bit ELF support for loading executables from filesystem.
 */

#ifndef ELF_H
#define ELF_H

#include "types.h"

#define ELF_MAGIC       0x7F454C46  /* \x7FELF */
#define ELF_CLASS_32    1
#define ELF_DATA_LITTLE 1
#define ELF_TYPE_EXEC   2
#define ELF_MACHINE_X86 3

/* ELF header structure */
typedef struct {
    u8 magic[4];
    u8 elf_class;
    u8 data;
    u8 version;
    u8 osabi;
    u8 padding[8];
    u16 type;
    u16 machine;
    u32 elf_version;
    u32 entry;
    u32 phoff;
    u32 shoff;
    u32 flags;
    u16 ehsize;
    u16 phentsize;
    u16 phnum;
    u16 shentsize;
    u16 shnum;
    u16 shstrndx;
} __attribute__((packed)) elf_header_t;

/* Program header structure */
typedef struct {
    u32 type;
    u32 offset;
    u32 vaddr;
    u32 paddr;
    u32 filesz;
    u32 memsz;
    u32 flags;
    u32 align;
} __attribute__((packed)) elf_program_header_t;

/* Program header types */
#define PT_NULL         0
#define PT_LOAD         1
#define PT_DYNAMIC      2
#define PT_INTERP       3
#define PT_NOTE         4
#define PT_SHLIB        5
#define PT_PHDR         6

/* Section header types */
#define SHT_NULL        0
#define SHT_PROGBITS    1
#define SHT_SYMTAB      2
#define SHT_STRTAB      3

/* Section header flags */
#define SHF_WRITE       0x1
#define SHF_ALLOC       0x2
#define SHF_EXECINSTR   0x4

/* ELF load result */
typedef struct {
    u32 entry_point;        /* Entry point address */
    u32 load_addr;          /* Base load address */
    u32 size;               /* Total size in memory */
    int success;
} elf_load_result_t;

/* Load ELF file from fd into memory */
elf_load_result_t elf_load(int fd);

/* Validate ELF header */
int elf_validate_header(elf_header_t *header);

#endif
