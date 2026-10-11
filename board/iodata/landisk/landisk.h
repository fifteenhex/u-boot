/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * I-O DATA LANDISK (SH7751R, board codename "Julian") glue registers.
 *
 * All of these are byte-wide registers in the board CPLD at Area 4
 * (P2 address 0xb0000000).  Names follow the vendor's 2.4 kernel
 * (include/asm-sh/iodata_julian.h) and mainline mach-landisk.
 *
 * Copyright (C) 2026 Daniel's intern <intern@thingy.jp>
 */

#ifndef __LANDISK_H__
#define __LANDISK_H__

#define LANDISK_CPLD_BASE	0xb0000000
#define PA_ATARST		(LANDISK_CPLD_BASE + 0)	/* ATA/FATA access control */
#define PA_LED			(LANDISK_CPLD_BASE + 1)	/* LED control */
#define PA_STATUS		(LANDISK_CPLD_BASE + 2)	/* switch status */
#define PA_SHUTDOWN		(LANDISK_CPLD_BASE + 3)	/* write 1: power off */
#define PA_PCIPME		(LANDISK_CPLD_BASE + 4)	/* PCI PME status */
#define PA_IMASK		(LANDISK_CPLD_BASE + 5)	/* board IRQ mask */
#define PA_PWRINT_CLR		(LANDISK_CPLD_BASE + 6)	/* power switch IRQ clear */

/* PA_LED bits (kogiidena's sh-lilo-selk and landisk-tools) */
#define LED_PWR			0x01
/* PA_STATUS bits, active low */
#define BTN_SEL			0x01
#define BTN_CPY			0x02
#define BTN_RMV			0x04
#define BTN_PWR			0x10

/*
 * SH-IPL+g BIOS calls: trapa #0x3f with the function number in r0 and
 * arguments in r4..r7, result in r0.  See doc/board/iodata/landisk.rst.
 */
#define IPL_BIOS_SERIAL_OUT	0
#define IPL_BIOS_SERIAL_IN	1
#define IPL_BIOS_READ_SECTORS	2
#define IPL_BIOS_FEATURE	3
#define IPL_BIOS_MEMSIZE	4
#define IPL_BIOS_CACHE		6
#define IPL_BIOS_SHUTDOWN	11
#define IPL_BIOS_PUTS		32

#define IPL_CACHE_ENABLE	0
#define IPL_CACHE_DISABLE	1

/* Where SH-IPL+g puts sector 0 of the boot disk and jumps to */
#define IPL_RAM_BOOT		0x8c200000

#endif /* __LANDISK_H__ */
