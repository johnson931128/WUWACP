OUTPUT_ARCH(riscv)
ENTRY(_start)
SECTIONS
{
  . = 0x80000000;
  .text : { *(.text .text.*) }
  .rodata : { *(.rodata .rodata.* .srodata .srodata.*) }
  .data : { *(.data .data.* .sdata .sdata.* .got .got.*) }
  .bss (NOLOAD) : { *(.bss .bss.* .sbss .sbss.*) *(COMMON) }
  ASSERT(DEFINED(_start), "Define a global _start label in .text")
  ASSERT(_start == 0x80000000, "_start must be the first instruction in .text")
  ASSERT(. <= 0x800f0000, "Program exceeds workbench RAM below the reserved stack")
}
