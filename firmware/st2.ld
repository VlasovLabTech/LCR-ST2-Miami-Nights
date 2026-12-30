/* Application only. The loader owns the first 32 KiB.
 * A/B settings pages are excluded even from loadable data sections. */
ENTRY(Reset_Handler)
MEMORY {
   ROM (rx)  : ORIGIN = 0x08008000, LENGTH = 220K
   RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 48K
}
_stack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
  .vectors : { KEEP(*(.vectors)) } > ROM
  .text : { *(.text.reset) *(.text*) *(.rodata*) *(.glue_7*) . = ALIGN(4); } > ROM
  .ARM.extab : { *(.ARM.extab*) } > ROM
  .ARM.exidx : { *(.ARM.exidx*) } > ROM
  .data : {
     _data = .; *(.data*) . = ALIGN(4); _edata = .;
  } > RAM AT > ROM
  _load = LOADADDR(.data);
  .bss (NOLOAD) : {
     _bss = .; *(.bss*) *(COMMON) . = ALIGN(8); _end = .;
  } > RAM
  /DISCARD/ : { *(.comment*) *(.note*) }
}
ASSERT(SIZEOF(.vectors) == 480, "vector count")
ASSERT(_stack - _end >= 8192, "less than 8 KiB for MSP")
ASSERT(_load + SIZEOF(.data) <= 0x0803f000, "overlap with nonvolatile settings")
