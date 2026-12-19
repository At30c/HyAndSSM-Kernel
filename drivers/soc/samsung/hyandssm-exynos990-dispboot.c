// SPDX-License-Identifier: GPL-2.0
/*
 * HyAndSSM bring-up (Exynos 990, S20+): restarts the DECON0 scan-out on the simple-framebuffer
 * memory, so the console of this kernel reaches the command mode panel.
 *
 * Started by the ShitBootloader with decon.kexec_keep_config=1, the loader kernel stops the DECON
 * without its software reset: output, DSIM interface, DSC and the window 5 geometry stay, DSIM and
 * the panel stay on, and the display SysMMU is off (DMA addresses are physical). This programs
 * IDMA/DPP channel 0 for a 1440x3200 32-bit buffer at the framebuffer address, enables window 5 on
 * channel 0, starts the DECON and unmasks the hardware (TE) trigger, after which the DECON sends a
 * frame on every TE. Register layout and sequences from the Samsung Exynos 9830 DPU CAL
 * (drivers/video/fbdev/exynos/dpu30/cal_9830, Samsung Electronics, GPL-2.0). Temporary: the
 * display driver of this kernel replaces it.
 */
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/of.h>
#include <linux/printk.h>

#include "hyandssm-exynos990-cmudpu.h"
#include "hyandssm-exynos990-dpuref.h"
#include <linux/slab.h>

#define FB_BASE		0xf1000000
#define FB_W		1440
#define FB_H		3200

#define DMA0_BASE	0x19091000	/* IDMA channel 0 */
#define DPP0_BASE	0x19041000
#define DECON0_BASE	0x19050000
#define DSIM0_BASE	0x190c0000
#define DSIM0_PHY_BASE	0x190e0100	/* DSIM_PHY_PLL_CON0 at 0x0, DSIM_PHY_PLL_STAT0 at 0x40 */
#define  PHY_PLL_EN	BIT(12)
#define  PHY_PLL_LOCK	BIT(0)

#define IDMA_ENABLE		0x000
#define  IDMA_SFR_UPDATE_FORCE	BIT(4)
#define IDMA_IRQ		0x004
#define  IDMA_ALL_IRQ_MASK	(0x7fb << 1)
#define  IDMA_ALL_IRQ_CLEAR	(0x7fb << 16)
#define IDMA_IN_CON		0x008
#define  IDMA_PIXEL_ALPHA_MASK	(0xff << 24)
#define  IDMA_IMG_FORMAT_MASK	(0x3f << 8)
#define IDMA_SRC_SIZE		0x010
#define IDMA_SRC_OFFSET		0x014
#define IDMA_IMG_SIZE		0x018
#define IDMA_IN_BASE_ADDR_Y8	0x040
#define IDMA_IN_BASE_ADDR_C8	0x044

#define DPP_ENABLE		0x000
#define  DPP_SFR_UPDATE_FORCE	BIT(4)
#define DPP_IRQ			0x004
#define  DPP_ALL_IRQ_MASK	(0x21 << 1)
#define  DPP_ALL_IRQ_CLEAR	(0x21 << 16)
#define DPP_IN_CON		0x008
#define  DPP_ALPHA_SEL_MASK	BIT(3)
#define  DPP_IMG_FORMAT_MASK	(0x7 << 0)
#define DPP_IMG_SIZE		0x018

#define GLOBAL_CONTROL		0x000
#define  GLOBAL_RUN_STATUS	BIT(4)
#define  GLOBAL_DECON_EN	BIT(1)
#define  GLOBAL_DECON_EN_F	BIT(0)
#define SHADOW_REG_UPDATE_REQ	0x060
#define  SHADOW_GLOBAL		BIT(31)
#define  SHADOW_REG_UPDATE_REQ_FOR_DECON_ALL	0x3f
#define HW_SW_TRIG_CONTROL	0x070
#define  HW_TRIG_SEL_MASK	(0x3 << 24)
#define  HW_TRIG_MASK_DECON	BIT(4)
#define  HW_TRIG_EN		BIT(0)
#define DATA_PATH_CONTROL_0	0x214
#define DATA_PATH_CONTROL_1	0x218
#define WIN			0
#define CH			0

