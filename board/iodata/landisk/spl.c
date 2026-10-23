// SPDX-License-Identifier: GPL-2.0+
/*
 * I-O DATA LANDISK SPL: load u-boot.img from the boot disk using the
 * SH-IPL+g ROM's READ SECTORS service.
 *
 * The ROM has already identified the IDE/CF device it booted from
 * (Area 5 CF on the USL-5P, Area 6 HDD on the HDL series) and keeps a
 * BIOS-style service table behind trapa #0x3f.  Using it means the SPL
 * needs no IDE driver and works the same on every LANDISK model.  The
 * ROM's own data and stack live in 0x8c000000..0x8c001000 and its trap
 * vector is in flash, so they stay intact while we use it.
 *
 * Copyright (C) 2026 Daniel's intern <intern@thingy.jp>
 */

#include <blk.h>
#include <hang.h>
#include <init.h>
#include <log.h>
#include <part.h>
#include <spl.h>
#include <string.h>
#include <asm/global_data.h>
#include <asm/io.h>
#include <linux/types.h>
#include "landisk.h"

DECLARE_GLOBAL_DATA_PTR;

static long ipl_bios_call(long func, long a0, long a1, long a2, long a3)
{
	register long r0 __asm__("r0") = func;
	register long r4 __asm__("r4") = a0;
	register long r5 __asm__("r5") = a1;
	register long r6 __asm__("r6") = a2;
	register long r7 __asm__("r7") = a3;

	__asm__ __volatile__("trapa #0x3f"
			     : "=z"(r0)
			     : "0"(r0), "r"(r4), "r"(r5), "r"(r6), "r"(r7)
			     : "memory");

	return r0;
}

static ulong ipl_block_read(struct blk_desc *desc, lbaint_t start,
			    lbaint_t blkcnt, void *buffer)
{
	ulong done = 0;
	u8 *p = buffer;

	while (done < blkcnt) {
		/* the ROM issues one ATA command: 1..256 sectors */
		ulong n = min_t(ulong, blkcnt - done, 256);

		if (ipl_bios_call(IPL_BIOS_READ_SECTORS, 0, start + done,
				  (long)p, n) < 0) {
			printf("spl: ROM read failed at LBA %lu\n",
			       (ulong)(start + done));
			break;
		}
		done += n;
		p += n * 512;
	}

	return done;
}

u32 spl_boot_device(void)
{
	return BOOT_DEVICE_BOARD;
}

static int spl_landisk_load_image(struct spl_image_info *spl_image,
				  struct spl_boot_device *bootdev)
{
	static struct blk_desc desc;

	memset(&desc, 0, sizeof(desc));
	desc.uclass_id = UCLASS_IDE;
	desc.devnum = 0;
	desc.type = DEV_TYPE_HARDDISK;
	desc.blksz = 512;
	desc.log2blksz = 9;
	desc.lba = 0x0fffffff;		/* unknown; only used for bounds */
	desc.block_read = ipl_block_read;
	desc.part_type = PART_TYPE_UNKNOWN;
	part_init(&desc);

	/*
	 * Which filesystem the boot partition holds is a board's choice, not
	 * this code's: the HDL's disk is one ext4 partition with everything
	 * in it, while the USL-5P's CompactFlash starts with a FAT one so
	 * that a card can be written from anything. Only one of the two
	 * readers is linked into an SPL this size, so this is a #if and not
	 * a run-time test.
	 */
#if defined(CONFIG_SPL_FS_FAT)
	return spl_load_image_fat(spl_image, bootdev, &desc,
				  CONFIG_SPL_LANDISK_BOOT_PART,
				  CONFIG_SPL_FS_LOAD_PAYLOAD_NAME);
#elif defined(CONFIG_SPL_FS_EXT4)
	return spl_load_image_ext(spl_image, bootdev, &desc,
				  CONFIG_SPL_LANDISK_BOOT_PART,
				  CONFIG_SPL_FS_LOAD_PAYLOAD_NAME);
#else
#error "the LANDISK SPL needs SPL_FS_FAT or SPL_FS_EXT4 to find u-boot.img"
#endif
}
SPL_LOAD_IMAGE_METHOD("LANDISK ROM disk", 0, BOOT_DEVICE_BOARD,
		      spl_landisk_load_image);

static void show_bsc(void)
{
	/*
	 * Bus state controller as the ROM left it.  Printed so a serial log
	 * can be compared with what U-Boot proper sees later (bdinfo/md).
	 */
	printf("BSC: BCR1 %08x BCR2 %04x WCR1 %08x WCR2 %08x WCR3 %08x\n",
	       readl(0xff800000), readw(0xff800004), readl(0xff800008),
	       readl(0xff80000c), readl(0xff800010));
	printf("     MCR %08x PCR %04x\n", readl(0xff800014), readw(0xff800018));
	printf("     CPLD %02x %02x %02x %02x %02x %02x %02x %02x\n",
	       readb(0xb0000000), readb(0xb0000001), readb(0xb0000002),
	       readb(0xb0000003), readb(0xb0000004), readb(0xb0000005),
	       readb(0xb0000006), readb(0xb0000007));
}

void board_init_f(ulong dummy)
{
	/* start.S has zeroed gd and set gd->malloc_base */
	if (spl_early_init())
		hang();

	preloader_console_init();
	show_bsc();

	board_init_r(NULL, 0);
}

