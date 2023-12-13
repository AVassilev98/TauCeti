.option norvc
.section .data
initStr: .ascii "Welcome to TauCeti OS\n\0"

.section .text.init
.global _start


_start:
    csrr t0, mhartid
    bnez t0, _wait
    la   t0, initStr
print_loop:
    lb   a0, (t0)
    beq a0, x0, _wait
    call _write_uart_char
    addi t0, t0, 1
    j print_loop
    wfi

_write_uart_char:
	li t1, 0x10000000
	mv t2, a0
	sb t2, 0(t1)
    ret

_wait:
    wfi

