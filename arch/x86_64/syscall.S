.section .text
.extern isr_common_swapped
.global syscall_entry
syscall_entry:
    swapgs
    movq %rsp,%gs:8
    movq %gs:0,%rsp
    pushq $0x1b
    pushq %gs:8
    pushq %r11
    pushq $0x23
    pushq %rcx
    pushq $0
    pushq $128
    jmp isr_common_swapped

.section .note.GNU-stack,"",@progbits
