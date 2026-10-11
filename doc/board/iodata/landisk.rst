.. SPDX-License-Identifier: GPL-2.0+

I-O DATA LANDISK (SH7751R)
==========================

The LANDISK family are small NAS boxes from I-O DATA built around the
Renesas SH7751R at 266 MHz with 64 MiB of SDRAM: HDL-U, HDL-AV, HDL-W and
HDLM-U (Japan), UHDL-160U/300U (US), Plextor PX-EH16L/25L/40L (EU), the
SuperTank LAN Tank kit and the disk-less USL-5P with a CompactFlash slot.
The board (I-O DATA codename "Julian") has a Realtek RTL8139C+, an Artop
ATP865 PCI IDE controller, NEC uPD720101 USB and a small CPLD for LEDs,
switches, IDE enables and the board interrupt mask.

Boot ROM
--------

The 512 KiB flash holds **SH IPL+g 0.9**, the GPL LinuxSH monitor, as
modified by I-O DATA.  It initialises clocks, BSC and SDRAM, probes the
IDE/CF device, then reads **LBA 0 of the disk to 0x8c200000 and jumps
there**, one sector, no arguments, MMU off, interrupts enabled.  It never
reads the console: the prompt is hard-wired to ``b`` (boot).  Nothing in
flash needs to change to run U-Boot.

The ROM leaves a BIOS-style service table behind ``trapa #0x3f``
(function in r0, arguments r4..r7, result r0).  The functions U-Boot uses:

======  ==============================================================
r0      Function
======  ==============================================================
0       serial output, r4 = buffer, r5 = length
2       read sectors, r4 = device (0), r5 = LBA, r6 = buffer, r7 = count
6       cache control, r4 = 0 enable / 1 disable
32      put string, r4 = NUL terminated string
======  ==============================================================

The ROM keeps its data and stack in 0x8c000000..0x8c001000 and its trap
vector in flash, so the services stay usable as long as that page is
left alone.

How U-Boot is laid out on the disk
----------------------------------

``spl/u-boot-spl.bin`` is a disk image:

* sector 0: a position independent stub (``board/iodata/landisk/spl_mbr.S``),
  a zeroed MBR partition table at offset 0x1be and the 0x55aa signature.
  The ROM loads it to 0x8c200000.  It asks the ROM to disable the caches,
  reads sectors 1..127 to ``CONFIG_SPL_TEXT_BASE`` (0x8ff00200) with
  service 2 and jumps there.
* sectors 1..n: the SPL proper (about 15 KiB).  It wraps the ROM read
  service in a legacy ``blk_desc``, mounts the ext4 file system on MBR
  partition ``CONFIG_SPL_LANDISK_BOOT_PART`` (default 1) and loads
  ``u-boot.img`` (``CONFIG_SPL_FS_LOAD_PAYLOAD_NAME``) to 0x8f800000.
  Because the SPL uses the ROM for all disk access it does not care
  whether the boot device is the Area 5 CF (USL-5P) or the Area 6 HDD
  (HDL series).

Consequently **the first partition must start at LBA 128 or later**
(any modern partitioner that aligns to 1 MiB, LBA 2048, is fine) and it
must be ext4 (ext2/3 also work) containing ``u-boot.img`` in its root.

U-Boot proper runs from 0x8f800000, enables the caches in
``lowlevel_init``, uses the SCIF1 console (ttySC1 on the CN7 header,
3.3 V, 115200 8N1; the ROM itself prints at 9600) and the driver model
SH7751 PCI host with the RTL8139 driver.  The two on-chip IDE channels
are available through the legacy IDE driver as ``ide 0`` (Area 5, the CF
slot) and ``ide 2`` (Area 6, the HDD channel).  The ATP865 PCI IDE
controller is enumerated too; its BARs are not used by the IDE driver.

Default environment
-------------------

``preboot`` runs ``loadenv``: it looks for ``/u-boot.env`` on partition
``bootpart`` of ``ide 0`` and ``ide 2`` and imports it as text
(``key=value`` lines).  ``bootcmd`` runs ``bootcmd_landisk``, which finds
the first IDE device that has ``${kernel}`` (``/boot/zImage``) on the boot
partition, builds ``bootargs`` from ``console``, ``rootdev`` and
``othbootargs``, loads the zImage to ``loadaddr`` and starts it with
``zimageboot ${loadaddr} ${zeropage}``.  Set ``kernel=/boot/zImage.itb``
and ``run bootfit`` instead to boot a FIT image with ``bootm``.

Building
--------

.. code-block:: bash

   make landisk_defconfig
   make CROSS_COMPILE=sh4-linux-

Products: ``spl/u-boot-spl.bin`` (disk sectors 0..n) and ``u-boot.img``.

Installing
----------

On a PC with the LANDISK disk or CF card attached as ``/dev/sdX``:

1. Partition the disk with partition 1 starting at LBA 2048 (or at least
   128), type Linux, and format it as ext4 (``mkfs.ext4 -O ^64bit``).  The
   remaining partitions are free for the OS, e.g. swap and root.
2. Write the stub into the MBR, keeping the partition table::

      dd if=spl/u-boot-spl.bin of=/dev/sdX bs=446 count=1 conv=notrunc

3. Write the rest of the SPL into the sectors after the MBR::

      dd if=spl/u-boot-spl.bin of=/dev/sdX bs=512 skip=1 seek=1 conv=notrunc

4. Mount partition 1 and copy ``u-boot.img`` to its root, optionally a
   ``u-boot.env`` text file and ``boot/zImage``.

Repeat steps 2 and 3 after every SPL rebuild; ``u-boot.img`` is just a
file and can be replaced from the running system.

To go back to the original firmware, restore the MBR (sh-lilo first
stage) from a backup; the ROM is untouched.

Testing without hardware
------------------------

QEMU's ``r2d`` machine has the same SoC, SCIF and PCI layout, but no ROM.
A small SH-IPL+g look-alike that implements the trap services on QEMU's
devices lives outside the tree (``/workspace/files/landisk/qemu-ipl`` in
the development VM, see the research notes).  With it in a 16 MiB pflash
image and a disk built as above::

   qemu-system-sh4 -M r2d -nographic \
       -drive if=pflash,format=raw,file=fakeipl-flash.img \
       -drive if=ide,format=raw,file=landisk-disk.img \
       -nic user,model=rtl8139 -serial null -serial mon:stdio -monitor none

runs the complete chain to the U-Boot prompt.  QEMU's IDE registers are
not where the LANDISK's are, so ``ide`` inside U-Boot proper finds no
disk there.

Known gaps
----------

* Not yet run on real hardware.  Items to confirm first: the SCIF baud
  divider at 33.33 MHz, that Area 6 is the HDD channel on every HDL
  model, the CPLD LED bit, and whether the ATP865 binding of the IDE
  driver needs to be suppressed.
* No driver for the CPLD interrupt mask, push buttons or the RS5C313 RTC;
  the power button is not read.
* No support for writing the boot stub from U-Boot itself.
