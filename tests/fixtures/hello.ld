ENTRY(_start)
PHDRS {
    code PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
}
SECTIONS {
    . = 0x80000000;
    .text : { *(.text*) } :code
    . = 0x80001000;
    .data : { *(.data*) } :data
    .bss : { *(.bss*) } :data
}
