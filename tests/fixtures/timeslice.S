# WUWAOS user ABI. Keep the hart busy across several 50 ms quanta.
.section .text.entry
.globl _user_start
_user_start:
    li t0, 1500000
1:
    addi t0, t0, -1
    bnez t0, 1b
    li a0, 37
    li a7, 3  # SYS_EXIT
    ecall
    unimp
