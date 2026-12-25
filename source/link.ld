ENTRY(vectors)
_estack = 0x20004000;
MEMORY { FLASH (rx) : ORIGIN = 0x08002000, LENGTH = 119K  RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 15K }
SECTIONS {
  .text : { KEEP(*(.isr)) *(.text*) *(.rodata*) . = ALIGN(4); } >FLASH
  .data : { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } >RAM AT>FLASH
  _sidata = LOADADDR(.data);
  .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } >RAM
  /DISCARD/ : { *(.ARM.exidx*) *(.comment) *(.ARM.attributes) }
}
