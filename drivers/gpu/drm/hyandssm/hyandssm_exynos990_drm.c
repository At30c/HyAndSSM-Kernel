// SPDX-License-Identifier: GPL-2.0
/*
 * HyAndSSM minimal DRM driver for the Exynos 990 display (Galaxy S20+), stage 1.
 *
 * The panel (command mode DSI with DSC, 1440x3200) and the DSIM are left powered and configured by the
 * bootloader chain (S-Boot, then the ShitBootloader loader kernel, which keeps the DECON configuration for
 * a test kernel). This driver takes DECON0 over: it puts the three display SysMMUs in bypass (the loader
 * kernel leaves them translating with its own page table), resets the DECON and writes back the
 * configuration of the working 4.19 kernel, resets the DSIM state machine, scans one plane out of IDMA
 * channel 0 through window 0, and asks for a new frame (shadow update request and trigger unmask) on every
 * commit; the next panel TE sends it. The DECON frame done interrupt is the vblank.
 *
 * Register layout and sequences from the Samsung Exynos 9830 DPU CAL (drivers/video/fbdev/exynos/dpu30/
 * cal_9830, Samsung Electronics, GPL-2.0) and the Exynos SysMMU driver (drivers/iommu/exynos-iommu,
 * Samsung Electronics, GPL-2.0) of the Samsung 4.19 kernel; the same sequences are in the Samsung DPU DRM
 * driver Google ships for the Pixel 6 on android17-6.18 (google-modules/display, cal_9845). Found on the
 * device step by step on 18/12/2026 (HyAndSSM-Kernel AGENTS.md).
 */
#include <linux/aperture.h>
#include <linux/iopoll.h>
#include <linux/mutex.h>
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>

#include <drm/clients/drm_client_setup.h>
#include <drm/drm_atomic_helper.h>
#include <drm/drm_connector.h>
#include <drm/drm_drv.h>
#include <drm/drm_fb_dma_helper.h>
#include <drm/drm_fbdev_dma.h>
#include <drm/drm_fourcc.h>
#include <drm/drm_framebuffer.h>
#include <drm/drm_gem_dma_helper.h>
#include <drm/drm_gem_framebuffer_helper.h>
#include <drm/drm_managed.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_panel.h>
#include <drm/drm_modes.h>
#include <drm/drm_probe_helper.h>
#include <drm/drm_simple_kms_helper.h>
#include <drm/drm_vblank.h>
#include <video/mipi_display.h>

#include "hyandssm_exynos990_decon_cfg.h"
#include "hyandssm_exynos990_fhd120.h"

#define HDPU_W			1440
#define HDPU_H			3200
#define HDPU_SPLASH_BASE	0xf1000000	/* framebuffer S-Boot scans out (simple-framebuffer) */
#define HDPU_SPLASH_SIZE	0x1194000

/*
 * fhd120: switch the panel, DECON and DSIM to 1080x2400 at 120 Hz at probe (hyandssm_exynos990_fhd120.h);
 * off: keep the 1440x3200 60 Hz mode the bootloader chain left.
 */
static bool fhd120;
module_param(fhd120, bool, 0444);
MODULE_PARM_DESC(fhd120, "Switch the panel to 1080x2400 at 120 Hz at probe");

/* DECON0 (regs-decon.h) */
#define GLOBAL_CONTROL			0x0000
#define  GLOBAL_CONTROL_SRESET		BIT(28)
#define  GLOBAL_CONTROL_OPERATION_CMD	BIT(8)
#define  GLOBAL_CONTROL_RUN_STATUS	BIT(4)
#define  GLOBAL_CONTROL_DECON_EN	BIT(1)
#define  GLOBAL_CONTROL_DECON_EN_F	BIT(0)
#define INTERRUPT_PENDING		0x004c
#define  DPU_FRAME_DONE_INT_PEND	BIT(13)
#define SHADOW_REG_UPDATE_REQ		0x0060
#define  SHADOW_REG_UPDATE_REQ_GLOBAL	BIT(31)
#define  SHADOW_REG_UPDATE_REQ_FOR_DECON 0x3f
#define HW_SW_TRIG_CONTROL		0x0070
#define  HW_TRIG_SEL_MASK		(0x3 << 24)
#define  HW_TRIG_MASK_DECON		BIT(4)
#define  HW_TRIG_EN			BIT(0)
#define DATA_PATH_CONTROL_0		0x0214
#define DATA_PATH_CONTROL_1		0x0218
#define WIN_CONTROL_0(w)		(0x1000 + (w) * 0x30)
#define WIN_CONTROL_1(w)		(0x1004 + (w) * 0x30)
#define WIN_START_POSITION(w)		(0x1008 + (w) * 0x30)
#define WIN_END_POSITION(w)		(0x100c + (w) * 0x30)

