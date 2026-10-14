/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * I-O DATA LANDISK (SH7751R)
 *
 * Copyright (C) 2026 Daniel's intern <intern@thingy.jp>
 */

#ifndef __CONFIG_H
#define __CONFIG_H

#define __LITTLE_ENDIAN__	1

/* 64 MiB SDRAM in Area 3, P1 alias */
#define CFG_SYS_SDRAM_BASE	0x8C000000
#define CFG_SYS_SDRAM_SIZE	0x04000000

#define CFG_SYS_BOOTMAPSZ	(8 * 1024 * 1024)

/*
 * Default environment.  Everything U-Boot needs lives on the first
 * partition (ext4): u-boot.img (read by the SPL), an optional u-boot.env
 * imported at preboot, and the kernel.  "ide 0" is the ATP865 primary
 * channel, "ide 2" the secondary; the loop tries both.
 *
 * loadaddr: the SH zImage decompresses the kernel in place to
 * MEMORY_START + 0x2000 and a current kernel reaches past 0x8c600000,
 * so the zImage itself must sit above that; 0x8d000000 (16 MiB) leaves
 * room for a 10 MiB kernel on a 64 MiB box.
 */
#define CFG_EXTRA_ENV_SETTINGS \
	"bootpart=1\0" \
	"kernel=/boot/zImage\0" \
	"fdtfile=/boot/landisk.dtb\0" \
	"loadaddr=0x8d000000\0" \
	"zeropage=0x8c001000\0" \
	"fdtaddr=0x8c200000\0" \
	"console=ttySC1,9600\0" \
	"rootdev=/dev/sda3\0" \
	"setargs=setenv bootargs console=${console} root=${rootdev} rw " \
		"panic=10 ${othbootargs}\0" \
	"loadenv=for d in 0 2; do " \
		"if ext4load ide ${d}:${bootpart} ${loadaddr} /u-boot.env; then " \
			"env import -t ${loadaddr} ${filesize}; " \
			"setenv bootdev ${d}; " \
		"fi; done\0" \
	"findboot=for d in 0 2; do " \
		"if ext4size ide ${d}:${bootpart} ${kernel}; then " \
			"setenv bootdev ${d}; " \
		"fi; done\0" \
	"bootz=run setargs; " \
		"ext4load ide ${bootdev}:${bootpart} ${loadaddr} ${kernel} && " \
		"zimageboot ${loadaddr} ${zeropage}\0" \
	"bootfit=run setargs; " \
		"ext4load ide ${bootdev}:${bootpart} ${loadaddr} ${kernel} && " \
		"bootm ${loadaddr}\0" \
	"bootcmd_landisk=if test -z \"${bootdev}\"; then run findboot; fi; " \
		"if test -n \"${bootdev}\"; then run bootz; fi\0"

#endif /* __CONFIG_H */
