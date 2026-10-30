ENTRY(probe_entry)
MEMORY { XIP (rx) : ORIGIN = 0x00DA4000, LENGTH = 0x4000 }
SECTIONS {
  .text 0x00DA4000 : {
    KEEP(*(.text.probe_entry))
    *(.text .text.*)
    *(.rodata .rodata.*)
    . = ALIGN(4);
  } > XIP
  /DISCARD/ : { *(.ARM.exidx*) *(.comment) *(.debug*) *(.note*) }
}
sl_lcd_write       = 0x00D637AB;
sl_lv_timer_create = 0x00D59021;
