// SPDX-License-Identifier: GPL-2.0+
/*
 * I-O DATA LANDISK (SH7751R) board support
 *
 * Copyright (C) 2026 Daniel's intern <intern@thingy.jp>
 */

#include <command.h>
#include <dm.h>
#include <init.h>
#include <asm/io.h>
#include <asm/processor.h>
#include "landisk.h"

/*
 * The on-chip Area 5 (CF, "ide 0") and Area 6 (HDD, "ide 2") channels
 * are not on PCI and have no device tree node, so bind the legacy IDE
 * driver as platform data.  CONFIG_SYS_ATA_* in the defconfig describe
 * the register layout the SH-IPL+g ROM and the vendor kernel use.
 */
U_BOOT_DRVINFO(landisk_ide) = {
	.name = "ide",
};

int checkboard(void)
{
	puts("BOARD: I-O DATA LANDISK (SH7751R)\n");
	return 0;
}

int board_early_init_f(void)
{
	/* mask the board interrupts, acknowledge a pending power switch */
	writeb(0x00, PA_IMASK);
	writeb(0x00, PA_PWRINT_CLR);
	/* power LED steady on */
	writeb(readb(PA_LED) | LED_PWR, PA_LED);

	return 0;
}

int board_late_init(void)
{
	/*
	 * Probe the IDE buses now so "ide 0"/"ide 2" exist for the
	 * environment scripts without an explicit "ide reset".
	 */
	uclass_probe_all(UCLASS_IDE);

	return 0;
}

#ifdef CONFIG_CMD_POWEROFF
int do_poweroff(struct cmd_tbl *cmdtp, int flag, int argc, char *const argv[])
{
	puts("Powering off\n");
	writeb(0x01, PA_SHUTDOWN);
	while (1)
		;
	return 0;
}
#endif
