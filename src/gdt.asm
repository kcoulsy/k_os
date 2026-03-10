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
CODE_SEG equ gdt_code - gdt_start  ; = 0x08 (8 bytes in)
DATA_SEG equ gdt_data - gdt_start  ; = 0x10 (16 bytes in)
