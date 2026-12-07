ENTRY(_start)

PHDRS {
    image PT_LOAD FLAGS(7);
    stack PT_GNU_STACK FLAGS(6);
}

SECTIONS {
    .text.start 0x40000028 : {
        KEEP(*(.text.start))
    } :image

    .text : { *(.text .text.*) } :image

    .rodata : {
        *(.rodata*)
    } :image

    .init_array ALIGN (8) : {
        __init_array_start = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        __init_array_end = .;
    } :image

    .fini_array ALIGN (8) : {
        __fini_array_start = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.fini_array.*)))
        KEEP(*(.fini_array))
        __fini_array_end = .;
    } :image

    .data : {
        *(.data*)
    } :image

    .bss : {
        *(COMMON*)
        *(.bss*)
    } :image

    ASSERT(_start == 0x40000028, "64-dem requires the entry point at 0x40000028")
}
