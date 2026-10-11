/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * SPL linker script for SuperH boards whose ROM monitor loads the first
 * sector of a disk and jumps to it (SH-IPL+g style, e.g. I-O DATA LANDISK).
 *
 * The image is laid out as a disk image:
 *   sector 0   : position independent boot stub (.text.mbr), a zeroed
 *                partition table at 0x1be and the 0x55aa signature.
 *   sector 1.. : the SPL proper, linked at CONFIG_SPL_TEXT_BASE, where the
 *                stub loads it.  CONFIG_SPL_TEXT_BASE must therefore be
 *                sector-aligned + 0x200; the boot sector sits 0x200 below.
 *
 * Copyright (C) 2026 Daniel's intern <intern@thingy.jp>
 */

#include "config.h"

#ifdef CONFIG_SYS_BIG_ENDIAN
OUTPUT_FORMAT("elf32-shbig-linux", "elf32-shbig-linux", "elf32-sh-linux")
#else
OUTPUT_FORMAT("elf32-sh-linux", "elf32-sh-linux", "elf32-sh-linux")
#endif

OUTPUT_ARCH(sh)

ENTRY(_start)

SECTIONS
{
	. = CONFIG_SPL_TEXT_BASE - 0x200;

	.mbr :
	{
		KEEP(*(.text.mbr))
		. = 0x1be;		/* MBR partition table, filled by the installer */
		LONG(0); LONG(0); LONG(0); LONG(0);
		LONG(0); LONG(0); LONG(0); LONG(0);
		LONG(0); LONG(0); LONG(0); LONG(0);
		LONG(0); LONG(0); LONG(0); LONG(0);
		SHORT(0xaa55);		/* 0x55 0xaa boot signature */
	} =0

	. = CONFIG_SPL_TEXT_BASE;
	reloc_dst = .;

	PROVIDE (_ftext = .);
	PROVIDE (_fcode = .);

	.text :
	{
		KEEP(*/start.o		(.text))
		*(.text*)
		. = ALIGN(4);
	} =0xFF
	PROVIDE (_ecode = .);

	.rodata :
	{
		*(SORT_BY_ALIGNMENT(SORT_BY_NAME(.rodata*)))
		. = ALIGN(4);
	}
	PROVIDE (_etext = .);

	PROVIDE (_fdata = .);
	.data :
	{
		*(.data*)
		. = ALIGN(4);
	}
	PROVIDE (_edata = .);

	PROVIDE (_fgot = .);
	.got :
	{
		*(.got.plt) *(.got)
		. = ALIGN(4);
	}
	PROVIDE (_egot = .);

	__u_boot_list : {
		KEEP(*(SORT(__u_boot_list*)));
		. = ALIGN(8);
	}

	PROVIDE (__init_end = .);
	PROVIDE (reloc_dst_end = .);
	PROVIDE (_end = .);
	PROVIDE (_image_binary_end = .);

	PROVIDE (bss_start = .);
	PROVIDE (__bss_start = .);
	.bss :
	{
		*(.bss*)
		*(COMMON)
		. = ALIGN(8);
	}
	PROVIDE (bss_end = .);
	PROVIDE (__bss_end = .);
}

#ifdef CONFIG_SPL_MAX_SIZE
ASSERT(_end - (CONFIG_SPL_TEXT_BASE - 0x200) <= CONFIG_SPL_MAX_SIZE, \
       "SPL image too large for the sectors the boot stub reads");
#endif

#ifdef CONFIG_SPL_BSS_MAX_SIZE
ASSERT(__bss_end - __bss_start <= CONFIG_SPL_BSS_MAX_SIZE, \
       "SPL BSS too large");
#endif