static bool dispboot;	/* off: the stage 1 DRM driver owns the display (dispboot=1 for diagnostics) */
module_param(dispboot, bool, 0444);
/* bgtest=1: no window, blender background red (checks DECON -> DSC -> DSIM -> panel alone). */
static bool bgtest;
module_param(bgtest, bool, 0444);

static void rmw(void __iomem *r, u32 mask, u32 val)
{
	writel((readl(r) & ~mask) | (val & mask), r);
}

static void __maybe_unused dump(const char *name, void __iomem *va, unsigned int start, unsigned int end)
{
	char line[160];
	unsigned int off, n = 0, len = 0;

	for (off = start; off < end; off += 4) {
		u32 v = readl(va + off);

		if (!v)
			continue;
		len += scnprintf(line + len, sizeof(line) - len, " %03x=%08x", off, v);
		if (++n == 6) {
			pr_info("dr %s%s\n", name, line);
			n = 0;
			len = 0;
		}
	}
	if (n)
		pr_info("dr %s%s\n", name, line);
}

/* The CMU_DPU registers of the 4.19 comparison, only while the DPU power domain is on. */
static void __init __maybe_unused dump_cmudpu(const char *when)
{
	void __iomem *pmu = ioremap(PMU_DPU_STATUS & ~0xfff, 0x1000), *cmu;
	u32 st;
	int i;

	if (!pmu)
		return;
	st = readl(pmu + (PMU_DPU_STATUS & 0xfff));
	iounmap(pmu);
	pr_info("hyandssm dispboot: %s: pd_dpu status 0x%08x\n", when, st);
	if (!(st & 0x1))
		return;
	cmu = ioremap(CMU_DPU_BASE, 0x8000);
	if (!cmu)
		return;
	for (i = 0; i < ARRAY_SIZE(hyandssm_cmudpu_regs); i++)
		pr_info("hyandssm cmudpu %s %04x=%08x %s\n", when, hyandssm_cmudpu_regs[i].off,
			readl(cmu + hyandssm_cmudpu_regs[i].off), hyandssm_cmudpu_regs[i].name);
	iounmap(cmu);
}

/*
 * The display blocks against the working 4.19 values (hyandssm-exynos990-dpuref.h): snapshot() keeps
 * the state the loader left, compare() prints every word where that state or the current one differs
 * from 4.19, as "cmp <block> <offset> 419=<v> pre=<v> now=<v>". Only the CAL-documented ranges, and
 * only while the DPU power domain is on.
 */
static u32 *dpu_pre[ARRAY_SIZE(hyandssm_dpuref)];
/* cmp=1: print the comparison with 4.19 (fills most of the 8 KiB console record). */
static bool cmp;
module_param(cmp, bool, 0444);

static bool __init dpu_powered(void)
{
	void __iomem *pmu = ioremap(PMU_DPU_STATUS & ~0xfff, 0x1000);
	u32 st;

	if (!pmu)
		return false;
	st = readl(pmu + (PMU_DPU_STATUS & 0xfff));
	iounmap(pmu);
	return st & 0x1;
}

static void __init dpu_read(int b, u32 *dst)
{
	const struct hyandssm_dpuref *r = &hyandssm_dpuref[b];
	void __iomem *va = ioremap(r->base, r->start + r->n * 4);
	unsigned int i;

	if (!va)
		return;
	for (i = 0; i < r->n; i++)
		dst[i] = readl(va + r->start + i * 4);
	iounmap(va);
}

static void __init dpu_snapshot(void)
{
	int b;

	if (!dpu_powered())
		return;
	for (b = 0; b < ARRAY_SIZE(hyandssm_dpuref); b++) {
		dpu_pre[b] = kcalloc(hyandssm_dpuref[b].n, sizeof(u32), GFP_KERNEL);
		if (dpu_pre[b])
			dpu_read(b, dpu_pre[b]);
	}
}

