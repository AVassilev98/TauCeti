.option norvc
.include "kerneldef.h"

.section .data
initStr: .ascii "Welcome to TauCeti OS\n\0"

.section .text.init
.global _start


_start:
    csrr t0, mhartid
    bnez t0, setup_stack
    la   t1, initStr
print_loop:
    lb   a0, (t1)
    beq a0, x0, setup_stack
    call _write_uart_char
    addi t1, t1, 1
    j print_loop
setup_stack:
    la t1, kernelStacks
    li t2, 4096
    mul t2, t2, t0
    add sp, t1, t2
    call main

_write_uart_char:
	li t2, 0x10000000
	mv t3, a0
	sb t3, 0(t2)
    ret

_wait:
    j _wait
