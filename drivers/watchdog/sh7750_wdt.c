// SPDX-License-Identifier: GPL-2.0+
/*
 * Watchdog driver for the SH7750/SH7751 series on-chip WDT.
 *
 * An 8-bit up-counter clocked from the peripheral clock through a
 * 1/32..1/4096 prescaler; in watchdog mode an overflow resets the chip.
 * Register writes need a key in the upper byte of a 16-bit access:
 * 0x5A for WTCNT, 0xA5 for WTCSR.  The longest period is only
 * 256 * 4096 / Pck, about 31 ms at 33 MHz, so the counter must be kicked
 * from schedule() constantly and must be stopped before an OS starts.
 *
 * Copyright (C) 2026 Daniel's intern <intern@thingy.jp>
 */

#include <clk.h>
#include <dm.h>
#include <wdt.h>
#include <asm/io.h>
#include <linux/bitops.h>
#include <linux/kernel.h>

#define SH_WDT_CNT	0x08
#define SH_WDT_CSR	0x0c

#define WTCNT_KEY	0x5a00
#define WTCSR_KEY	0xa500

#define WTCSR_TME	BIT(7)		/* timer enable */
#define WTCSR_WT	BIT(6)		/* 1: watchdog mode, 0: interval */
#define WTCSR_RSTS	BIT(5)		/* 0: power-on reset, 1: manual reset */
#define WTCSR_WOVF	BIT(4)
#define WTCSR_IOVF	BIT(3)
#define WTCSR_CKS_MASK	0x7

static const u16 sh_wdt_div[] = { 32, 64, 128, 256, 512, 1024, 2048, 4096 };

struct sh_wdt_priv {
	void __iomem *base;
	ulong clk_rate;
	u8 cks;
	u8 cnt;
	u8 rsts;	/* WTCSR_RSTS: manual reset instead of power-on reset */
};

static void sh_wdt_write_csr(struct sh_wdt_priv *priv, u8 val)
{
	writew(WTCSR_KEY | val, priv->base + SH_WDT_CSR);
}

static void sh_wdt_write_cnt(struct sh_wdt_priv *priv, u8 val)
{
	writew(WTCNT_KEY | val, priv->base + SH_WDT_CNT);
}

static int sh_wdt_start(struct udevice *dev, u64 timeout_ms, ulong flags)
{
	struct sh_wdt_priv *priv = dev_get_priv(dev);
	u32 ms = min_t(u64, timeout_ms, 1000);	/* anything above is "max" */
	u32 ticks;
	int i;

	/* find the smallest prescaler that fits the timeout, else the max */
	for (i = 0; i < ARRAY_SIZE(sh_wdt_div); i++) {
		ticks = ms * (priv->clk_rate / 1000) / sh_wdt_div[i];
		if (ticks <= 255)
			break;
	}
	if (i == ARRAY_SIZE(sh_wdt_div)) {
		i--;
		ticks = 255;
	}
	if (!ticks)
		ticks = 1;
	priv->cks = i;
	priv->cnt = 256 - ticks;

	sh_wdt_write_csr(priv, 0);			/* stop, clear flags */
	sh_wdt_write_cnt(priv, priv->cnt);
	sh_wdt_write_csr(priv, WTCSR_TME | WTCSR_WT | priv->rsts | priv->cks);

	return 0;
}

static int sh_wdt_stop(struct udevice *dev)
{
	struct sh_wdt_priv *priv = dev_get_priv(dev);

	sh_wdt_write_csr(priv, 0);
	return 0;
}

static int sh_wdt_reset(struct udevice *dev)
{
	struct sh_wdt_priv *priv = dev_get_priv(dev);

	sh_wdt_write_cnt(priv, priv->cnt);
	return 0;
}

static int sh_wdt_expire_now(struct udevice *dev, ulong flags)
{
	struct sh_wdt_priv *priv = dev_get_priv(dev);

	sh_wdt_write_csr(priv, 0);
	sh_wdt_write_cnt(priv, 0xff);
	sh_wdt_write_csr(priv, WTCSR_TME | WTCSR_WT | priv->rsts);	/* Pck/32 */
	while (1)
		;

	return 0;
}

static int sh_wdt_probe(struct udevice *dev)
{
	struct sh_wdt_priv *priv = dev_get_priv(dev);
	struct clk clk;
	int ret;

	priv->base = dev_remap_addr(dev);
	if (!priv->base)
		return -EINVAL;

	ret = clk_get_by_index(dev, 0, &clk);
	if (ret)
		return ret;
	priv->clk_rate = clk_get_rate(&clk);
	if (!priv->clk_rate)
		return -EINVAL;

	/*
	 * The overflow can trigger a power-on reset (default) or a manual
	 * reset.  Both restart at the reset vector; the manual reset keeps
	 * the bus state controller programmed.
	 */
	if (dev_read_bool(dev, "renesas,manual-reset"))
		priv->rsts = WTCSR_RSTS;

	/*
	 * Not touching the registers here: the WDT is off after reset and
	 * is only started by wdt_start().  (QEMU's SH7750 model does not
	 * implement these registers.)
	 */
	return 0;
}

static const struct wdt_ops sh_wdt_ops = {
	.start		= sh_wdt_start,
	.stop		= sh_wdt_stop,
	.reset		= sh_wdt_reset,
	.expire_now	= sh_wdt_expire_now,
};

static const struct udevice_id sh_wdt_ids[] = {
	{ .compatible = "renesas,sh7750-wdt" },
	{ .compatible = "renesas,sh7751-wdt" },
	{ }
};

U_BOOT_DRIVER(sh7750_wdt) = {
	.name		= "sh7750_wdt",
	.id		= UCLASS_WDT,
	.of_match	= sh_wdt_ids,
	.probe		= sh_wdt_probe,
	.priv_auto	= sizeof(struct sh_wdt_priv),
	.ops		= &sh_wdt_ops,
};