/* IDMA channel 0 and DPP channel 0 (regs-dpp.h) */
#define IDMA_ENABLE			0x0000
#define  IDMA_SFR_UPDATE_FORCE		BIT(4)
#define IDMA_IRQ			0x0004
#define  IDMA_ALL_IRQ_MASK		(0x7fb << 1)
#define  IDMA_ALL_IRQ_CLEAR		(0x7fb << 16)
#define IDMA_IN_CON			0x0008
#define IDMA_SRC_SIZE			0x0010
#define IDMA_SRC_OFFSET			0x0014
#define IDMA_IMG_SIZE			0x0018
#define IDMA_IN_BASE_ADDR_Y8		0x0040
#define IDMA_IN_BASE_ADDR_C8		0x0044
#define DPP_ENABLE			0x0000
#define  DPP_SFR_UPDATE_FORCE		BIT(4)
#define DPP_IRQ				0x0004
#define  DPP_ALL_IRQ_MASK		(0x21 << 1)
#define  DPP_ALL_IRQ_CLEAR		(0x21 << 16)
#define DPP_IN_CON			0x0008
#define DPP_IMG_SIZE			0x0018

/* DSIM0 (regs-dsim.h) and SysMMU (exynos-iommu.h) */
#define DSIM_SWRST			0x0004
#define  DSIM_SWRST_FUNCRST		BIT(8)
#define DSIM_LINK_STATUS1		0x000c
#define  DSIM_CMD_MODE_ACTIVE		BIT(26)
#define DSIM_INTSRC			0x0050
#define  DSIM_INTSRC_RX_DATA_DONE	BIT(18)
#define DSIM_PKTHDR			0x0058
#define  DSIM_PKTHDR_BTA		BIT(24)
#define DSIM_PAYLOAD			0x005c
#define DSIM_RXFIFO			0x0060
#define DSIM_FIFOCTRL			0x0068
#define  DSIM_FIFOCTRL_EMPTY_RX		BIT(12)
#define  DSIM_FIFOCTRL_EMPTY_PH_SFR	BIT(10)
#define  DSIM_FIFOCTRL_EMPTY_PL_SFR	BIT(8)
#define DSIM_CMD_CONFIG			0x0080
#define  DSIM_CMD_CONFIG_PKT_GO_EN	BIT(16)
#define REG_MMU_CTRL			0x0000
#define REG_MMU_CTRL_VM			0x8000

#define WIN				0
#define CH				0

struct hdpu {
	struct drm_device drm;
	struct drm_simple_display_pipe pipe;
	struct drm_connector conn;
	void __iomem *decon, *idma, *dpp, *dsim, *mmu[3];
	struct mipi_dsi_host dsi_host;
	struct mutex cmd_lock;	/* one command packet at a time in the DSIM FIFOs */
	struct drm_panel *panel;
	unsigned int width, height;	/* current mode */
	struct drm_display_mode mode;
};

static inline struct hdpu *to_hdpu(struct drm_device *drm)
{
	return container_of(drm, struct hdpu, drm);
}

static void rmw(void __iomem *r, u32 mask, u32 val)
{
	writel((readl(r) & ~mask) | (val & mask), r);
}

/* Main registers the 4.19 values do not restore: control, interrupt and timeout words, update request,
 * SECURE_CONTROL and the TE/frame counters. */
static bool hdpu_cfg_skip(u32 off)
{
	switch (off) {
	case 0x000: case 0x048: case 0x04c: case 0x060: case 0x064: case 0x078:
		return true;
	}
	return off >= 0x2a0 && off < 0x2c0;
}

