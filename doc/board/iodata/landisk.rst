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
3.3 V, 9600 8N1, the same speed as the ROM so one terminal setting shows
the whole boot) and the driver model SH7751 PCI host with the RTL8139
driver.  The disk is reached through the Artop ATP865 PCI IDE controller:
the legacy IDE driver binds to it by PCI id, takes the port addresses
from its BARs (in the SH7751 PCI I/O window at 0xfe240000) and offers the
primary channel as ``ide 0`` and the secondary as ``ide 2``.  The SH7751's
own Area 5/6 IDE channels that the 2002 ROM source and the Linux CF driver
describe do not answer on the hardware tested (a LANDISK whose ROM also
boots from the ATP865); they are not configured.

A driver for the SH7751 on-chip watchdog exists (``CONFIG_WDT_SH7750``)
but is not enabled for this board.  On the hardware tested the WDT, put
into watchdog mode by hand with the longest prescaler, reset the chip
after about 2 ms instead of the 31 ms that the same counter measures in
interval-timer mode, and after that reset the board stays silent (no ROM
banner) until it is power-cycled.  It therefore cannot serve as a
recovery mechanism here.  The driver is kept for experiments on other
SH7750-family boards; when enabled it is kicked from ``schedule()`` and
the serial output loop and stopped before ``zimageboot``/``bootm``.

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

Creating a bootable drive
-------------------------

