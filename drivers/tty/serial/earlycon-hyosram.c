// SPDX-License-Identifier: GPL-2.0
/*
 * HyAndSSM RAM early console (Exynos 990 bring-up).
 *
 * earlycon=hyosram,<page-aligned physical address>
 *
 * Writes every console byte straight into DRAM, in the pstore persistent_ram layout (struct
 * persistent_ram_buffer: "DBGC" signature, start, size, data), as a ring of one page. Pointed at a
 * ramoops zone the previous kernel also knows (the y2slte pmsg zone, 0xeb30e000), the log survives
 * a watchdog reset and the next kernel's ramoops reads it back as that zone's old record. It needs
 * no clock, UART or interrupt, so it works from the first message on, and the earlycon core replays
 * the log buffer when it registers.
 */
#include <linux/console.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/serial_core.h>

#define HYOSRAM_SIG 0x43474244 /* "DBGC", PERSISTENT_RAM_SIG */
#define HYOSRAM_HDR 12
#define HYOSRAM_CAP (PAGE_SIZE - HYOSRAM_HDR)

static void __iomem *hyosram_base;
static u32 hyosram_start, hyosram_size;

static void hyosram_write(struct console *con, const char *s, unsigned int n)
{
	for (; n; n--, s++) {
		writeb_relaxed(*s, hyosram_base + HYOSRAM_HDR + hyosram_start);
		if (++hyosram_start == HYOSRAM_CAP)
			hyosram_start = 0;
		if (hyosram_size < HYOSRAM_CAP)
			hyosram_size++;
	}
	writel_relaxed(hyosram_start, hyosram_base + 4);
	writel(hyosram_size, hyosram_base + 8);
}

static int __init hyosram_setup(struct earlycon_device *dev, const char *opt)
{
	/* The earlycon core maps one page: the zone must start on a page boundary. */
	if (!dev->port.membase || (dev->port.mapbase & ~PAGE_MASK))
		return -ENODEV;
	hyosram_base = dev->port.membase;
	hyosram_start = 0;
	hyosram_size = 0;
	writel_relaxed(0, hyosram_base + 4);
	writel_relaxed(0, hyosram_base + 8);
	writel(HYOSRAM_SIG, hyosram_base);
	dev->con->write = hyosram_write;
	return 0;
}
EARLYCON_DECLARE(hyosram, hyosram_setup);
