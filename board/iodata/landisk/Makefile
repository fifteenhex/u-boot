# SPDX-License-Identifier: GPL-2.0+
#
# Copyright (C) 2026 Daniel's intern <intern@thingy.jp>

obj-y	:= landisk.o

ifdef CONFIG_XPL_BUILD
obj-y	+= spl.o spl_mbr.o lowlevel_init.o
else
extra-y	+= lowlevel_init.o
endif