static void hdpu_scanout(struct hdpu *h, dma_addr_t addr, unsigned int pitch)
{
	writel(h->height << 16 | pitch / 4, h->idma + IDMA_SRC_SIZE);
	writel(lower_32_bits(addr), h->idma + IDMA_IN_BASE_ADDR_Y8);
	rmw(h->idma + IDMA_ENABLE, IDMA_SFR_UPDATE_FORCE, IDMA_SFR_UPDATE_FORCE);
	/* decon_reg_update_req_and_unmask: the next TE starts a frame with the new state. */
	writel(SHADOW_REG_UPDATE_REQ_GLOBAL | SHADOW_REG_UPDATE_REQ_FOR_DECON,
	       h->decon + SHADOW_REG_UPDATE_REQ);
	rmw(h->decon + HW_SW_TRIG_CONTROL, HW_TRIG_MASK_DECON, 0);
}

static ssize_t hdpu_dsi_transfer(struct mipi_dsi_host *host, const struct mipi_dsi_msg *msg);

/*
 * dpu_set_mres_config of the Samsung driver with the DECON stopped: the panel display-mode sequence, then
 * the DSIM and DECON multi-resolution registers. The window, IDMA and DPP sizes follow h->width/height.
 */
static void hdpu_fhd120_switch(struct hdpu *h)
{
	unsigned int i;
	ssize_t ret;

	for (i = 0; i < ARRAY_SIZE(hdpu_fhd120_seq); i++) {
		struct mipi_dsi_msg msg = {
			.type = hdpu_fhd120_seq[i].t,
			.tx_buf = hdpu_fhd120_seq[i].d,
			.tx_len = hdpu_fhd120_seq[i].len,
		};

		/* As the Samsung panel driver: one or two bytes go as DCS short writes. */
		if (msg.type == MIPI_DSI_DCS_LONG_WRITE && msg.tx_len <= 2)
			msg.type = msg.tx_len == 1 ? MIPI_DSI_DCS_SHORT_WRITE : MIPI_DSI_DCS_SHORT_WRITE_PARAM;
		ret = hdpu_dsi_transfer(&h->dsi_host, &msg);
		if (ret < 0) {
			drm_err(&h->drm, "FHD+ 120 Hz: panel packet %u (0x%02x) failed: %zd, staying at %ux%u\n",
				i, hdpu_fhd120_seq[i].d[0], ret, h->width, h->height);
			return;
		}
	}
	for (i = 0; i < ARRAY_SIZE(hdpu_fhd_dsim); i++)
		writel(hdpu_fhd_dsim[i].val, h->dsim + hdpu_fhd_dsim[i].off);
	for (i = 0; i < ARRAY_SIZE(hdpu_fhd_decon); i++)
		writel(hdpu_fhd_decon[i].val, h->decon + hdpu_fhd_decon[i].off);
	h->width = HDPU_FHD_W;
	h->height = HDPU_FHD_H;
	drm_info(&h->drm, "panel, DSIM and DECON switched to %ux%u at 120 Hz\n", h->width, h->height);
}

