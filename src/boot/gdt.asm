; gdt.asm - Global Descriptor Table
;
; The GDT tells the CPU about memory segments in protected mode.
; In real mode, segments worked simply: segment * 16 + offset = address.
; In protected mode, the CPU looks up segment info from this table instead.
;
; We set up a "flat" memory model: code and data segments both span
; the entire 4GB address space. This is what modern OSes do — the segments
; don't actually restrict anything, and we'll use paging later for real
; memory protection.
;
; Each entry is 8 bytes with a bizarre layout (for historical reasons):
;
;   Byte 7:  Base bits 31-24
;   Byte 6:  Flags (4 bits) + Limit bits 19-16 (4 bits)
;   Byte 5:  Access byte
;   Byte 4:  Base bits 23-16
;   Bytes 3-2: Base bits 15-0
;   Bytes 1-0: Limit bits 15-0

gdt_start:

; --- Null descriptor (required) ---
; The first entry must be all zeros. The CPU demands it.
gdt_null:
    dd 0    ; dd = "define double word" = 4 bytes
    dd 0    ; 8 bytes of zeros total

; --- Code segment descriptor ---
; Where our executable code lives.
; Base = 0x0, Limit = 0xFFFFF (with granularity flag = 4KB pages, this covers 4GB)
gdt_code:
    dw 0xFFFF    ; Limit bits 0-15
    dw 0x0000    ; Base bits 0-15
    db 0x00      ; Base bits 16-23
    db 10011010b ; Access byte:
                 ;   1 = present (segment is valid)
                 ;   00 = ring 0 (kernel privilege)
                 ;   1 = descriptor type (1 = code/data, 0 = system)
                 ;   1 = executable (this is a code segment)
                 ;   0 = direction (grows up)
                 ;   1 = readable (code can be read, not just executed)
                 ;   0 = accessed (CPU sets this, we leave it 0)
    db 11001111b ; Flags + Limit bits 16-19:
                 ;   1 = granularity (limit is in 4KB pages, not bytes)
                 ;   1 = 32-bit segment
                 ;   0 = not 64-bit
                 ;   0 = reserved
                 ;   1111 = limit bits 16-19
    db 0x00      ; Base bits 24-31

; --- Data segment descriptor ---
; Same as code, but for data (stack, variables, etc).
gdt_data:
    dw 0xFFFF    ; Limit bits 0-15
    dw 0x0000    ; Base bits 0-15
    db 0x00      ; Base bits 16-23
    db 10010010b ; Access byte:
                 ;   Same as code but bit 3 = 0 (not executable = data segment)
                 ;   and bit 1 = 1 (writable)
    db 11001111b ; Flags + Limit bits 16-19 (same as code)
    db 0x00      ; Base bits 24-31

; --- Ring 3 Code segment descriptor ---
; User-mode code segment with DPL=3 (ring 3)
gdt_user_code:
    dw 0xFFFF    ; Limit bits 0-15
    dw 0x0000    ; Base bits 0-15
    db 0x00      ; Base bits 16-23
    db 11111010b ; Access byte:
                 ;   1 = present
                 ;   11 = ring 3 (DPL)
                 ;   1 = descriptor type
                 ;   1 = executable (code segment)
                 ;   0 = direction (grows up)
                 ;   1 = readable
                 ;   0 = accessed
    db 11001111b ; Flags + Limit bits 16-19 (same as kernel code)
    db 0x00      ; Base bits 24-31

; --- Ring 3 Data segment descriptor ---
; User-mode data segment with DPL=3 (ring 3)
gdt_user_data:
    dw 0xFFFF    ; Limit bits 0-15
    dw 0x0000    ; Base bits 0-15
    db 0x00      ; Base bits 16-23
    db 11110010b ; Access byte:
                 ;   1 = present
                 ;   11 = ring 3 (DPL)
                 ;   1 = descriptor type
                 ;   0 = not executable (data segment)
                 ;   0 = direction
                 ;   1 = writable
                 ;   0 = accessed
    db 11001111b ; Flags + Limit bits 16-19
    db 0x00      ; Base bits 24-31

; --- TSS (Task State Segment) descriptor ---
; This is a system segment, not a code/data segment.
; It will be updated at runtime with the actual TSS address.
; Access byte: 0x89 = Present=1, DPL=0, Type=1001 (32-bit TSS available)
gdt_tss:
    dw 0x0067    ; Limit = sizeof(TSS) - 1 = 103 (0x67)
    dw 0x0000    ; Base bits 0-15 (filled by tss_init)
    db 0x00      ; Base bits 16-23 (filled by tss_init)
    db 10001001b ; Access byte: Present=1, DPL=0, Type=TSS (1001)
    db 01000000b ; Flags: 32-bit, limit bits 16-19
    db 0x00      ; Base bits 24-31 (filled by tss_init)

gdt_end:

; --- GDT descriptor ---
; This small struct tells the CPU where the GDT is and how big it is.
; We load it with the `lgdt` instruction.
gdt_descriptor:
    dw gdt_end - gdt_start - 1  ; Size of GDT minus 1
    dd gdt_start                 ; Start address of GDT

; Constants for the segment offsets.
; When we load a segment register in protected mode, we give it the
; offset into the GDT (not a memory address like in real mode).
CODE_SEG equ gdt_code - gdt_start            ; = 0x08 (8 bytes in)
DATA_SEG equ gdt_data - gdt_start            ; = 0x10 (16 bytes in)
USER_CODE_SEG equ gdt_user_code - gdt_start  ; = 0x18 (24 bytes in)
USER_DATA_SEG equ gdt_user_data - gdt_start  ; = 0x20 (32 bytes in)
TSS_SEG equ gdt_tss - gdt_start              ; = 0x28 (40 bytes in)