Everything is done from a PC; the LANDISK itself only needs its drive
swapped.  The disk (or the USL-5P's CompactFlash card) appears on the PC
as ``/dev/sdX`` below.  All commands need root.

Requirements imposed by the boot ROM and the SPL:

* MBR partitioning (the ROM and sh-lilo only know MBR; GPT is not read
  by the SPL).
* Partition 1 starts at LBA 128 or later, because sectors 1..127 hold the
  SPL.  Any partitioner that aligns to 1 MiB (LBA 2048) satisfies this.
* Partition 1 is ext2/3/4 and holds ``u-boot.img`` in its root directory.
  Keep it small (64 MiB is plenty) and do not enable 64-bit block numbers
  (``-O ^64bit``), the SPL's ext4 code is the minimal U-Boot one.
* Nothing else is required.  The remaining partitions are for the OS.

Back up the original disk first
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The factory disk carries sh-lilo in the MBR and the vendor Linux 2.4
system in partition 1.  Save at least the first 128 sectors and the
partition table so the box can be restored::

   dd if=/dev/sdX of=landisk-mbr-128.bin bs=512 count=128
   sfdisk -d /dev/sdX > landisk-partitions.txt

A full ``dd`` image of the vendor system partition is cheap and lets you
get the stock firmware back without the vendor installer.

Partition
^^^^^^^^^

Example for a HDD or CF card that will carry U-Boot plus a Linux
system: a 64 MiB boot partition, 256 MiB swap and the rest as root.
``sfdisk`` takes the layout on stdin::

   sfdisk /dev/sdX <<'EOF'
   label: dos
   unit: sectors
   /dev/sdX1 : start=2048,   size=131072, type=83, bootable
   /dev/sdX2 : start=133120, size=524288, type=82
   /dev/sdX3 : start=657408,              type=83
   EOF

Then create the file systems::

   mkfs.ext4 -O ^64bit -L landisk-boot /dev/sdX1
   mkswap /dev/sdX2
   mkfs.ext4 -L landisk-root /dev/sdX3

With these numbers the root file system is ``/dev/sda3`` on the HDL
series (the HDD is the first disk the kernel sees) and ``/dev/hda3`` or
``/dev/sda3`` on the USL-5P depending on the kernel's CF driver; adjust
``rootdev`` in the environment accordingly.

Write the SPL
^^^^^^^^^^^^^

``spl/u-boot-spl.bin`` is a disk image whose first sector contains an
empty partition table, so the MBR is written in two parts to keep the
table that ``sfdisk`` just created:

.. code-block:: bash

   # boot code only, bytes 0..445 of sector 0
   dd if=spl/u-boot-spl.bin of=/dev/sdX bs=446 count=1 conv=notrunc
   # the rest of the SPL into sectors 1..n
   dd if=spl/u-boot-spl.bin of=/dev/sdX bs=512 skip=1 seek=1 conv=notrunc
   sync

The 0x55aa signature at the end of sector 0 is already there from
``sfdisk``.  Check with ``sfdisk -V /dev/sdX`` that the table is still
valid, and with::

   cmp -n 446 spl/u-boot-spl.bin /dev/sdX && echo "stub ok"

that the stub landed.  Repeat both ``dd`` commands after every rebuild of
the SPL; the partition table is never touched by them.

Fill the boot partition
^^^^^^^^^^^^^^^^^^^^^^^

Mount partition 1 and copy the pieces::

   mount /dev/sdX1 /mnt
   cp u-boot.img /mnt/
   mkdir -p /mnt/boot
   cp /path/to/zImage /mnt/boot/zImage          # optional, see below
   cp /path/to/u-boot.env /mnt/                 # optional, see below
   umount /mnt

``u-boot.img`` is the only mandatory file.  Replacing it from a running
Linux on the box is the normal way to update U-Boot; the SPL rarely
needs rewriting.

Updating files from U-Boot
^^^^^^^^^^^^^^^^^^^^^^^^^^

``ext4write`` can replace a kernel or the environment file in place, which
together with ``tftpboot`` means the box can update itself::

   => tftpboot ${loadaddr} zImage
   => ext4write ide 0:1 ${loadaddr} /boot/zImage ${filesize}

This only works if the file system was made without metadata checksums
(``-O ^metadata_csum``), because U-Boot's ext4 writer does not maintain
them; on a file system made with the mke2fs defaults the write fails with
``** Error ext4fs_write() **``.

The environment file
^^^^^^^^^^^^^^^^^^^^

U-Boot keeps no environment on the box (``ENV_IS_NOWHERE``).  At every
boot ``preboot`` runs ``loadenv``, which looks for ``/u-boot.env`` on
partition ``bootpart`` (default 1) of ``ide 0`` and ``ide 2`` and imports
it with ``env import -t``.  The file is plain text, one ``name=value``
per line, no quotes::

   console=ttySC1,9600
   rootdev=/dev/sda3
   othbootargs=panic=10
   kernel=/boot/zImage
   bootdelay=1

Anything set there overrides the built-in defaults; ``saveenv`` is not
available, edit the file instead.  To stop at the prompt once, hold a
key on the serial console during ``bootdelay``.

Ramdisk
^^^^^^^

``bootcmd`` boots ``${kernel}`` with ``${ramdisk}`` (``/boot/initrd.gz``)
as an initrd when that file exists on the boot partition, else with
``root=${rootdev}``.  The initrd is loaded to ``rdaddr`` (0x8e000000) and
passed to ``zimageboot`` as its third and fourth argument; a cpio.gz is
unpacked as initramfs, a gzip-compressed file system image (erofs, ext2)
is copied to ``/dev/ram0`` and mounted as root.  ``rdargs`` holds what
goes after ``--`` on the command line, by default the smolutils init
settings ``smolinit.getty=/dev/ttySC1 smolinit.hostname=landisk
smolinit.dhcpif=eth0``.  ``run netboot`` fetches ``${tftpdir}zImage`` and
``${tftpdir}initrd.gz`` from ``serverip`` instead.

Kernel
^^^^^^

Two ways to boot Linux are provided in the default environment:

* ``zImage`` (``run bootz``, the default): ``kernel`` is loaded to
  ``loadaddr`` (0x8d000000) and started with
  ``zimageboot ${loadaddr} ${zeropage} [initrd_addr initrd_size]``, which
  clears the zero page at 0x8c001000, copies ``bootargs`` to its command
  line slot and fills in the initrd fields (LOADER_TYPE, INITRD_START as
  an offset from the start of RAM, INITRD_SIZE), the protocol sh-lilo
  used.  A mainline ``landisk_defconfig`` kernel
  (``CONFIG_SH_LANDISK``, ``CONFIG_CMDLINE_FROM_BOOTLOADER``) works as is.
* FIT (``run bootfit``): set ``kernel=/boot/zImage.itb`` and put a FIT
  image there; ``bootm`` handles it.  Use this for kernels that take a
  device tree.

``bootcmd_landisk`` first runs ``findboot`` to decide whether the boot
partition is on ``ide 0`` (CF, USL-5P) or ``ide 2`` (HDD, HDL series) by
testing for ``${kernel}``, then runs ``bootz``.  A ready-made
``bootargs`` is assembled from ``console``, ``rootdev`` and
``othbootargs`` by ``setargs``.

First boot and serial console
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Put the drive back, connect the 3.3 V serial header (CN7, 5 pins on the
HDL series, 4 on the USL-5P; RX and TX are swapped compared to I-O DATA's
ARM boxes) and open a terminal at 9600 8N1.  The ROM, the SPL and U-Boot
proper all use that speed, and the default kernel command line keeps
ttySC1 at 9600 as well (set ``console=ttySC1,115200`` in ``u-boot.env`` if
you want Linux faster; U-Boot itself follows ``baudrate``).  Expect the
ROM banner, its drive detection, then::

   U-Boot SPL 2026.07-... (date)
   Trying to boot from LANDISK ROM disk

   U-Boot 2026.07-... (date)

   CPU: SH4
   Model: I-O DATA LANDISK
   BOARD: I-O DATA LANDISK (SH7751R)
   DRAM:  64 MiB
   ...
   Bus 0: OK Bus 1: OK
     Device 0: ...

Without a serial cable the only feedback is the power LED, which the
board code turns on early in U-Boot proper; if it never lights, the ROM
is still booting but U-Boot did not get far.

Updating
^^^^^^^^

* New U-Boot proper: copy the new ``u-boot.img`` over the old one on
  partition 1.  Keep a copy of the previous one under another name and
  rename it back from the PC if the new one does not boot.
* New SPL: the two ``dd`` commands from "Write the SPL".  The partition
  table is preserved; the OS partitions are untouched.
* New kernel: replace ``/boot/zImage`` (or the FIT) on partition 1.

Going back to the stock firmware
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The ROM was never modified, so restoring the saved first 128 sectors
puts sh-lilo back and the box boots the vendor system again, provided
the vendor partitions are still in place::

   dd if=landisk-mbr-128.bin of=/dev/sdX bs=512 count=128 conv=notrunc

If the partitions were re-done, restore the partition table from the
saved ``sfdisk -d`` output first (``sfdisk /dev/sdX < landisk-partitions.txt``)
and then the vendor partition image.

Dual boot with the stock system
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The vendor Linux lives in its own partition and does not care who
loaded it, but the stock sh-lilo first stage and U-Boot's stub both
want sector 0, so only one of them can be the ROM's target.  To keep
the vendor system reachable, make U-Boot the MBR and boot the vendor
``zImage`` from U-Boot: copy it to the boot partition and set
``kernel=/boot/zImage-vendor rootdev=/dev/hda1 othbootargs=mem=64M`` in
``u-boot.env``.  The vendor 2.4 kernel expects ``mem=64M`` and
``console=ttySC1,9600`` on its command line (set ``console`` too).  This
mirrors what the 2013 community U-Boot did; whether the 2.4.21 vendor
kernel actually starts from ``zimageboot`` was reported as a problem
then and has not been verified with this port.

Making a test image without hardware
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The same layout can be produced in a file for QEMU or for ``dd`` onto a
card later.  The helper used during development
(``/workspace/files/landisk/qemu-ipl/mkdisk.py`` in the development VM)
does exactly the steps above: it merges the SPL stub with a partition
table that has partition 1 at LBA 2048, writes sectors 1..n, and creates
the ext4 boot partition with ``mke2fs -d`` from a directory containing
``u-boot.img``.  Equivalent shell::

   truncate -s 256M disk.img
   sfdisk disk.img <<'EOF'
   label: dos
   unit: sectors
   start=2048, size=131072, type=83, bootable
   EOF
   dd if=spl/u-boot-spl.bin of=disk.img bs=446 count=1 conv=notrunc
   dd if=spl/u-boot-spl.bin of=disk.img bs=512 skip=1 seek=1 conv=notrunc
   mkdir boot && cp u-boot.img boot/
   mke2fs -F -t ext4 -O ^64bit,^metadata_csum -d boot part1.img 64M
   dd if=part1.img of=disk.img bs=512 seek=2048 conv=notrunc

Real time clock
---------------

The board carries a Ricoh RS5C313.  Its three-wire interface is not
connected to any controller: chip enable is bit 1 of the CPLD byte at
0xb0000003 and the clock and data lines are two SCIF0 port pins, which
``drivers/rtc/rs5c313.c`` drives by hand.  SCIF0 must therefore stay
unused as a serial port; the console is SCIF1.  ``date`` reads and sets
the clock::

   => date
   Date: 2026-10-15 (Thursday)    Time: 11:22:33
   => date 101511222026
   Date: 2026-10-15 (Thursday)    Time: 11:22:00

If the backup battery has died the oscillator stops, the driver says so
once at probe ("RTC: oscillator stopped, the time is not set") and the
time read back is meaningless until ``date`` sets it.  Linux drives the
same chip with ``CONFIG_RTC_DRV_RS5C313``.

USB
---

Three functions of a NEC uPD720101 sit on the PCI bus: two OHCI
companions (1033:0035) and one EHCI (1033:00e0), with the sockets wired
to EHCI port 2 and the companions.  ``usb start`` enumerates them::

   => usb start
   => usb storage
     Device 0: Vendor: KIOXIA Rev:  Prod: TransMemory
               Type: Removable Hard Disk
               Capacity: 29565.0 MB = 28.8 GB (60549120 x 512)
   => fatls usb 0:1

``run usbboot`` boots ``zImage`` and ``initrd.gz`` from the first FAT
partition of the first USB disk, which is the quickest way to try a
kernel on a board whose drive you do not want to take out.

Two things were needed to make this work on this hardware and both are
general: ``virt_to_phys()`` has to return the physical address of a DMA
descriptor rather than the P1 alias, and the EHCI root hub has to allow
the controller a moment to set the port enable bit after a reset before
concluding that a device is not high speed and handing the port to a
companion controller.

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

Debugging and reporting problems
--------------------------------

Capture the whole serial log at 9600 8N1 from power on, including the
ROM's own lines; the point where output stops says which stage failed:

* ROM banner, drive detection, then silence: the stub in sector 0 did
  not run or did not print.  Check the two ``dd`` steps and that the
  partition table still ends in ``55 aa``.
* ``U-Boot SPL`` banner then ``Trying to boot from LANDISK ROM disk``
  with an error: the ext4 partition or ``u-boot.img`` was not found.
  ``CONFIG_SPL_SHOW_ERRORS`` is enabled, so the error code is printed;
  ``spl: no partition table found`` means the MBR table was lost,
  ``ext4fs mount err`` means partition 1 is not ext2/3/4 or uses
  features the SPL does not understand (64-bit block numbers).
* ``U-Boot 20xx`` banner then ``initcall_run_r(): initcall xxx() failed
  (err=N)``: U-Boot proper died after relocation; the initcall name and
  the negative errno say where.  The first hardware run of this port
  failed in ``initr_dm()`` because the SH linker script left every
  ``.bss.*`` section uncleared; that is fixed, and the QEMU harness now
  fills RAM with garbage before booting to catch this class of bug.

Once at the prompt these commands collect what the port still needs to
confirm on real hardware; paste their output into a bug report:

.. code-block:: none

   version
   bdinfo
   dm tree
   pci
   ide info
   md.b b0000000 8        # CPLD: ATARST LED STATUS SHUTDOWN PCIPME IMASK PWRINT_CLR
   md.l ff800000 8        # BSC: BCR1 BCR2 WCR1 WCR2 WCR3 MCR
   md.l ffc00000 1        # FRQCR
   ext4ls ide 0:1 /
   ext4ls ide 2:1 /

``ide info`` should list the drive on the ATP865 primary channel as
device 0.  ``pci header 0.1.0`` shows the ATP865 BARs the IDE driver
uses.  A LED that stays off while the serial log shows U-Boot means the
LED register bit is wrong.

Testing a new U-Boot without rewriting the card
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

U-Boot proper is position independent at start: its start code copies
the image to ``CONFIG_TEXT_BASE`` and continues there.  A freshly built
``u-boot.bin`` can therefore be loaded anywhere in RAM from the running
U-Boot and started with ``go``::

   sh4-linux-objcopy -I binary -O srec --srec-len=64 --srec-forceS3 \
       --change-addresses 0x8e000000 u-boot.bin u-boot.srec
   => loads                 (then send u-boot.srec as text, ~10 min at 9600)
   => crc32 8e000000 ${filesize}
   => go 0x8e000000

The new copy replaces the old one at 0x8f800000 and boots as if loaded
by the SPL.  ``loady`` (YMODEM) is faster when the serial path passes
binary data reliably; with ``CONFIG_CMD_UNZIP`` a gzip'ed image can be
sent and unpacked with ``unzip 8e000000 8e100000``.  Only the SPL needs
the card rewritten.

Known gaps
----------

* Hardware status (one LANDISK with an SD-to-CF adapter in the IDE
  slot): ROM hand-off, SPL, ext4 load through the ROM, U-Boot proper
  with relocation, console at 9600, PCI enumeration (RTL8139, ATP865,
  two NEC OHCI and one EHCI function), RTL8139 MAC from EEPROM, IDE via
  the ATP865 (identify, partition table, ``ext4load`` at 1.4 MiB/s),
  ``u-boot.env`` import, the CPLD LED register and ``reset`` all work.
  Ethernet link comes up (RTL8139 MSR/BMSR) but traffic needed the PCIC
  RAM window fix in the SH7751 PCI driver (see git log); the watchdog is
  unusable (above).  The ROM banner of this unit reports "A-Card ATP865
  ATA controller found" and boots the PCI IDE channel.
* No driver for the CPLD interrupt mask, push buttons or the RS5C313 RTC;
  the power button is not read.
* No support for writing the boot stub from U-Boot itself.
