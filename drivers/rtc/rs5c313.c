// SPDX-License-Identifier: GPL-2.0+
/*
 * Ricoh RS5C313 real time clock, as wired on the I-O DATA LANDISK.
 *
 * The chip has a three-wire interface that the board does not connect to
 * any controller: chip enable is a bit in the CPLD, and clock and data are
 * two of the SCIF0 serial port pins driven by hand through SCSPTR1.  SCIF0
 * must therefore be left alone as a serial port (the console is SCIF1).
 *
 * The protocol is a nibble at a time: a byte holding the register address
 * plus the address flag, then either a read of one nibble or a write of a
 * nibble with the data flag.  All time fields are BCD and split over two
 * registers, low nibble first.
 *
 * Derived from the Linux driver drivers/rtc/rtc-rs5c313.c.
 *
 * Copyright (C) 2026 Daniel's intern <intern@thingy.jp>
 */

#include <bcd.h>
#include <dm.h>
#include <log.h>
#include <rtc.h>
#include <asm/io.h>
#include <linux/delay.h>

/* SCIF0 registers, relative to the serial port block */
#define SCSMR		0x00
#define SCSMR_CA	0x80		/* clocked (sync) mode */
#define SCSCR		0x08
#define SCSCR_CKE	0x03		/* clock enable bits */
#define SCSPTR		0x1c
#define SCSPTR_SPB1IO	0x08		/* SDA output enable */
#define SCSPTR_SPB1DT	0x04		/* SDA data */
#define SCSPTR_SPB0IO	0x02		/* SCL output enable */
#define SCSPTR_SPB0DT	0x01		/* SCL data */

#define SDA_OEN		SCSPTR_SPB1IO
#define SDA		SCSPTR_SPB1DT
#define SCL_OEN		SCSPTR_SPB0IO
#define SCL		SCSPTR_SPB0DT

/* chip enable, a bit in the CPLD register this device's reg points at */
#define RS5C313_CE_RTCCE	0x02

/* register addresses */
#define RS5C313_ADDR_SEC	0x00
#define RS5C313_ADDR_SEC10	0x01
#define RS5C313_ADDR_MIN	0x02
#define RS5C313_ADDR_MIN10	0x03
#define RS5C313_ADDR_HOUR	0x04
#define RS5C313_ADDR_HOUR10	0x05
#define RS5C313_ADDR_WEEK	0x06
#define RS5C313_ADDR_DAY	0x08
#define RS5C313_ADDR_DAY10	0x09
#define RS5C313_ADDR_MON	0x0a
#define RS5C313_ADDR_MON10	0x0b
#define RS5C313_ADDR_YEAR	0x0c
#define RS5C313_ADDR_YEAR10	0x0d
#define RS5C313_ADDR_CNTREG	0x0e
#define RS5C313_ADDR_TESTREG	0x0f

/* control register */
#define RS5C313_CNTREG_ADJ_BSY	0x01	/* adjustment or write in progress */
#define RS5C313_CNTREG_WTEN_XSTP 0x02	/* oscillator stopped / write enable */
#define RS5C313_CNTREG_12_24	0x04

/* command bits sent with the address */
#define RS5C313_CNTBIT_READ	0x40
#define RS5C313_CNTBIT_AD	0x20
#define RS5C313_CNTBIT_DT	0x10

/* the chip clocks at 1.4 kHz at worst, so half a period is 700 ns */
#define RS5C313_NS		700

struct rs5c313_priv {
	void __iomem *ce;	/* CPLD byte holding the chip enable */
	void __iomem *scif;	/* SCIF0 block whose pins are bit-banged */
	u8 scsptr;		/* shadow: SCSPTR is partly write-only */
};

static void rs5c313_ce(struct rs5c313_priv *priv, bool on)
{
	writeb(on ? RS5C313_CE_RTCCE : 0, priv->ce);
}

static void rs5c313_init_port(struct rs5c313_priv *priv)
{
	/* take the pins away from the serial controller */
	writeb(readb(priv->scif + SCSMR) & ~SCSMR_CA, priv->scif + SCSMR);
	writeb(readb(priv->scif + SCSCR) & ~SCSCR_CKE, priv->scif + SCSCR);

	/* idle the clock high and drive it */
	priv->scsptr = readb(priv->scif + SCSPTR) | SCL;
	writeb(priv->scsptr, priv->scif + SCSPTR);
	priv->scsptr = readb(priv->scif + SCSPTR) | SCL_OEN;
	writeb(priv->scsptr, priv->scif + SCSPTR);

	rs5c313_ce(priv, false);
}

