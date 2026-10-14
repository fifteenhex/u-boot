/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2000
 * Wolfgang Denk, DENX Software Engineering, wd@denx.de.
 */

#ifndef	_IDE_H
#define _IDE_H

#define IDE_BUS(dev)	(dev / (CONFIG_SYS_IDE_MAXDEVICE / CONFIG_SYS_IDE_MAXBUS))

/*
 * Offset of each IDE bus from CONFIG_SYS_ATA_BASE_ADDR.  Initialised from
 * CONFIG_SYS_ATA_IDE0_OFFSET/CONFIG_SYS_ATA_IDE1_OFFSET; a board may
 * overwrite the entries before the driver probes, e.g. with PCI BARs.
 */
extern ulong ide_bus_offset[CONFIG_SYS_IDE_MAXBUS];

/**
 * ide_set_reset() - Assert or de-assert reset for the IDE device
 *
 * This is provided by boards which need to reset the device through another
 * means, e.g. a GPIO.
 *
 * @idereset: 1 to assert reset, 0 to de-assert it
 */
void ide_set_reset(int idereset);

#endif /* _IDE_H */
