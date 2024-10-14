.option norvc
.global _start

.section .bss
.align 16
stack_bottom:
.skip 16384 # 16 KiB
stack_top:

.section .data
initStr: .ascii "Welcome to TauCeti OS\n\0" 

.section .text
_start:
    csrr tp, mhartid
    bnez tp, _wait
    la   t1, initStr
    la   sp, stack_top
    
    # sd   a1, 0(sp) 
    # addi sp, sp, -8

print_loop:
    lb   a0, (t1)
    beqz a0, print_exit
_write_uart_char:
	li t2, 0x10000000
	mv t3, a0
	sb t3, 0(t2)

    addi t1, t1, 1
    j print_loop
print_exit:

call m_main

_wait:
    j _wait
