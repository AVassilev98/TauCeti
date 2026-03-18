.option norvc
.global user_save
.global user_restore
.global syscall

.section .text
.align 4

#include "kerneldef.h"

user_save:
csrw sscratch, a0
la a0, TRAP_FRAME_ADDRESS

sd ra, 0(a0)
sd sp, 8(a0)
sd gp, 16(a0)
sd tp, 24(a0)
sd t0, 32(a0)
sd t1, 40(a0)
sd t2, 48(a0)
sd fp, 56(a0)
sd s1, 64(a0)
// sd a0, 72(a0)
sd a1, 80(a0)
sd a2, 88(a0)
sd a3, 96(a0)
sd a4, 104(a0)
sd a5, 112(a0)
sd a6, 120(a0)
sd a7, 128(a0)
sd s2, 136(a0)
sd s3, 144(a0)
sd s4, 152(a0)
sd s5, 160(a0)
sd s6, 168(a0)
sd s7, 176(a0)
sd s8, 184(a0)
sd s9, 192(a0)
sd s10, 200(a0)
sd s11, 208(a0)
sd t3, 216(a0)
sd t4, 224(a0)
sd t5, 232(a0)
sd t6, 240(a0)

# Save sepc to trap frame
csrr t0, sepc
sd t0, 264(a0)

# Save a0 to trap frame
csrr t0, sscratch
sd t0, 72(a0)

# Load kernel stack
ld sp, 248(a0)
ld fp, 248(a0)

# Load and jump to syscall, with ra set to user_restore so
# handle_exception returns here instead of to the user's ra (which may be 0)
ld t0, 256(a0)
la ra, user_restore
jr t0
    
user_restore:
la a0, TRAP_FRAME_ADDRESS

# set sstatus
csrr t0, sstatus
andi t0, t0, ~(1 << 8)
csrw sstatus, t0

# set sepc
ld t0, 264(a0)
csrw sepc, t0

ld ra, 0(a0)
ld sp, 8(a0)
ld gp, 16(a0)
ld tp, 24(a0)
ld t0, 32(a0)
ld t1, 40(a0)
ld t2, 48(a0)
ld fp, 56(a0)
ld s1, 64(a0)
// ld a0, 72(a0)
ld a1, 80(a0)
ld a2, 88(a0)
ld a3, 96(a0)
ld a4, 104(a0)
ld a5, 112(a0)
ld a6, 120(a0)
ld a7, 128(a0)
ld s2, 136(a0)
ld s3, 144(a0)
ld s4, 152(a0)
ld s5, 160(a0)
ld s6, 168(a0)
ld s7, 176(a0)
ld s8, 184(a0)
ld s9, 192(a0)
ld s10, 200(a0)
ld s11, 208(a0)
ld t3, 216(a0)
ld t4, 224(a0)
ld t5, 232(a0)
ld t6, 240(a0)

# Load the real a0 from the trap frame
ld a0, 72(a0)

sret