static void __init dpu_compare(void)
{
	int b, lines = 0;
	unsigned int i;
	u32 *now;

	if (!dpu_powered()) {
		pr_info("hyandssm cmp: DPU power domain off\n");
		return;
	}
	for (b = 0; b < ARRAY_SIZE(hyandssm_dpuref); b++) {
		const struct hyandssm_dpuref *r = &hyandssm_dpuref[b];

		now = kcalloc(r->n, sizeof(u32), GFP_KERNEL);
		if (!now)
			continue;
		dpu_read(b, now);
		for (i = 0; i < r->n; i++) {
			u32 pre = dpu_pre[b] ? dpu_pre[b][i] : 0;

			if (pre == r->val[i] && now[i] == r->val[i])
				continue;
			pr_info("cmp %s %04x 419=%08x pre=%08x now=%08x\n", r->name, r->start + i * 4,
				r->val[i], pre, now[i]);
			lines++;
		}
		kfree(now);
		kfree(dpu_pre[b]);
	}
	pr_info("hyandssm cmp: %d words differ from 4.19\n", lines);
}

/*
 * decon_reset=1 (default): the DECON internal state (FIFOs, SRAM, DSC) is left mid-frame by the loader
 * like the DSIM was. Software reset (decon_reg_reset of the CAL: GLOBAL_CONTROL.SRESET), then the main
 * configuration written back from the working 4.19 values (hyandssm-exynos990-dpuref.h: DECON
 * 0x0004-0x03fc, blender, DSC0, DSC1), skipping GLOBAL_CONTROL, the interrupt pending and timeout words,
 * the shadow update request, SECURE_CONTROL and the TE/frame counters.
 */
static bool decon_reset = true;
module_param(decon_reset, bool, 0444);

static bool __init decon_skip(u32 off)
{
	switch (off) {
	case 0x000: case 0x048: case 0x04c: case 0x060: case 0x064: case 0x078:
		return true;
	}
	return off >= 0x2a0 && off < 0x2c0;
}

static void __init decon_reset_and_restore(void __iomem *decon_full)
{
	int b, i, n = 0;
	unsigned int k;

	writel(readl(decon_full) | BIT(28), decon_full);	/* GLOBAL_CONTROL_SRESET */
	for (i = 0; i < 2000 && (readl(decon_full) & BIT(28)); i++)
		udelay(10);
	pr_info("hyandssm dispboot: decon reset %s after %d us, global 0x%08x\n",
		readl(decon_full) & BIT(28) ? "NOT done" : "done", i * 10, readl(decon_full));
	for (b = 0; b < ARRAY_SIZE(hyandssm_dpuref); b++) {
		const struct hyandssm_dpuref *r = &hyandssm_dpuref[b];

		if (r->base != DECON0_BASE || r->start >= 0x7000)
			continue;
		for (k = 0; k < r->n; k++) {
			u32 off = r->start + k * 4;

			if (decon_skip(off))
				continue;
			writel(r->val[k], decon_full + off);
			n++;
		}
	}
	/* GLOBAL_CONTROL after the reset: command mode (OPERATION_MODE_CMD_F), as decon_reg_set_operation_mode. */
	writel(readl(decon_full) | BIT(8), decon_full);
	pr_info("hyandssm dispboot: decon configuration restored (%d words)\n", n);
}

