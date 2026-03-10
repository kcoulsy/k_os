; kernel_entry.asm
;
; Entry point from the bootloader.
; We arrive here in 32-bit protected mode at physical address 0x1000.
; 
; CRITICAL: We are NOT at the linked address yet (0xC0001000).
; We must enable paging first to access the higher half.
;
; Flow:
;   1. Jump to paging_pre_main (in paging_boot.asm)
;   2. paging_pre_main sets up page tables
;   3. paging_pre_main enables paging
;   4. paging_pre_main jumps to higher half
;   5. paging_pre_main zeros BSS
;   6. paging_pre_main calls main()

[bits 32]

; Import the paging bootstrap function
extern paging_pre_main

; Entry point - called by bootloader at 0x1000
kernel_start:
    ; Immediately jump to paging setup
    ; paging_pre_main will:
    ;   - Setup page tables
    ;   - Enable paging
    ;   - Jump to higher half
    ;   - Zero BSS
    ;   - Call main()
    jmp paging_pre_main

; Hang forever (should never reach here)
jmp $
