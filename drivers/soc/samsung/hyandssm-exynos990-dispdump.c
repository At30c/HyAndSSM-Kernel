// SPDX-License-Identifier: GPL-2.0
/*
 * HyAndSSM bring-up probe (Exynos 990): prints the display blocks as the ShitBootloader loader
 * kernel leaves them before the kexec (DECON0 and its DPP stopped, DSIM and the command mode
 * panel on), to write the minimal display start-up of this kernel. Only non-zero words are
 * printed (off by default: dispdump=1). With dispdump_panic=1 it panics afterwards, so the kernel's own
 * ramoops keeps a 16 KiB log record across the restart. Temporary: removed once the display works.
 */
#include <linux/init.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/of.h>
#include <linux/printk.h>

static bool dispdump_panic;
module_param(dispdump_panic, bool, 0444);
static bool dispdump;
module_param(dispdump, bool, 0444);

static void dump(const char *name, phys_addr_t base, unsigned int start, unsigned int end)
{
	void __iomem *va = ioremap(base, end);
	char line[160];
	unsigned int off, n = 0, len = 0;

	if (!va) {
		pr_info("dd %s: ioremap failed\n", name);
		return;
	}
	for (off = start; off < end; off += 4) {
		u32 v = readl(va + off);

		if (!v)
			continue;
		len += scnprintf(line + len, sizeof(line) - len, " %03x=%08x", off, v);
		if (++n == 6) {
			pr_info("dd %s%s\n", name, line);
			n = 0;
			len = 0;
		}
	}
	if (n)
		pr_info("dd %s%s\n", name, line);
	iounmap(va);
}

static int __init hyandssm_dispdump(void)
{
	if (!dispdump || !of_machine_is_compatible("samsung,exynos990"))
		return 0;
	pr_info("dd: display state left by the loader\n");
	dump("decon", 0x19050000, 0x000, 0x400);
	dump("decon1k", 0x19051000, 0x000, 0x200);
	dump("dma0", 0x19041000, 0x000, 0x200);
	dump("dpp0", 0x19091000, 0x000, 0x100);
	dump("dppcom", 0x19090000, 0x000, 0x110);
	dump("dsim", 0x190c0000, 0x000, 0x200);
	dump("smmu0", 0x19100000, 0x000, 0x80);
	dump("smmu0v", 0x19108000, 0x000, 0x80);
	dump("smmu1", 0x19110000, 0x000, 0x80);
	dump("smmu2", 0x19120000, 0x000, 0x80);
	pr_info("dd: done\n");
	if (dispdump_panic)
		panic("hyandssm: display dump done");
	return 0;
}
late_initcall(hyandssm_dispdump);