static void rs5c313_write_data(struct rs5c313_priv *priv, u8 data)
{
	int i;

	for (i = 0; i < 8; i++) {
		priv->scsptr &= ~SDA;
		if (data & (0x80 >> i))
			priv->scsptr |= SDA;
		writeb(priv->scsptr, priv->scif + SCSPTR);
		if (i == 0) {
			priv->scsptr |= SDA_OEN;
			writeb(priv->scsptr, priv->scif + SCSPTR);
		}
		ndelay(RS5C313_NS);
		priv->scsptr &= ~SCL;
		writeb(priv->scsptr, priv->scif + SCSPTR);
		ndelay(RS5C313_NS);
		priv->scsptr |= SCL;
		writeb(priv->scsptr, priv->scif + SCSPTR);
	}

	priv->scsptr &= ~SDA_OEN;
	writeb(priv->scsptr, priv->scif + SCSPTR);
}

static u8 rs5c313_read_data(struct rs5c313_priv *priv)
{
	u8 data = 0;
	int i;

	for (i = 0; i < 8; i++) {
		ndelay(RS5C313_NS);
		if (readb(priv->scif + SCSPTR) & SDA)
			data |= 0x80 >> i;
		priv->scsptr &= ~SCL;
		writeb(priv->scsptr, priv->scif + SCSPTR);
		ndelay(RS5C313_NS);
		priv->scsptr |= SCL;
		writeb(priv->scsptr, priv->scif + SCSPTR);
	}

	return data & 0x0f;
}

static u8 rs5c313_read_reg(struct rs5c313_priv *priv, u8 addr)
{
	rs5c313_write_data(priv, addr | RS5C313_CNTBIT_READ |
				 RS5C313_CNTBIT_AD);
	return rs5c313_read_data(priv);
}

static void rs5c313_write_reg(struct rs5c313_priv *priv, u8 addr, u8 data)
{
	rs5c313_write_data(priv, addr | RS5C313_CNTBIT_AD);
	rs5c313_write_data(priv, (data & 0x0f) | RS5C313_CNTBIT_DT);
}

/*
 * Raise chip enable and wait for the chip to be idle, selecting 24 hour
 * mode on the way.  The caller drops chip enable when it is done.
 */
static int rs5c313_select(struct rs5c313_priv *priv)
{
	int i;

	for (i = 0; i < 100; i++) {
		rs5c313_ce(priv, true);
		rs5c313_write_reg(priv, RS5C313_ADDR_CNTREG,
				  RS5C313_CNTREG_12_24);
		if (!(rs5c313_read_reg(priv, RS5C313_ADDR_CNTREG) &
		      RS5C313_CNTREG_ADJ_BSY))
			return 0;
		rs5c313_ce(priv, false);
		ndelay(RS5C313_NS);
	}

	log_debug("rs5c313: busy for too long\n");
	return -ETIMEDOUT;
}

static u8 rs5c313_read_bcd(struct rs5c313_priv *priv, u8 low, u8 high)
{
	u8 data = rs5c313_read_reg(priv, low);

	data |= rs5c313_read_reg(priv, high) << 4;

	return bcd2bin(data);
}

static int rs5c313_get(struct udevice *dev, struct rtc_time *tm)
{
	struct rs5c313_priv *priv = dev_get_priv(dev);
	int ret, year;

	ret = rs5c313_select(priv);
	if (ret)
		return ret;

	tm->tm_sec  = rs5c313_read_bcd(priv, RS5C313_ADDR_SEC,
				       RS5C313_ADDR_SEC10);
	tm->tm_min  = rs5c313_read_bcd(priv, RS5C313_ADDR_MIN,
				       RS5C313_ADDR_MIN10);
	tm->tm_hour = rs5c313_read_bcd(priv, RS5C313_ADDR_HOUR,
				       RS5C313_ADDR_HOUR10);
	tm->tm_mday = rs5c313_read_bcd(priv, RS5C313_ADDR_DAY,
				       RS5C313_ADDR_DAY10);
	tm->tm_mon  = rs5c313_read_bcd(priv, RS5C313_ADDR_MON,
				       RS5C313_ADDR_MON10);
	year = rs5c313_read_bcd(priv, RS5C313_ADDR_YEAR,
				RS5C313_ADDR_YEAR10);
	tm->tm_wday = bcd2bin(rs5c313_read_reg(priv, RS5C313_ADDR_WEEK));

	rs5c313_ce(priv, false);
	ndelay(RS5C313_NS);

	/* two digits only: the same 1970 split the Linux driver uses */
	tm->tm_year = year < 70 ? 2000 + year : 1900 + year;
	tm->tm_yday = 0;
	tm->tm_isdst = 0;

	if (tm->tm_mon < 1 || tm->tm_mon > 12 || tm->tm_mday < 1 ||
	    tm->tm_mday > 31 || tm->tm_hour > 23 || tm->tm_min > 59 ||
	    tm->tm_sec > 59) {
		log_debug("rs5c313: implausible time read back\n");
		return -EINVAL;
	}

	return 0;
}

