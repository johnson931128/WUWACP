.section .text
.globl _start
    unimp                       # Starting at RAM base must fail.
_start:
    lui t0, 0x10000             # UART data register
    lla t1, scratch
    ld t2, 0(t1)
    bnez t2, fail
    lla t1, message
loop:
    lbu t2, 0(t1)
    beqz t2, done
    sb t2, 0(t0)
    addi t1, t1, 1
    j loop
done:
    ebreak
fail:
    unimp

.section .data
message: .asciz "Hello World!\n"
.section .bss
.balign 8
scratch: .zero 8