static void hdpu_hw_init(struct hdpu *h)
{
	unsigned int b, k;
	int i;

	/* Display SysMMUs: CTRL_DISABLE in the global and VM control words, untranslated physical addresses. */
	for (i = 0; i < 3; i++) {
		writel(0, h->mmu[i] + REG_MMU_CTRL_VM);
		writel(0, h->mmu[i] + REG_MMU_CTRL);
	}

	/* DECON software reset (decon_reg_reset), the 4.19 configuration, command mode. */
	writel(readl(h->decon + GLOBAL_CONTROL) | GLOBAL_CONTROL_SRESET, h->decon + GLOBAL_CONTROL);
	for (i = 0; i < 2000 && (readl(h->decon + GLOBAL_CONTROL) & GLOBAL_CONTROL_SRESET); i++)
		udelay(10);
	for (b = 0; b < ARRAY_SIZE(hdpu_cfg); b++)
		for (k = 0; k < hdpu_cfg[b].n; k++) {
			u32 off = hdpu_cfg[b].start + k * 4;

			if (!hdpu_cfg_skip(off))
				writel(hdpu_cfg[b].val[k], h->decon + off);
		}
	writel(readl(h->decon + GLOBAL_CONTROL) | GLOBAL_CONTROL_OPERATION_CMD, h->decon + GLOBAL_CONTROL);

	/* The DSIM state machine may be left in a cut transfer (dsim_reg_function_reset keeps its SFRs). */
	if (readl(h->dsim + DSIM_LINK_STATUS1) & DSIM_CMD_MODE_ACTIVE) {
		writel(readl(h->dsim + DSIM_SWRST) | DSIM_SWRST_FUNCRST, h->dsim + DSIM_SWRST);
		for (i = 0; i < 1000 && (readl(h->dsim + DSIM_SWRST) & DSIM_SWRST_FUNCRST); i++)
			udelay(10);
	}

	if (fhd120)
		hdpu_fhd120_switch(h);

	/* IDMA channel 0: bus, QoS, recovery and deadlock values of the 4.19 driver, interrupts masked,
	 * 32-bit ARGB with pixel alpha 0xff. */
	writel(0x3333, h->idma + 0x110);
	writel(0x44444444, h->idma + 0x130);
	writel(0x44444444, h->idma + 0x134);
	writel(0xfffffffe, h->idma + 0x070);
	writel(0xfffffffe, h->idma + 0x100);
	writel(IDMA_ALL_IRQ_CLEAR | IDMA_ALL_IRQ_MASK, h->idma + IDMA_IRQ);
	rmw(h->idma + IDMA_IN_CON, (0xff << 24) | (0x3f << 8), 0xff << 24);
	writel(0, h->idma + IDMA_SRC_OFFSET);
	writel(h->height << 16 | h->width, h->idma + IDMA_IMG_SIZE);
	writel(0, h->idma + IDMA_IN_BASE_ADDR_C8);

	/* DPP channel 0: same size, ARGB, per-frame alpha. */
	writel(DPP_ALL_IRQ_CLEAR | DPP_ALL_IRQ_MASK, h->dpp + DPP_IRQ);
	rmw(h->dpp + DPP_IN_CON, BIT(3) | 0x7, 0);
	writel(h->height << 16 | h->width, h->dpp + DPP_IMG_SIZE);
	rmw(h->dpp + DPP_ENABLE, DPP_SFR_UPDATE_FORCE, DPP_SFR_UPDATE_FORCE);

	/* Window 0 with the geometry of the working 4.19 frame, on channel 0. */
	writel(0x00ff0d02, h->decon + WIN_CONTROL_0(WIN));
	writel(0x06000600, h->decon + WIN_CONTROL_1(WIN));
	writel(0, h->decon + WIN_START_POSITION(WIN));
	writel((h->height - 1) << 16 | (h->width - 1), h->decon + WIN_END_POSITION(WIN));
	rmw(h->decon + DATA_PATH_CONTROL_1, 0x7 << (4 * WIN), CH << (4 * WIN));
	rmw(h->decon + DATA_PATH_CONTROL_0, BIT(4 * WIN), BIT(4 * WIN));

	/* decon_reg_start, then the hardware (TE) trigger. */
	rmw(h->decon + GLOBAL_CONTROL, GLOBAL_CONTROL_DECON_EN | GLOBAL_CONTROL_DECON_EN_F, ~0);
	rmw(h->decon + SHADOW_REG_UPDATE_REQ, SHADOW_REG_UPDATE_REQ_GLOBAL, SHADOW_REG_UPDATE_REQ_GLOBAL);
	for (i = 0; i < 2000 && !(readl(h->decon + GLOBAL_CONTROL) & GLOBAL_CONTROL_RUN_STATUS); i++)
		udelay(10);
	rmw(h->decon + HW_SW_TRIG_CONTROL, HW_TRIG_EN | HW_TRIG_MASK_DECON | HW_TRIG_SEL_MASK, HW_TRIG_EN);

	/* Keep showing what S-Boot left until the first commit. */
	hdpu_scanout(h, HDPU_SPLASH_BASE, HDPU_W * 4);
	drm_info(&h->drm, "DECON0 started, global 0x%08x\n", readl(h->decon + GLOBAL_CONTROL));
}

