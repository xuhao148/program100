OUTPUT_FORMAT("elf32-sh")
OUTPUT_ARCH(sh)
ENTRY(initialize)
MEMORY {
 rom (rx) : ORIGIN = 0x00300000, LENGTH = 1024K
 ram (rw) : ORIGIN = 0x08100000, LENGTH = 512K
}
SECTIONS {
 .text : { *(.pretext) *(.text*) *(.rodata*) } >rom
 .data : { *(.data*) } >ram AT>rom
 ASSERT(SIZEOF(.data)==0,"startup only supports zero-initialized mutable data")
 .bss (NOLOAD) : ALIGN(4) { _bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); _bss_end = .; } >ram
 .stack (NOLOAD) : ALIGN(16) { _stack_bottom = .; . += DEFINED(__program_stack_bytes) ? __program_stack_bytes : 0x10000; _stack_top = .; } >ram
 /DISCARD/ : { *(.comment) *(.note*) }
}
