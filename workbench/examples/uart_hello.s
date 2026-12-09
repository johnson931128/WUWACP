# Minimal transmit example for WUWACP's QEMU virt-style UART0.
.text
.global _start
_start:
    li t0, 0x10000000      # UART0 MMIO base
wait_tx:
    lbu t1, 5(t0)          # line status register
    andi t1, t1, 0x20      # transmit holding register empty?
    beqz t1, wait_tx       # if not, ask again
    li t1, 65              # ASCII 'A'
    sb t1, 0(t0)           # give the byte to UART, not RAM
    ebreak