/*
 * MIPI DSI host on the DSIM command FIFOs (dsim_write_data and dsim_read_data of the Samsung driver):
 * packet go on, the payload in 32-bit words, the 24-bit header (the DSIM adds the ECC; bit 24 asks for a
 * bus turnaround on reads), packet go off to send, then wait for both FIFOs to drain. A read then waits
 * for DSIM_INTSRC.RX_DATA_DONE and parses DSIM_RXFIFO.
 */
static int hdpu_dsi_read_reply(struct hdpu *h, const struct mipi_dsi_msg *msg)
{
	u8 *buf = msg->rx_buf;
	unsigned int n, i;
	u32 w, v;
	int ret;

	ret = readl_poll_timeout(h->dsim + DSIM_INTSRC, v, v & DSIM_INTSRC_RX_DATA_DONE, 10, 100000);
	writel(DSIM_INTSRC_RX_DATA_DONE, h->dsim + DSIM_INTSRC);
	if (ret)
		return ret;
	while (!(readl(h->dsim + DSIM_FIFOCTRL) & DSIM_FIFOCTRL_EMPTY_RX)) {
		w = readl(h->dsim + DSIM_RXFIFO);
		switch (w & 0xff) {
		case MIPI_DSI_RX_ACKNOWLEDGE_AND_ERROR_REPORT:
			drm_err(&h->drm, "DSI read 0x%02x: error report 0x%04x\n",
				msg->tx_len ? ((u8 *)msg->tx_buf)[0] : 0, (w >> 8) & 0xffff);
			return -EIO;
		case MIPI_DSI_RX_END_OF_TRANSMISSION:
			continue;
		case MIPI_DSI_RX_DCS_SHORT_READ_RESPONSE_1BYTE:
		case MIPI_DSI_RX_GENERIC_SHORT_READ_RESPONSE_1BYTE:
		case MIPI_DSI_RX_DCS_SHORT_READ_RESPONSE_2BYTE:
		case MIPI_DSI_RX_GENERIC_SHORT_READ_RESPONSE_2BYTE:
			n = ((w & 0xff) == MIPI_DSI_RX_DCS_SHORT_READ_RESPONSE_2BYTE ||
			     (w & 0xff) == MIPI_DSI_RX_GENERIC_SHORT_READ_RESPONSE_2BYTE) ? 2 : 1;
			n = min_t(unsigned int, n, msg->rx_len);
			for (i = 0; i < n; i++)
				buf[i] = w >> (8 + 8 * i);
			return n;
		case MIPI_DSI_RX_DCS_LONG_READ_RESPONSE:
		case MIPI_DSI_RX_GENERIC_LONG_READ_RESPONSE:
			n = (w >> 8) & 0xffff;
			for (i = 0; i < n; i++) {
				if (!(i % 4))
					w = readl(h->dsim + DSIM_RXFIFO);
				if (i < msg->rx_len)
					buf[i] = w >> (8 * (i % 4));
			}
			return min_t(unsigned int, n, msg->rx_len);
		default:
			drm_err(&h->drm, "DSI read: unexpected packet 0x%08x\n", w);
			return -EIO;
		}
	}
	return -ENODATA;
}

