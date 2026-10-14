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
 * IDE: the drive hangs off the Artop ATP865 PCI IDE controller.  The IDE
 * driver binds to it through its PCI id and takes the port offsets from
 * the BARs; CONFIG_SYS_ATA_BASE_ADDR is the SH7751 PCI I/O window.
 *
 * The SH7751's own Area 5/6 channels (0xb4000000/0xb8000000, used by the
 * 2002 ROM source and the Linux CF driver) do not answer on the board
 * tested; its ROM boots from the ATP865 as well.
 */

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
	 * PCI has been enumerated (PCI_INIT_R), so the ATP865 is bound.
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
