.section .text
.global _start
.type _start,@function
_start:
    cli
    movq %cr0, %rax
    andq $~0x4, %rax
    orq $0x2, %rax
    movq %rax, %cr0
    movq %cr4, %rax
    orq $0x600, %rax
    movq %rax, %cr4
    lea boot_stack_top(%rip), %rsp
    andq $-16, %rsp
    xorq %rbp, %rbp
    call kernel_main
1:  hlt
    jmp 1b

.section .bss
.align 16
boot_stack:
    .skip 65536
.global boot_stack_top
boot_stack_top:

.section .note.GNU-stack,"",@progbits