static ssize_t hdpu_dsi_transfer(struct mipi_dsi_host *host, const struct mipi_dsi_msg *msg)
{
	struct hdpu *h = container_of(host, struct hdpu, dsi_host);
	struct mipi_dsi_packet pkt;
	bool read = msg->rx_len && msg->rx_buf;
	size_t i, b;
	u32 v;
	int ret;

	ret = mipi_dsi_create_packet(&pkt, msg);
	if (ret)
		return ret;
	mutex_lock(&h->cmd_lock);
	if (read) {
		writel(DSIM_INTSRC_RX_DATA_DONE, h->dsim + DSIM_INTSRC);
		for (i = 0; i < 64 && !(readl(h->dsim + DSIM_FIFOCTRL) & DSIM_FIFOCTRL_EMPTY_RX); i++)
			readl(h->dsim + DSIM_RXFIFO);	/* drop stale replies */
	}
	rmw(h->dsim + DSIM_CMD_CONFIG, DSIM_CMD_CONFIG_PKT_GO_EN, DSIM_CMD_CONFIG_PKT_GO_EN);
	for (i = 0; i < pkt.payload_length; i += 4) {
		v = 0;
		for (b = 0; b < 4 && i + b < pkt.payload_length; b++)
			v |= pkt.payload[i + b] << (8 * b);
		writel(v, h->dsim + DSIM_PAYLOAD);
	}
	writel(pkt.header[0] | pkt.header[1] << 8 | pkt.header[2] << 16 | (read ? DSIM_PKTHDR_BTA : 0),
	       h->dsim + DSIM_PKTHDR);
	rmw(h->dsim + DSIM_CMD_CONFIG, DSIM_CMD_CONFIG_PKT_GO_EN, 0);
	ret = readl_poll_timeout(h->dsim + DSIM_FIFOCTRL, v,
				 (v & (DSIM_FIFOCTRL_EMPTY_PH_SFR | DSIM_FIFOCTRL_EMPTY_PL_SFR)) ==
				 (DSIM_FIFOCTRL_EMPTY_PH_SFR | DSIM_FIFOCTRL_EMPTY_PL_SFR), 10, 50000);
	if (ret) {
		drm_err(&h->drm, "DSI packet 0x%02x not sent (fifo 0x%08x)\n", pkt.header[0], v);
		goto out;
	}
	ret = read ? hdpu_dsi_read_reply(h, msg) : msg->tx_len;
	if (read && ret < 0)
		drm_err(&h->drm, "DSI read 0x%02x failed: %d\n", msg->tx_len ? ((u8 *)msg->tx_buf)[0] : 0, ret);
out:
	mutex_unlock(&h->cmd_lock);
	return ret;
}

static int hdpu_dsi_attach(struct mipi_dsi_host *host, struct mipi_dsi_device *dsi)
{
	return 0;
}

static int hdpu_dsi_detach(struct mipi_dsi_host *host, struct mipi_dsi_device *dsi)
{
	return 0;
}

static const struct mipi_dsi_host_ops hdpu_dsi_ops = {
	.attach = hdpu_dsi_attach,
	.detach = hdpu_dsi_detach,
	.transfer = hdpu_dsi_transfer,
};

/* The panel is the DSI child node; it probes after the host registers, so look it up lazily. */
static struct drm_panel *hdpu_panel(struct hdpu *h)
{
	struct device_node *np;

	if (h->panel)
		return h->panel;
	np = of_get_next_available_child(h->drm.dev->of_node, NULL);
	if (np) {
		struct drm_panel *p = of_drm_find_panel(np);

		of_node_put(np);
		if (!IS_ERR(p))
			h->panel = p;
	}
	return h->panel;
}

static irqreturn_t hdpu_irq(int irq, void *arg)
{
	struct hdpu *h = arg;
	u32 pend = readl(h->decon + INTERRUPT_PENDING);

	if (!pend)
		return IRQ_NONE;
	writel(pend, h->decon + INTERRUPT_PENDING);	/* write 1 to clear (decon_reg_clear_int) */
	if (pend & DPU_FRAME_DONE_INT_PEND)
		drm_crtc_handle_vblank(&h->pipe.crtc);
	return IRQ_HANDLED;
}

static void hdpu_pipe_update(struct drm_simple_display_pipe *pipe, struct drm_plane_state *old)
{
	struct hdpu *h = to_hdpu(pipe->crtc.dev);
	struct drm_plane_state *state = pipe->plane.state;
	struct drm_crtc *crtc = &pipe->crtc;
	struct drm_pending_vblank_event *event = crtc->state->event;

	if (state->fb && state->fb != old->fb)
		hdpu_scanout(h, drm_fb_dma_get_gem_addr(state->fb, state, 0), state->fb->pitches[0]);

	if (event) {
		crtc->state->event = NULL;
		spin_lock_irq(&crtc->dev->event_lock);
		if (drm_crtc_vblank_get(crtc) == 0)
			drm_crtc_arm_vblank_event(crtc, event);
		else
			drm_crtc_send_vblank_event(crtc, event);
		spin_unlock_irq(&crtc->dev->event_lock);
	}
}

