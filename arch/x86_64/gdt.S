.text
.global gdt_load
gdt_load:
    lgdt (%rdi)
    pushq $0x08
    leaq 1f(%rip), %rax
    pushq %rax
    lretq
1:
    movw $0x10,%ax
    movw %ax,%ds
    movw %ax,%es
    movw %ax,%ss
    movw $0x28,%ax
    ltr %ax
    ret
.section .note.GNU-stack,"",@progbits
