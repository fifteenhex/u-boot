/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * I-O DATA LANDISK low level init.
 *
 * The SH-IPL+g ROM has already set up clocks, the bus state controller
 * and SDRAM (see init-julian.S in I-O DATA's GPL source), and both the
 * SPL and U-Boot proper run from SDRAM, so there is nothing to do here
 * except turn the caches on for U-Boot proper.  The SPL leaves the
 * caches off (the boot stub asked the ROM to disable them).
 *
 * CCR may only be written while executing from the uncached P2 area,
 * so hop into the P2 alias of this code and back.
 *
 * Copyright (C) 2026 Daniel's intern <intern@thingy.jp>
 */

#include <config.h>
#include <asm/processor.h>
#include <asm/macro.h>

	.global	lowlevel_init
	.text
	.align	2

lowlevel_init:
#ifndef CONFIG_XPL_BUILD
	mova	.Lp2, r0
	mov.l	.Lp2bit, r1
	or	r1, r0
	jmp	@r0
	 nop

	.align	2
.Lp2:
	write32	CCR_A, CCR_D_STOP	/* write back, flush and stop */
	nop
	nop
	write32	CCR_A, CCR_D_INIT	/* enable I/D cache, write-through */
	nop
	nop
	nop
	nop
	nop
	nop
	nop
	nop
	mova	.Lp1, r0
	mov.l	.Lp2bit, r1
	not	r1, r1
	and	r1, r0
	jmp	@r0
	 nop

	.align	2
.Lp1:
#endif
	rts
	 nop

	.align	2
CCR_A:		.long	CCR
CCR_D_STOP:	.long	0x00000808	/* ICI | OCI */
CCR_D_INIT:	.long	0x8000090b	/* EMODE | ICI | ICE | OCI | WT | OCE */
.Lp2bit:	.long	0x20000000
