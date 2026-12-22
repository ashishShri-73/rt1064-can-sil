/* i.MX RT1064 RAM image: code in ITCM (128 KB), data + heap + stack in DTCM (128 KB)
 * Default FlexRAM fuse configuration. Loaded by Renode or a debugger (no XIP boot header). */
MEMORY
{
  ITCM (rx)  : ORIGIN = 0x00000000, LENGTH = 128K
  DTCM (rw)  : ORIGIN = 0x20000000, LENGTH = 128K
}
ENTRY(Reset_Handler)
__StackSize = 0x2000;
SECTIONS
{
  .text : {
    KEEP(*(.isr_vector))
    *(.text*) *(.rodata*)
    . = ALIGN(4);
  } > ITCM
  .ARM.exidx : { *(.ARM.exidx*) } > ITCM
  __data_load__ = LOADADDR(.data);
  .data : {
    __data_start__ = .; *(.data*) . = ALIGN(4); __data_end__ = .;
  } > DTCM AT > ITCM
  .bss (NOLOAD) : {
    __bss_start__ = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end__ = .;
    end = .; __end__ = .;
  } > DTCM
  .heap (NOLOAD) : { . = . + 0x1000; } > DTCM
  __StackTop = ORIGIN(DTCM) + LENGTH(DTCM);
  __StackLimit = __StackTop - __StackSize;
  ASSERT(__StackLimit >= ., "DTCM overflow")
}
