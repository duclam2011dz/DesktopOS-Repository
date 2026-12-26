.section .text
.global _start
.type _start,@function
_start:
    andq $-16,%rsp
    call app_main
    movq %rax,%rdi
    xorq %rax,%rax
    syscall
1:
    pause
    jmp 1b
.size _start,.-_start
.section .note.GNU-stack,"",@progbits