static int __init hyandssm_dispboot(void)
{
	void __iomem *dma, *dpp, *decon, *fb, *dsim, *phy;
	void __iomem *ss;
	u32 ss_pre = 0;
	int i, x, y;

	if (!dispboot || !of_machine_is_compatible("samsung,exynos990"))
		return 0;
	dma = ioremap(DMA0_BASE, 0x1000);
	dpp = ioremap(DPP0_BASE, 0x1000);
	decon = ioremap(DECON0_BASE, 0x2000);
	if (!dma || !dpp || !decon) {
		pr_err("hyandssm dispboot: ioremap failed\n");
		return 0;
	}
	if (cmp)
		dpu_snapshot();
	ss = ioremap(0x19021000, 0x10);
	if (ss) {
		ss_pre = readl(ss + 0x8);
		iounmap(ss);
	}
	pr_info("hyandssm dispboot: before: decon global 0x%08x trig 0x%08x path0 0x%08x win5 0x%08x\n",
		readl(decon + GLOBAL_CONTROL), readl(decon + HW_SW_TRIG_CONTROL),
		readl(decon + DATA_PATH_CONTROL_0), readl(decon + 0x1000 + WIN * 0x30));

	/* A test band at the bottom of the framebuffer: red, green, blue, white. */
	fb = memremap(FB_BASE, FB_W * FB_H * 4, MEMREMAP_WC);
	if (fb) {
		static const u32 band[4] = { 0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff };

		for (y = FB_H - 400; y < FB_H; y++)
			for (x = 0; x < FB_W; x++)
				writel(band[x * 4 / FB_W], fb + (y * FB_W + x) * 4);
		memunmap(fb);
	}

	/*
	 * The DSIM PHY PLL is off after the loader (DSIM_LINK_STATUS3.PLL_STABLE 0), so the DSIM never
	 * reaches HS and the first DECON frame never ends. Its dividers are kept: enable and wait for
	 * the lock (dsim_reg_enable_pll of the CAL).
	 */
	phy = ioremap(DSIM0_PHY_BASE, 0x100);
	if (phy) {
		pr_info("hyandssm dispboot: dsim pll con0 0x%08x stat0 0x%08x\n", readl(phy), readl(phy + 0x40));
		if (!(readl(phy + 0x40) & PHY_PLL_LOCK)) {
			rmw(phy, PHY_PLL_EN, PHY_PLL_EN);
			for (i = 0; i < 1000 && !(readl(phy + 0x40) & PHY_PLL_LOCK); i++)
				udelay(10);
			pr_info("hyandssm dispboot: dsim pll %s after %d us (con0 0x%08x)\n",
				readl(phy + 0x40) & PHY_PLL_LOCK ? "locked" : "NOT locked", i * 10, readl(phy));
		}
		iounmap(phy);
	}


	if (decon_reset) {
		void __iomem *df = ioremap(DECON0_BASE, 0x6000);

		if (df) {
			decon_reset_and_restore(df);
			iounmap(df);
		}
	}

	/*
	 * The DSIM arrives stuck in command mode (DSIM_LINK_STATUS1 bit 26 set, transfer count 0): the
	 * loader stopped the DECON in the middle of a frame. dsim_reg_function_reset of the CAL
	 * (DSIM_SWRST.FUNCRST) resets its state machine and keeps the SFR configuration.
	 */
	dsim = ioremap(DSIM0_BASE, 0x200);
	if (dsim) {
		u32 ls1 = readl(dsim + 0xc);

		if (ls1 & BIT(26)) {
			writel(readl(dsim + 0x4) | BIT(8), dsim + 0x4);
			for (i = 0; i < 1000 && (readl(dsim + 0x4) & BIT(8)); i++)
				udelay(10);
			pr_info("hyandssm dispboot: dsim function reset (link1 0x%08x -> 0x%08x, %d us)\n",
				ls1, readl(dsim + 0xc), i * 10);
		}
		iounmap(dsim);
	}

	/*
	 * The loader kernel turned the DPU SysMMUs off the way the Samsung driver does
	 * (__sysmmu_disable_nocount: CTRL_BLOCK_DISABLE, 0x3, in REG_MMU_CTRL and REG_MMU_CTRL_VM), which keeps
	 * them blocking every transaction: the IDMA starts and never gets data. CTRL_DISABLE (0) lets the
	 * physical addresses through untranslated.
	 */
	for (i = 0; i < 3; i++) {
		void __iomem *mmu = ioremap(0x19100000 + i * 0x10000, 0x9000);

		if (!mmu)
			continue;
		pr_info("hyandssm dispboot: sysmmu dpud%d ctrl 0x%08x cfg 0x%08x status 0x%08x ctrl_vm 0x%08x cfg_vm 0x%08x\n",
			i, readl(mmu), readl(mmu + 0x4), readl(mmu + 0x8), readl(mmu + 0x8000), readl(mmu + 0x8004));
		writel(0, mmu + 0x8000);
		writel(0, mmu);
		pr_info("hyandssm dispboot: sysmmu dpud%d now ctrl 0x%08x ctrl_vm 0x%08x\n", i, readl(mmu), readl(mmu + 0x8000));
		iounmap(mmu);
	}

	/* IDMA channel 0: 32-bit ARGB, physical base, no rotation, all interrupts masked. */
	/*
	 * Bus, QoS, recovery and deadlock registers read on the working 4.19 driver (BUS_CON and the QoS
	 * LUTs are the hardware reset values there); here they read 0 after the loader.
	 */
	writel(0x3333, dma + 0x110);
	writel(0x44444444, dma + 0x130);
	writel(0x44444444, dma + 0x134);
	writel(0xfffffffe, dma + 0x070);
	writel(0xfffffffe, dma + 0x100);
	rmw(dma + IDMA_IRQ, IDMA_ALL_IRQ_MASK, IDMA_ALL_IRQ_MASK);
	writel(IDMA_ALL_IRQ_CLEAR, dma + IDMA_IRQ);
	rmw(dma + IDMA_IN_CON, IDMA_PIXEL_ALPHA_MASK | IDMA_IMG_FORMAT_MASK, 0xff << 24);
	writel(0, dma + IDMA_SRC_OFFSET);
	writel(FB_H << 16 | FB_W, dma + IDMA_SRC_SIZE);
	writel(FB_H << 16 | FB_W, dma + IDMA_IMG_SIZE);
	writel(FB_BASE, dma + IDMA_IN_BASE_ADDR_Y8);
	writel(0, dma + IDMA_IN_BASE_ADDR_C8);
	rmw(dma + IDMA_ENABLE, IDMA_SFR_UPDATE_FORCE, IDMA_SFR_UPDATE_FORCE);

	/* DPP channel 0: same size, ARGB, per-frame alpha (the IDMA pixel alpha, 0xff). */
	rmw(dpp + DPP_IRQ, DPP_ALL_IRQ_MASK, DPP_ALL_IRQ_MASK);
	writel(DPP_ALL_IRQ_CLEAR, dpp + DPP_IRQ);
	rmw(dpp + DPP_IN_CON, DPP_ALPHA_SEL_MASK | DPP_IMG_FORMAT_MASK, 0);
	writel(FB_H << 16 | FB_W, dpp + DPP_IMG_SIZE);
	rmw(dpp + DPP_ENABLE, DPP_SFR_UPDATE_FORCE, DPP_SFR_UPDATE_FORCE);

	/* Window 5 on channel 0, then the DECON start sequence of the CAL (decon_reg_start). */
	if (bgtest) {
		writel(0, decon + DATA_PATH_CONTROL_0);
		writel(0x00ff03ff, decon + 0x208);	/* BLENDER_BG_IMAGE_COLOR_0: alpha 0xff, red 0x3ff */
		writel(0, decon + 0x20c);		/* green 0, blue 0 */
		writel(SHADOW_REG_UPDATE_REQ_FOR_DECON_ALL, decon + SHADOW_REG_UPDATE_REQ);
	} else {
		/* Window geometry of the working 4.19 frame (blender shadow 0x8000): blend function and alpha, the
		 * second control word, start 0,0 and end 1439,3199. */
		writel(0x00ff0d02, decon + 0x1000 + WIN * 0x30);
		writel(0x06000600, decon + 0x1004 + WIN * 0x30);
		writel(0, decon + 0x1008 + WIN * 0x30);
		writel(0x0c7f059f, decon + 0x100c + WIN * 0x30);
		rmw(decon + DATA_PATH_CONTROL_1, 0x7 << (4 * WIN), CH << (4 * WIN));
		rmw(decon + DATA_PATH_CONTROL_0, BIT(4 * WIN), BIT(4 * WIN));
		pr_info("hyandssm dispboot: window %d on channel %d: path0 0x%08x path1 0x%08x win ctl 0x%08x\n", WIN, CH,
			readl(decon + DATA_PATH_CONTROL_0), readl(decon + DATA_PATH_CONTROL_1), readl(decon + 0x1000 + WIN * 0x30));
		rmw(decon + SHADOW_REG_UPDATE_REQ, BIT(WIN), BIT(WIN));
	}
	rmw(decon + GLOBAL_CONTROL, GLOBAL_DECON_EN | GLOBAL_DECON_EN_F, ~0);
	rmw(decon + SHADOW_REG_UPDATE_REQ, SHADOW_GLOBAL, SHADOW_GLOBAL);
	for (i = 0; i < 2000 && !(readl(decon + GLOBAL_CONTROL) & GLOBAL_RUN_STATUS); i++)
		udelay(10);
	rmw(decon + HW_SW_TRIG_CONTROL, HW_TRIG_EN | HW_TRIG_MASK_DECON | HW_TRIG_SEL_MASK, HW_TRIG_EN);

	pr_info("hyandssm dispboot: after %d us: decon global 0x%08x trig 0x%08x path0 0x%08x path1 0x%08x\n",
		i * 10, readl(decon + GLOBAL_CONTROL), readl(decon + HW_SW_TRIG_CONTROL),
		readl(decon + DATA_PATH_CONTROL_0), readl(decon + DATA_PATH_CONTROL_1));
	/*
	 * The per-frame sequence of the Samsung driver (decon_reg_update_req_and_unmask), seen on the working
	 * 4.19 (18/12/2026): with the DECON running, SHADOW_REG_UPDATE_REQ = global | all windows and the
	 * trigger unmasked; the next TE starts the frame and consumes the request. A request made before the
	 * DECON runs is applied at the start and leaves nothing pending, so no TE starts a frame.
	 */
	for (i = 0; i < 6; i++) {
		u32 fc = readl(decon + 0x2a0);

		writel(SHADOW_GLOBAL | SHADOW_REG_UPDATE_REQ_FOR_DECON_ALL, decon + SHADOW_REG_UPDATE_REQ);
		rmw(decon + HW_SW_TRIG_CONTROL, HW_TRIG_MASK_DECON, 0);
		msleep(40);
		pr_info("hyandssm dispboot: idma0 enable 0x%08x irq 0x%08x in_con 0x%08x dpp0 enable 0x%08x irq 0x%08x\n",
			readl(dma + IDMA_ENABLE), readl(dma + IDMA_IRQ), readl(dma + IDMA_IN_CON), readl(dpp + DPP_ENABLE),
			readl(dpp + DPP_IRQ));
		pr_info("hyandssm dispboot: frame request %d: frame count 0x%08x -> 0x%08x shadow 0x%08x global 0x%08x outfifo 0x%08x\n",
			i, fc, readl(decon + 0x2a0), readl(decon + SHADOW_REG_UPDATE_REQ), readl(decon + GLOBAL_CONTROL),
			readl(decon + 0x474));
	}
	dsim = ioremap(DSIM0_BASE, 0x200);
	for (i = 0; i < 3; i++) {
		msleep(50);
		pr_info("hyandssm dispboot: +%d ms: global 0x%08x te_cnt 0x%08x frames 0x%08x intpend 0x%08x shadow 0x%08x fifo 0x%08x dsim link0 0x%08x link1 0x%08x dphy 0x%08x\n",
			(i + 1) * 50, readl(decon + GLOBAL_CONTROL), readl(decon + 0x078),
			readl(decon + 0x2a0), readl(decon + 0x04c), readl(decon + SHADOW_REG_UPDATE_REQ),
			readl(decon + 0x474), dsim ? readl(dsim + 0x8) : 0, dsim ? readl(dsim + 0xc) : 0,
			dsim ? readl(dsim + 0x1c) : 0);
	}
	if (dsim)
		iounmap(dsim);
	if (cmp)
		dpu_compare();
	ss = ioremap(0x19021000, 0x10);
	if (ss) {
		pr_info("hyandssm dispboot: DISP_DPU_MIPI_PHY_CON pre 0x%08x now 0x%08x (4.19: 0x00000001)\n",
			ss_pre, readl(ss + 0x8));
		iounmap(ss);
	}
	iounmap(decon);
	iounmap(dpp);
	iounmap(dma);
	return 0;
}
late_initcall_sync(hyandssm_dispboot);
