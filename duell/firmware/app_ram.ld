/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
MEMORY
{
    XIP    (rx)  : ORIGIN = 0x02000120, LENGTH = 0x8DFBC
    PACK   (r)   : ORIGIN = 0x04000000, LENGTH = 0x20000
    RAMX   (rwx) : ORIGIN = 0x01C00000, LENGTH = 0x7F00
    RAM    (rwx) : ORIGIN = 0x01C08000, LENGTH = 72K
    POOL   (rw)  : ORIGIN = 0x01C1A000, LENGTH = 0x5A000
    NOINIT (rw)  : ORIGIN = 0x01C7C000, LENGTH = 0x100
    RAMCODE (rwx): ORIGIN = 0x01C7C100, LENGTH = 0x3C4C
}
PROVIDE(_hot_pad = 0);
SECTIONS
{
    .text : { KEEP(*(.text.crt0)) *(.text*) *(.bench_text*) *(.rodata*) *(.bench_rodata*) . = ALIGN(4); _etext = .; } > XIP
    .ram_text : { _rt_start = .; KEEP(*(.ram_text*)) . = ALIGN(4); _hot_start = .; *(.hotx.*) . = MAX(., _hot_start + _hot_pad); . = ALIGN(4); _rt_end = .; } > RAMCODE AT > PACK
    .data : { . = ALIGN(4); _data_start = .; *(.data*) *(.sdata*) *(.bench_data*) . = ALIGN(4); _data_end = .; } > RAM AT > PACK
    .bss (NOLOAD) : { _bss_start = .; *(.bss*) *(.sbss*) *(COMMON) *(.bench_bss*) . = ALIGN(4); _bss_end = .; } > RAM
    .pool (NOLOAD) : { _pool_start = .; *(.pool) *(.pool.*) . = ALIGN(4); _pool_end = .; } > POOL
    .ramz : { . = ALIGN(4); _rz_start = .; *(.ramz.*) . = ALIGN(4); _rz_end = .; } > POOL AT > PACK
    .ramx : { _rx_start = .; KEEP(*(.c1_text*)) *(.ramx.*) . = ALIGN(4); _rx_end = .; } > RAMX AT > PACK
    _pc_ram_lo = _rx_start;
    .noinit (NOLOAD) : { *(.noinit*) } > NOINIT
    _guard0 = 0x01C74000; _ustack_lo = 0x01C74100; _ustack_top = 0x01C7A000;
    _guard1 = 0x01C7A000; _sstack_lo = 0x01C7A100; _sstack_top = 0x01C7C000;
    ASSERT(_rz_end <= _guard0, "range Z runs into the stack guard")
    /DISCARD/ : { *(.comment) *(.note*) }
}
