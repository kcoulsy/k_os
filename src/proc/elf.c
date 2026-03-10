/*
 * elf.c - ELF loader implementation
 *
 * Loads 32-bit statically linked ELF executables into memory.
 * Allocates memory via VMM and copies PT_LOAD segments.
 */

#include "elf.h"
#include "vfs.h"
#include "vmm.h"
#include "memory.h"

/* Read bytes from file at current position */
static int read_bytes(int fd, void *buffer, u32 size) {
    u8 *buf = (u8 *)buffer;
    u32 total = 0;
    
    while (total < size) {
        int bytes = vfs_read(fd, buf + total, size - total);
        if (bytes <= 0) {
            return -1;
        }
        total += bytes;
    }
    
    return 0;
}

/* Seek to absolute position in file */
static int seek_to(int fd, u32 offset) {
    return vfs_seek(fd, offset, VFS_SEEK_SET) >= 0 ? 0 : -1;
}

int elf_validate_header(elf_header_t *header) {
    /* Check magic */
    if (*(u32 *)header->magic != ELF_MAGIC) {
        return -1;
    }
    
    /* Check 32-bit */
    if (header->elf_class != ELF_CLASS_32) {
        return -1;
    }
    
    /* Check little endian */
    if (header->data != ELF_DATA_LITTLE) {
        return -1;
    }
    
    /* Check executable type */
    if (header->type != ELF_TYPE_EXEC) {
        return -1;
    }
    
    /* Check x86 architecture */
    if (header->machine != ELF_MACHINE_X86) {
        return -1;
    }
    
    return 0;
}

elf_load_result_t elf_load(int fd) {
    elf_load_result_t result = {0};
    result.success = 0;
    
    /* Read ELF header */
    elf_header_t header;
    if (seek_to(fd, 0) != 0) {
        return result;
    }
    
    if (read_bytes(fd, &header, sizeof(elf_header_t)) != 0) {
        return result;
    }
    
    /* Validate header */
    if (elf_validate_header(&header) != 0) {
        return result;
    }
    
    /* Calculate total memory needed */
    u32 min_vaddr = 0xFFFFFFFF;
    u32 max_vaddr = 0;
    
    /* Read program headers to find memory range */
    for (int i = 0; i < header.phnum; i++) {
        elf_program_header_t ph;
        u32 ph_offset = header.phoff + (i * header.phentsize);
        
        if (seek_to(fd, ph_offset) != 0) {
            return result;
        }
        
        if (read_bytes(fd, &ph, sizeof(elf_program_header_t)) != 0) {
            return result;
        }
        
        if (ph.type == PT_LOAD) {
            if (ph.vaddr < min_vaddr) {
                min_vaddr = ph.vaddr;
            }
            u32 seg_end = ph.vaddr + ph.memsz;
            if (seg_end > max_vaddr) {
                max_vaddr = seg_end;
            }
        }
    }
    
    if (min_vaddr >= max_vaddr) {
        return result;  /* No loadable segments */
    }
    
    /* Allocate memory for the entire program */
    u32 total_size = max_vaddr - min_vaddr;
    
    /* Allocate pages via VMM */
    /* For now, use simple page allocation */
    /* In a real implementation, we'd want to map this properly */
    
    /* Simple approach: allocate from heap for now */
    void *load_base = kmalloc(total_size);
    if (!load_base) {
        return result;
    }
    
    /* Zero the memory */
    u8 *mem = (u8 *)load_base;
    for (u32 i = 0; i < total_size; i++) {
        mem[i] = 0;
    }
    
    /* Load segments */
    for (int i = 0; i < header.phnum; i++) {
        elf_program_header_t ph;
        u32 ph_offset = header.phoff + (i * header.phentsize);
        
        if (seek_to(fd, ph_offset) != 0) {
            kfree(load_base);
            return result;
        }
        
        if (read_bytes(fd, &ph, sizeof(elf_program_header_t)) != 0) {
            kfree(load_base);
            return result;
        }
        
        if (ph.type != PT_LOAD) {
            continue;
        }
        
        /* Calculate destination address */
        u8 *dest = (u8 *)load_base + (ph.vaddr - min_vaddr);
        
        /* Seek to segment data */
        if (seek_to(fd, ph.offset) != 0) {
            kfree(load_base);
            return result;
        }
        
        /* Read file data */
        if (ph.filesz > 0) {
            if (read_bytes(fd, dest, ph.filesz) != 0) {
                kfree(load_base);
                return result;
            }
        }
        
        /* Zero remaining memory (memsz > filesz) */
        for (u32 j = ph.filesz; j < ph.memsz; j++) {
            dest[j] = 0;
        }
    }
    
    result.entry_point = header.entry;
    result.load_addr = (u32)load_base;
    result.size = total_size;
    result.success = 1;
    
    return result;
}
