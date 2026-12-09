# Queue BC through the workbench UART RX entry; this echoes exactly two bytes.
.text
.global _start
_start:
    li t0, 0x10000000
    li t2, 2
wait_rx:
    lbu t1, 5(t0)       # Ask whether at least one byte is waiting.
    andi t1, t1, 1
    beqz t1, wait_rx
    lbu t1, 0(t0)       # Take the oldest byte.
    sb t1, 0(t0)        # Echo through TX at the same offset.
    addi t2, t2, -1
    bnez t2, wait_rx
    ebreak
