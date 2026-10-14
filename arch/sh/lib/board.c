// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2016 Vladimir Zapolskiy <vz@mleia.com>
 */

#include <config.h>
#include <init.h>
#include <string.h>
#include <asm/global_data.h>
#include <asm/sections.h>

DECLARE_GLOBAL_DATA_PTR;

int dram_init(void)
{
	gd->ram_size = get_ram_size((long *)CFG_SYS_SDRAM_BASE,
				    CFG_SYS_SDRAM_SIZE);

	return 0;
}

void relocate_code(ulong start_addr_sp, gd_t *new_gd, ulong relocaddr)
{
	if (new_gd->reloc_off)
		memcpy((void *)new_gd->relocaddr,
		       (void *)(new_gd->relocaddr - new_gd->reloc_off),
		       new_gd->mon_len);

	/*
	 * Code keeps running at the link address, so BSS is at its link
	 * address too.  With OF_SEPARATE the device tree was appended
	 * right there and start.S therefore could not clear BSS early;
	 * by now reloc_fdt() has moved the blob to gd->new_fdt, so clear
	 * BSS before board_init_r() relies on zeroed statics.  Real RAM is
	 * not zero after power up (QEMU's is, which hid this).
	 */
	memset(__bss_start, 0, __bss_end - __bss_start);

	__asm__ __volatile__("mov.l %0, r15\n" : : "m" (new_gd->start_addr_sp));

	while (1)
		board_init_r(new_gd, 0x0);
}
