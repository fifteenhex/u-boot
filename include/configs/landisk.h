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
 * partition - ext4 on the HDL, FAT on the USL-5P: u-boot.img (read by the
 * SPL), an optional u-boot.env imported at preboot, and the kernel.  On the HDL "ide 0" is the ATP865
 * primary channel and "ide 2" the secondary, so ${bootdevs} names both;
 * a board with a single bus, like the USL-5P with its CompactFlash
 * socket, has only device 0 and asking for the other one just prints
 * "Bad device specification" twice on the way up.
 *
 * loadaddr: the zImage decompressor copies itself to MEMORY_START plus
 * CONFIG_BOOT_LINK_OFFSET (12 MiB on this board) and unpacks the kernel
 * below that with a 4 MiB heap above itself, so the zImage has to sit
 * clear of all of it: 0x8e000000 (32 MiB), with the ramdisk above the
 * image at 0x8e800000.  0x8f000000 is too high, U-Boot reserves it.  An initrd/initramfs
 * (${ramdisk}, used instead of ${rootdev} when the file exists) goes to
 * 0x8e000000 (32 MiB); ${rdargs} is what the smolutils init wants after
 * the "--" separator.  A gzip-compressed erofs/ext2 image is loaded as
 * a classic initrd into /dev/ram0 (no root= then), a cpio.gz is unpacked
 * as initramfs.  ${tftpdir} is a path prefix for the netboot files.
 *
 * ${rootargs} is how a disk root is mounted, for a board that has one
 * rather than running out of RAM: the USL-5P's cards carry two read-only
 * erofs partitions - an update is written into whichever one is not
 * running - so that card's own u-boot.env says "ro rootfstype=erofs" and
 * points ${rootdev} at one of them.  The loads are the generic `load` and
 * `size` rather than ext4load/ext4size because the boot partition is ext4
 * on the HDL and FAT on the USL-5P, which is also what its SPL reads.
 */
#if CONFIG_SYS_IDE_MAXBUS > 1
#define LANDISK_BOOTDEVS	"0 2"
#else
#define LANDISK_BOOTDEVS	"0"
#endif

#define CFG_EXTRA_ENV_SETTINGS \
	"bootpart=1\0" \
	"bootdevs=" LANDISK_BOOTDEVS "\0" \
	"kernel=/boot/zImage\0" \
	"fdtfile=/boot/landisk.dtb\0" \
	"loadaddr=0x8e000000\0" \
	"zeropage=0x8c001000\0" \
	"fdtaddr=0x8c200000\0" \
	"console=ttySC1,9600\0" \
	"rootdev=/dev/sda3\0" \
	"rootargs=rw\0" \
	"setargs=setenv bootargs console=${console} root=${rootdev} " \
		"${rootargs} panic=10 ${othbootargs} ${rdargs}\0" \
	"loadenv=for d in ${bootdevs}; do " \
		"if load ide ${d}:${bootpart} ${loadaddr} /u-boot.env; then " \
			"env import -t ${loadaddr} ${filesize}; " \
			"setenv bootdev ${d}; " \
		"fi; done\0" \
	"findboot=for d in ${bootdevs}; do " \
		"if size ide ${d}:${bootpart} ${kernel}; then " \
			"setenv bootdev ${d}; " \
		"fi; done\0" \
	"bootz=run setargs; " \
		"load ide ${bootdev}:${bootpart} ${loadaddr} ${kernel} && " \
		"zimageboot ${loadaddr} ${zeropage}\0" \
	"bootfit=run setargs; " \
		"load ide ${bootdev}:${bootpart} ${loadaddr} ${kernel} && " \
		"bootm ${loadaddr}\0" \
	"ramdisk=/boot/initrd.gz\0" \
	"tftpdir=\0" \
	"rdaddr=0x8e800000\0" \
	"rdargs=-- smolinit.getty=/dev/ttySC1 smolinit.hostname=landisk " \
		"smolinit.dhcpif=eth0\0" \
	"setrdargs=setenv bootargs console=${console} panic=10 ${othbootargs} " \
		"${rdargs}\0" \
	"bootrd=run setrdargs; " \
		"load ide ${bootdev}:${bootpart} ${loadaddr} ${kernel} && " \
		"load ide ${bootdev}:${bootpart} ${rdaddr} ${ramdisk} && " \
		"zimageboot ${loadaddr} ${zeropage} ${rdaddr} ${filesize}\0" \
	"usbboot=run setrdargs; usb start && " \
		"fatload usb 0:1 ${loadaddr} zImage && " \
		"fatload usb 0:1 ${rdaddr} initrd.gz && " \
		"zimageboot ${loadaddr} ${zeropage} ${rdaddr} ${filesize}\0" \
	"netboot=run setrdargs; " \
		"tftpboot ${loadaddr} ${tftpdir}zImage && " \
		"tftpboot ${rdaddr} ${tftpdir}initrd.gz && " \
		"zimageboot ${loadaddr} ${zeropage} ${rdaddr} ${filesize}\0" \
	"bootcmd_landisk=if test -z \"${bootdev}\"; then run findboot; fi; " \
		"if test -n \"${bootdev}\"; then " \
			"if size ide ${bootdev}:${bootpart} ${ramdisk}; then " \
				"run bootrd; " \
			"else run bootz; fi; " \
		"fi\0"

#endif /* __CONFIG_H */
