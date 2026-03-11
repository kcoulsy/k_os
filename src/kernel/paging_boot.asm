; paging_boot.asm - Bootstrap page table setup for higher half kernel
;
; This runs BEFORE any C code. We are at 0x10000 physical.
; Steps:
;   1. Allocate page directory and page tables in low memory
;   2. Identity map first 4MB (0x00000000 -> 0x003FFFFF)
;   3. Map higher half (0xC0000000 -> 0x00000000, 4MB)
;   4. Enable paging
;   5. Jump to higher half
;   6. Unmap identity mapping (optional, for security)
;   7. Continue to C code

[bits 32]

; Memory layout for bootstrap page tables
; These addresses are in the free memory region (below stack at 0x80000)
PAGE_DIR_PHYS       equ 0x00070000    ; Page directory (4KB)
PAGE_TABLE_ID       equ 0x00071000    ; Identity mapping page table (4KB)
PAGE_TABLE_HIGH     equ 0x00072000    ; Higher half page table 0 (4KB)
PAGE_TABLE_HIGH1    equ 0x00073000    ; Higher half page table 1 (4KB)
PAGE_TABLE_HIGH2    equ 0x00074000    ; Higher half page table 2 (4KB)
PAGE_TABLE_HIGH3    equ 0x00075000    ; Higher half page table 3 (4KB)

; Kernel offset for higher half
KERNEL_VIRTUAL_BASE equ 0xC0000000

; Export symbols for C code
global enable_paging
global paging_pre_main
global kernel_page_dir_phys
global kernel_page_dir

; Import symbols from linker script and C code
extern main
extern _kernel_start
extern _kernel_end
extern _bss_start
extern _bss_end

section .data
kernel_page_dir_phys:   dd PAGE_DIR_PHYS
kernel_page_dir:        dd KERNEL_VIRTUAL_BASE + PAGE_DIR_PHYS

section .text

; ============================================
; Entry point - called from kernel_entry.asm
; Sets up paging and jumps to higher half
; ============================================
paging_pre_main:
    ; Debug: Write 'P' (Paging setup starting)
    mov byte [0xB8002], 'P'
    mov byte [0xB8003], 0x0A
    
    ; Save current ESP (we'll need it after enabling paging)
    mov ebx, esp
    
    ; Step 1: Clear page directory
    mov edi, PAGE_DIR_PHYS
    mov ecx, 1024
    xor eax, eax
    rep stosd
    
    ; Step 2: Setup identity mapping (first 4MB)
    ; Page directory entry 0 -> PAGE_TABLE_ID
    mov eax, PAGE_TABLE_ID
    or eax, 0x003           ; Present + R/W
    mov [PAGE_DIR_PHYS], eax
    
    ; Fill page table 0 with identity mapping (0x00000000 -> 0x003FFFFF)
    mov edi, PAGE_TABLE_ID
    mov eax, 0x00000003     ; Physical address 0, Present + R/W
    mov ecx, 1024
.fill_identity:
    mov [edi], eax
    add eax, 4096           ; Next 4KB page
    add edi, 4
    loop .fill_identity
    
    ; Step 3: Setup higher half mapping (0xC0000000 -> 0x00000000, 16MB)
    ; We need 4 page tables for PDE indices 768-771

    ; PDE 768: 0xC0000000 -> 0x00000000 (first 4MB)
    mov eax, PAGE_TABLE_HIGH
    or eax, 0x003           ; Present + R/W
    mov [PAGE_DIR_PHYS + 768 * 4], eax

    mov edi, PAGE_TABLE_HIGH
    mov eax, 0x00000003     ; Physical address 0, Present + R/W
    mov ecx, 1024
.fill_higher0:
    mov [edi], eax
    add eax, 4096
    add edi, 4
    loop .fill_higher0

    ; PDE 769: 0xC0400000 -> 0x00400000 (4-8MB)
    mov eax, PAGE_TABLE_HIGH1
    or eax, 0x003
    mov [PAGE_DIR_PHYS + 769 * 4], eax

    mov edi, PAGE_TABLE_HIGH1
    mov eax, 0x00400003     ; Physical 4MB, Present + R/W
    mov ecx, 1024
.fill_higher1:
    mov [edi], eax
    add eax, 4096
    add edi, 4
    loop .fill_higher1

    ; PDE 770: 0xC0800000 -> 0x00800000 (8-12MB)
    mov eax, PAGE_TABLE_HIGH2
    or eax, 0x003
    mov [PAGE_DIR_PHYS + 770 * 4], eax

    mov edi, PAGE_TABLE_HIGH2
    mov eax, 0x00800003
    mov ecx, 1024
.fill_higher2:
    mov [edi], eax
    add eax, 4096
    add edi, 4
    loop .fill_higher2

    ; PDE 771: 0xC0C00000 -> 0x00C00000 (12-16MB)
    mov eax, PAGE_TABLE_HIGH3
    or eax, 0x003
    mov [PAGE_DIR_PHYS + 771 * 4], eax

    mov edi, PAGE_TABLE_HIGH3
    mov eax, 0x00C00003
    mov ecx, 1024
.fill_higher3:
    mov [edi], eax
    add eax, 4096
    add edi, 4
    loop .fill_higher3
    
    ; Step 4: Enable PSE (4MB pages support) - optional, but useful
    ; For now we use 4KB pages everywhere for simplicity
    
    ; Step 5: Load page directory into CR3
    mov eax, PAGE_DIR_PHYS
    mov cr3, eax
    
    ; Step 6: Enable paging (set PG bit in CR0)
    ; Debug: Write '0' before enabling paging
    mov byte [0xB8004], '0'
    mov byte [0xB8005], 0x0A
    
    mov eax, cr0
    or eax, 0x80000000      ; PG bit (bit 31)
    mov cr0, eax
    
    ; Debug: Write '1' after enabling paging
    mov byte [0xB8006], '1'
    mov byte [0xB8007], 0x0A
    
    ; Step 7: Jump to higher half
    ; Calculate jump address: current_address - 0x00000000 + KERNEL_VIRTUAL_BASE
    ; But we're at a known location, so use a fixed offset
    jmp higher_half

; ============================================
; Now running in higher half (0xC0000000+)
; ============================================
higher_half:
    ; Debug: Write 'H' (Higher half reached)
    mov byte [0xC00B8008], 'H'
    mov byte [0xC00B8009], 0x0A
    
    ; Adjust stack pointer to higher half
    ; Old ESP was in low memory, add kernel base
    add esp, KERNEL_VIRTUAL_BASE
    add ebp, KERNEL_VIRTUAL_BASE
    
    ; Step 8: Unmap identity mapping (optional - remove for security)
    ; mov dword [PAGE_DIR_PHYS], 0
    ; mov eax, cr3
    ; mov cr3, eax        ; Flush TLB
    
    ; Step 9: Zero BSS section (uninitialized data)
    ; BSS is now accessed through higher half addresses
    mov edi, _bss_start
    mov ecx, _bss_end
    sub ecx, edi
    xor al, al
    rep stosb
    
    ; Step 10: Call main!
    ; Debug: Write 'M' to VGA before calling main
    mov dword [0xC00B8000], 0x0A4D  ; 'M' in green
    call main
    
    ; If main returns, hang
    jmp $

; ============================================
; Helper function: enable_paging
; Called from C code if needed (e.g., after creating new page dir)
; Input: eax = physical address of page directory
; ============================================
enable_paging:
    mov cr3, eax
    mov eax, cr0
    or eax, 0x80000000
    mov cr0, eax
    ret