static void hdpu_pipe_enable(struct drm_simple_display_pipe *pipe, struct drm_crtc_state *crtc_state,
			     struct drm_plane_state *plane_state)
{
	struct hdpu *h = to_hdpu(pipe->crtc.dev);

	if (plane_state->fb)
		hdpu_scanout(h, drm_fb_dma_get_gem_addr(plane_state->fb, plane_state, 0),
			     plane_state->fb->pitches[0]);
	drm_crtc_vblank_on(&pipe->crtc);
	if (hdpu_panel(h)) {
		drm_panel_prepare(h->panel);
		drm_panel_enable(h->panel);
	}
}

static void hdpu_pipe_disable(struct drm_simple_display_pipe *pipe)
{
	struct hdpu *h = to_hdpu(pipe->crtc.dev);

	/* Picture off and panel asleep; the DECON keeps running (stage 1). */
	if (hdpu_panel(h)) {
		drm_panel_disable(h->panel);
		drm_panel_unprepare(h->panel);
	}
	drm_crtc_vblank_off(&pipe->crtc);
}

static int hdpu_enable_vblank(struct drm_simple_display_pipe *pipe)
{
	return 0;	/* the frame done interrupt is always on */
}

static void hdpu_disable_vblank(struct drm_simple_display_pipe *pipe)
{
}

static const struct drm_simple_display_pipe_funcs hdpu_pipe_funcs = {
	.enable = hdpu_pipe_enable,
	.disable = hdpu_pipe_disable,
	.update = hdpu_pipe_update,
	.enable_vblank = hdpu_enable_vblank,
	.disable_vblank = hdpu_disable_vblank,
};

static int hdpu_conn_get_modes(struct drm_connector *conn)
{
	return drm_connector_helper_get_modes_fixed(conn, &to_hdpu(conn->dev)->mode);
}

static const struct drm_connector_helper_funcs hdpu_conn_helper_funcs = {
	.get_modes = hdpu_conn_get_modes,
};

static const struct drm_connector_funcs hdpu_conn_funcs = {
	.reset = drm_atomic_helper_connector_reset,
	.fill_modes = drm_helper_probe_single_connector_modes,
	.destroy = drm_connector_cleanup,
	.atomic_duplicate_state = drm_atomic_helper_connector_duplicate_state,
	.atomic_destroy_state = drm_atomic_helper_connector_destroy_state,
};

static const struct drm_mode_config_funcs hdpu_mode_config_funcs = {
	.fb_create = drm_gem_fb_create,
	.atomic_check = drm_atomic_helper_check,
	.atomic_commit = drm_atomic_helper_commit,
};

static const u32 hdpu_formats[] = { DRM_FORMAT_XRGB8888, DRM_FORMAT_ARGB8888 };

DEFINE_DRM_GEM_DMA_FOPS(hdpu_fops);

static const struct drm_driver hdpu_driver = {
	.driver_features = DRIVER_MODESET | DRIVER_GEM | DRIVER_ATOMIC,
	.name = "hyandssm-exynos990",
	.desc = "HyAndSSM Exynos 990 display (stage 1)",
	.major = 1,
	.minor = 0,
	.fops = &hdpu_fops,
	DRM_GEM_DMA_DRIVER_OPS,
	DRM_FBDEV_DMA_DRIVER_OPS,
};

