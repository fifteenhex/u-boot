// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2010
 *   Renesas Solutions Corp.
 *   Nobuhiro Iwamatsu <nobuhiro.iwamatsu.yj@renesas.com>
 */

/*
 * Linux SuperH zImage loading and boot
 */

#include <config.h>
#include <command.h>
#include <env.h>
#include <irq_func.h>
#include <vsprintf.h>
#include <wdt.h>
#include <asm/io.h>
#include <asm/zimage.h>

int do_sh_zimageboot(struct cmd_tbl *cmdtp, int flag, int argc,
		     char *const argv[])
{
	ulong (*zboot_entry)(int, char * const []) = NULL;
	unsigned char *param;
	ulong rd_addr = 0, rd_size = 0;
	char *cmdline;
	char *bootargs;

	if (argc < 3 || argc == 4)
		return CMD_RET_USAGE;

	/* argv[1] holds the address of the zImage */
	zboot_entry = (ulong (*)(int, char * const []))hextoul(argv[1], NULL);
	/* argv[2] holds the address of zero page */
	param = (unsigned char *)hextoul(argv[2], NULL);

	/* argv[3], argv[4]: an initrd/initramfs image in RAM and its size */
	if (argc >= 5) {
		rd_addr = hextoul(argv[3], NULL);
		rd_size = hextoul(argv[4], NULL);
		if (rd_addr & 0xfff) {
			printf("initrd address %08lx is not page aligned\n",
			       rd_addr);
			return CMD_RET_FAILURE;
		}
		if (rd_addr < CFG_SYS_SDRAM_BASE ||
		    rd_addr + rd_size > CFG_SYS_SDRAM_BASE + CFG_SYS_SDRAM_SIZE) {
			printf("initrd %08lx+%lx is outside RAM\n",
			       rd_addr, rd_size);
			return CMD_RET_FAILURE;
		}
	}

	disable_interrupts();

	/* Linux kernel command line */
	cmdline = (char *)param + COMMAND_LINE;
	bootargs = env_get("bootargs");

	/* Clear zero page */
	/* cppcheck-suppress nullPointer */
	memset(param, 0, 0x1000);

	/* Set commandline */
	if (bootargs)
		strcpy(cmdline, bootargs);

	/*
	 * Initrd: the kernel's check_for_initrd() wants LOADER_TYPE set and
	 * INITRD_START as an offset from the start of RAM (__MEMORY_START).
	 */
	if (rd_size) {
		*(u32 *)(param + LOADER_TYPE) = 1;
		*(u32 *)(param + INITRD_START) = rd_addr - CFG_SYS_SDRAM_BASE;
		*(u32 *)(param + INITRD_SIZE) = rd_size;
	}

	/* Boot */
	if (CONFIG_IS_ENABLED(WDT))
		wdt_stop_all();

	zboot_entry(0, NULL);

	return CMD_RET_FAILURE;
}

U_BOOT_CMD(
	zimageboot, 5, 0,	do_sh_zimageboot,
	"Boot zImage for Renesas SH",
	"zimage_addr zeropage_addr [initrd_addr initrd_size]\n"
	"    - start the zImage at zimage_addr with the boot parameter page\n"
	"      (zero page) at zeropage_addr; bootargs becomes the command\n"
	"      line.  initrd_addr/initrd_size describe an initrd or initramfs\n"
	"      image already in RAM (page aligned)."
);