static int rs5c313_set(struct udevice *dev, const struct rtc_time *tm)
{
	struct rs5c313_priv *priv = dev_get_priv(dev);
	int ret;
	u8 data;

	if (tm->tm_year < 1970 || tm->tm_year > 2069)
		return -EINVAL;

	ret = rs5c313_select(priv);
	if (ret)
		return ret;

	data = bin2bcd(tm->tm_sec);
	rs5c313_write_reg(priv, RS5C313_ADDR_SEC, data);
	rs5c313_write_reg(priv, RS5C313_ADDR_SEC10, data >> 4);

	data = bin2bcd(tm->tm_min);
	rs5c313_write_reg(priv, RS5C313_ADDR_MIN, data);
	rs5c313_write_reg(priv, RS5C313_ADDR_MIN10, data >> 4);

	data = bin2bcd(tm->tm_hour);
	rs5c313_write_reg(priv, RS5C313_ADDR_HOUR, data);
	rs5c313_write_reg(priv, RS5C313_ADDR_HOUR10, data >> 4);

	data = bin2bcd(tm->tm_mday);
	rs5c313_write_reg(priv, RS5C313_ADDR_DAY, data);
	rs5c313_write_reg(priv, RS5C313_ADDR_DAY10, data >> 4);

	data = bin2bcd(tm->tm_mon);
	rs5c313_write_reg(priv, RS5C313_ADDR_MON, data);
	rs5c313_write_reg(priv, RS5C313_ADDR_MON10, data >> 4);

	data = bin2bcd(tm->tm_year % 100);
	rs5c313_write_reg(priv, RS5C313_ADDR_YEAR, data);
	rs5c313_write_reg(priv, RS5C313_ADDR_YEAR10, data >> 4);

	data = bin2bcd(tm->tm_wday);
	rs5c313_write_reg(priv, RS5C313_ADDR_WEEK, data);

	rs5c313_ce(priv, false);
	ndelay(RS5C313_NS);

	return 0;
}

static int rs5c313_reset(struct udevice *dev)
{
	struct rs5c313_priv *priv = dev_get_priv(dev);

	rs5c313_init_port(priv);

	return 0;
}

static int rs5c313_probe(struct udevice *dev)
{
	struct rs5c313_priv *priv = dev_get_priv(dev);
	u8 cntreg;

	priv->ce = dev_read_addr_index_ptr(dev, 0);
	priv->scif = dev_read_addr_index_ptr(dev, 1);
	if (!priv->ce || !priv->scif)
		return -EINVAL;

	rs5c313_init_port(priv);

	/*
	 * XSTP reads back set when the oscillator has stopped, which means
	 * the backup battery died and the time is meaningless.  Say so and
	 * keep going: setting the date clears it.
	 */
	rs5c313_ce(priv, true);
	cntreg = rs5c313_read_reg(priv, RS5C313_ADDR_CNTREG);
	rs5c313_ce(priv, false);

	if (cntreg & RS5C313_CNTREG_WTEN_XSTP)
		printf("RTC: oscillator stopped, the time is not set\n");

	return 0;
}

static const struct rtc_ops rs5c313_ops = {
	.get	= rs5c313_get,
	.set	= rs5c313_set,
	.reset	= rs5c313_reset,
};

static const struct udevice_id rs5c313_ids[] = {
	{ .compatible = "ricoh,rs5c313" },
	{ }
};

U_BOOT_DRIVER(rtc_rs5c313) = {
	.name		= "rtc-rs5c313",
	.id		= UCLASS_RTC,
	.of_match	= rs5c313_ids,
	.probe		= rs5c313_probe,
	.priv_auto	= sizeof(struct rs5c313_priv),
	.ops		= &rs5c313_ops,
};