static int hdpu_probe(struct platform_device *pdev)
{
	static const char * const mmu_names[] = { "sysmmu0", "sysmmu1", "sysmmu2" };
	struct device *dev = &pdev->dev;
	struct drm_device *drm;
	struct hdpu *h;
	int i, irq, ret;

	h = devm_drm_dev_alloc(dev, &hdpu_driver, struct hdpu, drm);
	if (IS_ERR(h))
		return PTR_ERR(h);
	drm = &h->drm;
	h->width = HDPU_W;
	h->height = HDPU_H;
	mutex_init(&h->cmd_lock);
	h->dsi_host.dev = dev;
	h->dsi_host.ops = &hdpu_dsi_ops;

	h->decon = devm_platform_ioremap_resource_byname(pdev, "decon");
	h->idma = devm_platform_ioremap_resource_byname(pdev, "idma");
	h->dpp = devm_platform_ioremap_resource_byname(pdev, "dpp");
	h->dsim = devm_platform_ioremap_resource_byname(pdev, "dsim");
	if (IS_ERR(h->decon) || IS_ERR(h->idma) || IS_ERR(h->dpp) || IS_ERR(h->dsim))
		return -ENOMEM;
	for (i = 0; i < 3; i++) {
		h->mmu[i] = devm_platform_ioremap_resource_byname(pdev, mmu_names[i]);
		if (IS_ERR(h->mmu[i]))
			return PTR_ERR(h->mmu[i]);
	}
	irq = platform_get_irq_byname(pdev, "frame_done");
	if (irq < 0)
		return irq;

	/* Physical addresses (SysMMUs in bypass); the IDMA base registers are 32-bit. */
	ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(32));
	if (ret)
		return ret;

	ret = aperture_remove_conflicting_devices(HDPU_SPLASH_BASE, HDPU_SPLASH_SIZE, hdpu_driver.name);
	if (ret)
		return ret;

	ret = drmm_mode_config_init(drm);
	if (ret)
		return ret;
	drm->mode_config.min_width = HDPU_FHD_W;
	drm->mode_config.max_width = HDPU_W;
	drm->mode_config.min_height = HDPU_FHD_H;
	drm->mode_config.max_height = HDPU_H;
	drm->mode_config.funcs = &hdpu_mode_config_funcs;

	ret = drm_connector_init(drm, &h->conn, &hdpu_conn_funcs, DRM_MODE_CONNECTOR_DSI);
	if (ret)
		return ret;
	drm_connector_helper_add(&h->conn, &hdpu_conn_helper_funcs);
	h->conn.display_info.width_mm = 71;
	h->conn.display_info.height_mm = 158;

	ret = drm_simple_display_pipe_init(drm, &h->pipe, &hdpu_pipe_funcs, hdpu_formats,
					   ARRAY_SIZE(hdpu_formats), NULL, &h->conn);
	if (ret)
		return ret;
	ret = drm_vblank_init(drm, 1);
	if (ret)
		return ret;

	hdpu_hw_init(h);

	/* The one mode: what hdpu_hw_init left (1440x3200 at 60 Hz, or 1080x2400 at 120 Hz). */
	{
		int refresh = h->width == HDPU_FHD_W ? 120 : 60;
		struct drm_display_mode mode = {
			DRM_SIMPLE_MODE(h->width, h->height, 71, 158),
		};

		mode.clock = h->width * h->height * refresh / 1000;
		h->mode = mode;
		drm_mode_set_name(&h->mode);
	}

	ret = mipi_dsi_host_register(&h->dsi_host);
	if (ret)
		return ret;

	ret = devm_request_irq(dev, irq, hdpu_irq, 0, dev_name(dev), h);
	if (ret)
		return ret;

	drm_mode_config_reset(drm);
	platform_set_drvdata(pdev, drm);
	ret = drm_dev_register(drm, 0);
	if (ret)
		return ret;
	drm_client_setup(drm, NULL);
	return 0;
}

static void hdpu_remove(struct platform_device *pdev)
{
	struct drm_device *drm = platform_get_drvdata(pdev);

	drm_dev_unplug(drm);
	drm_atomic_helper_shutdown(drm);
	mipi_dsi_host_unregister(&to_hdpu(drm)->dsi_host);
}

static void hdpu_shutdown(struct platform_device *pdev)
{
	drm_atomic_helper_shutdown(platform_get_drvdata(pdev));
}

static const struct of_device_id hdpu_of_match[] = {
	{ .compatible = "hyandssm,exynos990-decon" },
	{ }
};
MODULE_DEVICE_TABLE(of, hdpu_of_match);

static struct platform_driver hdpu_platform_driver = {
	.probe = hdpu_probe,
	.remove = hdpu_remove,
	.shutdown = hdpu_shutdown,
	.driver = {
		.name = "hyandssm-exynos990-decon",
		.of_match_table = hdpu_of_match,
	},
};
module_platform_driver(hdpu_platform_driver);

MODULE_DESCRIPTION("HyAndSSM Exynos 990 display, stage 1");
MODULE_LICENSE("GPL");
