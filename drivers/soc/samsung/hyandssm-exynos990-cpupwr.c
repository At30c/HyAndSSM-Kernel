// SPDX-License-Identifier: GPL-2.0
/*
 * HyAndSSM: Exynos 990 core power configuration before SMP bring-up.
 *
 * When this kernel is started by kexec from the Samsung 4.19 kernel (the ShitBootloader loader),
 * that kernel took the secondary cores down through the Samsung CPU hotplug code, which runs the
 * flexible PMU "core off" sequence on each of them (exynos-cpupm, cal_cpu_disable). The 4.19
 * kernel undoes it with the "core on" sequence on every core it brings up; a mainline kernel never
 * does, and CPU_ON then brought up CPU1 only (second 6.18 run, 17/12/2026).
 *
 * This runs the "core on" sequence of the Samsung kernel for the eight cores before smp_init().
 * The cluster 2 (Mongoose) "on" write (SYSREG_CPUCL2 DRCG_EN) is left out: with the cluster down
 * the access raises an SError (fourth 6.18 run); the Samsung kernel only does it once the cluster
 * is up. Register values from the Samsung Exynos 9830 PMU
 * calibration tables (drivers/soc/samsung/cal-if/exynos9830/flexpmu_cal_cpu_exynos9830.h,
 * Samsung Electronics, GPL-2.0), the kernel side (not the ACPM firmware) of each sequence.
 */
#include <linux/bits.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/of.h>
#include <linux/printk.h>

#define PMU_ALIVE		0x15860000	/* CLUSTERx_CPUy_INT_EN */
#define PMU_INTR_GEN		0x15870000	/* GRP2_INTR_BID_* */

#define GRP2_INTR_BID_ENABLE	0x200
#define GRP2_INTR_BID_PEND	0x208
#define GRP2_INTR_BID_CLEAR	0x20c

/* CLUSTERx_CPUy_INT_EN for cores 0..7 (cluster 0 cores 0-3, cluster 1 cores 0-1, cluster 2 cores 0-1) */
static const u16 int_en[8] = { 0x1044, 0x10c4, 0x1144, 0x11c4, 0x1344, 0x13c4, 0x1544, 0x15c4 };

static int __init hyandssm_exynos990_cpupwr(void)
{
	void __iomem *alive, *gen;
	u32 pend, v;
	int n;

	if (!of_machine_is_compatible("samsung,exynos990"))
		return 0;
	alive = ioremap(PMU_ALIVE, 0x2000);
	gen = ioremap(PMU_INTR_GEN, 0x1000);
	if (!alive || !gen) {
		pr_err("hyandssm cpupwr: ioremap failed\n");
		goto out;
	}
	pr_info("hyandssm cpupwr: before: grp2 enable 0x%08x pend 0x%08x\n",
		readl(gen + GRP2_INTR_BID_ENABLE), readl(gen + GRP2_INTR_BID_PEND));
	for (n = 0; n < 8; n++) {
		v = readl(gen + GRP2_INTR_BID_ENABLE);
		writel(v & ~BIT(n), gen + GRP2_INTR_BID_ENABLE);
		pend = readl(gen + GRP2_INTR_BID_PEND) & BIT(n);
		writel(pend, gen + GRP2_INTR_BID_CLEAR);
		v = readl(alive + int_en[n]);
		pr_info("hyandssm cpupwr: core %d int_en 0x%08x\n", n, v);
		writel(v & ~BIT(3), alive + int_en[n]);
	}
	pr_info("hyandssm cpupwr: core on sequence applied to 8 cores\n");
out:
	if (gen)
		iounmap(gen);
	if (alive)
		iounmap(alive);
	return 0;
}
early_initcall(hyandssm_exynos990_cpupwr);
