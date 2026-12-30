ENTRY(entree)
SECTIONS { . = 0x81200000; .tout : { *(.entree) *(.text*) *(.rodata*) *(.data*) *(.sdata*) *(.bss*) *(.sbss*) *(COMMON) . = ALIGN(32); } /DISCARD/ : { *(.comment) *(.eh_frame*) *(.gnu*) } }
