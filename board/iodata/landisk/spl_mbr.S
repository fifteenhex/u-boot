/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * I-O DATA LANDISK: boot sector stub for the SPL.
 *
 * SH-IPL+g (the ROM monitor in the LANDISK flash) reads LBA 0 of the
 * IDE/CF disk into RAM at 0x8c200000 and jumps there with the MMU off.
 * Nothing else is passed.  This stub is linked 0x200 below
 * CONFIG_SPL_TEXT_BASE but executes at 0x8c200000, so it may only use
 * PC-relative references to itself and absolute references to the area
 * it loads.
 *
 * It asks the ROM to switch the caches off, loads sectors 1..127 (the
 * rest of u-boot-spl.bin) to CONFIG_SPL_TEXT_BASE through the ROM's
 * READ SECTORS service, and jumps to the SPL entry point there.
 * The first partition of the disk must therefore start at LBA 128 or
 * later.
 *
 * The 64 byte partition table at offset 0x1be and the 0x55aa signature
 * are provided by the linker script; the installer must merge the real
 * partition table into sector 0 before writing it.
 *
 * Copyright (C) 2026 Daniel's intern <intern@thingy.jp>
 */

#include <config.h>

#define SPL_LOAD_SECTORS	127

	.section .text.mbr, "ax"
	.align	2
	.global	_mbr_start
_mbr_start:
	/* caches off (and written back) while we run from RAM */
	mov	#6, r0			/* IPL_BIOS_CACHE */
	mov	#1, r4			/* IPL_CACHE_DISABLE */
	trapa	#0x3f

	/* temporary stack just below the load area, i.e. over the
	 * unused first sector in link space */
	mov.l	.Lload, r15

	/* READ SECTORS: dev 0, LBA 1, count SPL_LOAD_SECTORS, to .Lload */
	mov	#2, r0			/* IPL_BIOS_READ_SECTORS */
	mov	#0, r4			/* device 0 (the disk the ROM booted) */
	mov	#1, r5			/* LBA 1 */
	mov.l	.Lload, r6		/* buffer */
	mov	#SPL_LOAD_SECTORS, r7
	trapa	#0x3f
	cmp/pz	r0
	bf	.Lfail

	mov.l	.Lentry, r0
	jmp	@r0
	 nop

.Lfail:
	mova	.Lmsg, r0
	mov	r0, r4
	mov	#32, r0			/* IPL_BIOS_PUTS */
	trapa	#0x3f
1:	bra	1b
	 nop

	.align	2
.Lload:	.long	_start			/* CONFIG_SPL_TEXT_BASE */
.Lentry:
	.long	_start
.Lmsg:	.asciz	"\r\nU-Boot SPL: sector read failed\r\n"
