/* Legacy RAM-loader layout: official ST Target.icf starts at 0x20000004;
   Dev_Inf is a separate non-executable information segment at address zero. */
ENTRY(Init)
PHDRS { Loader PT_LOAD FLAGS(7); SgInfo PT_LOAD FLAGS(4); }
MEMORY {
  RAM (rwx) : ORIGIN = 0x20000004, LENGTH = 0x2EFFC
  DEVINFO (r) : ORIGIN = 0, LENGTH = 0x100
}
SECTIONS {
  .text : { KEEP(*(.text.Init)) *(.text*) *(.rodata*) . = ALIGN(4); } >RAM :Loader
  .data : { *(.data*) . = ALIGN(4); } >RAM :Loader
  .bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(8); __loader_end__ = .; } >RAM :Loader
  .Dev_info 0 : { KEEP(*(.Dev_info)) } >DEVINFO :SgInfo
  /DISCARD/ : { *(.comment*) *(.ARM.exidx*) *(.ARM.extab*) *(.eh_frame*) }
}
ASSERT(__loader_end__ < 0x2002F000, "Leave RAM for tool buffers and stack")
