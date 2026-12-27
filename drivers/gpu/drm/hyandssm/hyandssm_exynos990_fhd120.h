/* SPDX-License-Identifier: GPL-2.0 */
/*
 * HyAndSSM Exynos 990 display: the S20+ panel switched from 1440x3200 60 Hz (what the bootloader chain
 * leaves) to 1080x2400 120 Hz "HS", the Samsung FHD+ 120 Hz mode.
 *
 * Panel side: the display-mode sequence of the Samsung S6E3HAB driver for this panel (panel id 81 11 04:
 * the y2s panel-lut gives "s6e3hab_hubble2_a3_s0_default_osc_96_5m_rev03", whose display-mode-seq is
 * hubble2_a3_s0_osc_96_5m_display_mode_cmdtbl), with the rows its map tables pick for 1080x2400 120 HS:
 * the DSU (DDI scaler) PPS, CASET, PASET and scaler of SCALER_x1_78, then the 120 HS oscillator, LTPS and
 * fps values. VFP (16 lines), PWR_GEN and SRC_AMP are the same as at 60 Hz. The brightness parameters
 * (set_bl_param_seq) are not resent: the panel keeps the 60 Hz gamma values. From
 * drivers/video/fbdev/exynos/panel/s6e3hab/s6e3hab_hubble2_a3_s0_panel.h and s6e3hab.c of the Samsung
 * 4.19 kernel (Samsung Electronics, GPL-2.0). Commands with a parameter offset get the Samsung "point
 * gpara" packet first: B0 <offset> <command>.
 *
 * SoC side: the DECON and DSIM registers the Samsung DPU CAL multi-resolution path writes
 * (dpu_set_mres_config: dsim_reg_set_mres, decon_reg_set_mres; cal_9830 of the same kernel), computed by
 * running that CAL code on the registers of a 4.19 capture at 1440x3200 (where it changes nothing), then
 * for 1080x2400 (2 DSC encoders, 2 slices of 540x40, enc_sw 180, cmd_lp_ref 10317 from the S20+ display
 * mode table).
 */
#ifndef HYANDSSM_EXYNOS990_FHD120_H
#define HYANDSSM_EXYNOS990_FHD120_H

#define HDPU_FHD_W	1080
#define HDPU_FHD_H	2400

struct hdpu_reg_val {
	u16 off;
	u32 val;
};

static const struct hdpu_reg_val hdpu_fhd_decon[] = {
	{ 0x00a0, 0x09600438 },	/* blender background size */
	{ 0x0120, 0x096000b4 },	/* OUTFIFO size 0, 1, 2 (compressed width 180) */
	{ 0x0124, 0x000000b4 },
	{ 0x0128, 0x002800b4 },
	{ 0x0200, 0x09600438 },	/* scaled size */
	{ 0x400c, 0x000030b4 },	/* DSC0: control 3, PPS 04-07, 08-11, 12-15, 20-23, 24-27, 28-31 */
	{ 0x4024, 0x30800960 },
	{ 0x4028, 0x021c0028 },
	{ 0x402c, 0x021c021c },
	{ 0x4034, 0x002003dd },
	{ 0x4038, 0x0007000c },
	{ 0x403c, 0x0277028b },
	{ 0x500c, 0x000030b4 },	/* DSC1: the same */
	{ 0x5024, 0x30800960 },
	{ 0x5028, 0x021c0028 },
	{ 0x502c, 0x021c021c },
	{ 0x5034, 0x002003dd },
	{ 0x5038, 0x0007000c },
	{ 0x503c, 0x0277028b },
};

static const struct hdpu_reg_val hdpu_fhd_dsim[] = {
	{ 0x0030, 0x00000960 },	/* vertical resolution */
	{ 0x0034, 0x0000284d },	/* command mode underrun LP reference (cmd_lp_ref 10317) */
	{ 0x0038, 0x00000168 },	/* threshold: enc_sw x slices = 360 */
	{ 0x003c, 0x09600168 },	/* resolution */
	{ 0x0078, 0x021c021c },	/* DSC slice sizes */
};

/* DSI packets: t is the DSI data type, d the payload. */
struct hdpu_dsi_cmd {
	u8 t;
	u8 len;
	const u8 *d;
};

#define HDPU_DCS(...)	{ MIPI_DSI_DCS_LONG_WRITE, sizeof((const u8[]){ __VA_ARGS__ }), (const u8[]){ __VA_ARGS__ } }

/* PPS for DSU mode 2: 1080x2400, slices of 540x40 (hubble2_a3_s0_pps_table[0][SCALER_x1_78]). */
static const u8 hdpu_fhd_pps[128] = {
	0x11, 0x00, 0x00, 0x89, 0x30, 0x80, 0x09, 0x60, 0x04, 0x38, 0x00, 0x28, 0x02, 0x1C, 0x02, 0x1C,
	0x02, 0x00, 0x02, 0x0E, 0x00, 0x20, 0x03, 0xDD, 0x00, 0x07, 0x00, 0x0C, 0x02, 0x77, 0x02, 0x8B,
	0x18, 0x00, 0x10, 0xF0, 0x03, 0x0C, 0x20, 0x00, 0x06, 0x0B, 0x0B, 0x33, 0x0E, 0x1C, 0x2A, 0x38,
	0x46, 0x54, 0x62, 0x69, 0x70, 0x77, 0x79, 0x7B, 0x7D, 0x7E, 0x01, 0x02, 0x01, 0x00, 0x09, 0x40,
	0x09, 0xBE, 0x19, 0xFC, 0x19, 0xFA, 0x19, 0xF8, 0x1A, 0x38, 0x1A, 0x78, 0x1A, 0xB6, 0x2A, 0xF6,
	0x2B, 0x34, 0x2B, 0x74, 0x3B, 0x74, 0x6B, 0xF4,
};

static const struct hdpu_dsi_cmd hdpu_fhd120_seq[] = {
	HDPU_DCS(0x9F, 0xA5, 0xA5),			/* level 1 key */
	HDPU_DCS(0xF0, 0x5A, 0x5A),			/* level 2 key */
	{ MIPI_DSI_COMPRESSION_MODE, 1, (const u8[]){ 0x01 } },	/* DSC on */
	{ MIPI_DSI_PICTURE_PARAMETER_SET, sizeof(hdpu_fhd_pps), hdpu_fhd_pps },
	HDPU_DCS(0x2A, 0x00, 0x00, 0x04, 0x37),		/* CASET 0..1079 */
	HDPU_DCS(0x2B, 0x00, 0x00, 0x09, 0x5F),		/* PASET 0..2399 */
	HDPU_DCS(0xBA, 0x02, 0x26, 0x08, 0x08, 0xF3),	/* DSU scaler x1.78 */
	HDPU_DCS(0xF2, 0xC0),				/* oscillator: HS */
	HDPU_DCS(0xB0, 0x0B, 0xF2), HDPU_DCS(0xF2, 0x00, 0x10),	/* VFP normal: 16 */
	HDPU_DCS(0xB0, 0x06, 0xF2), HDPU_DCS(0xF2, 0x00, 0x10),	/* VFP HS: 16 */
	HDPU_DCS(0xB0, 0x06, 0xF3), HDPU_DCS(0xF3, 0x00),		/* PWR_GEN: adaptive sync off */
	HDPU_DCS(0xB0, 0x18, 0xF6), HDPU_DCS(0xF6, 0x01),		/* SRC_AMP: adaptive sync off */
	HDPU_DCS(0xB0, 0x03, 0xCB), HDPU_DCS(0xCB, 0x85),		/* LTPS 0: HS */
	HDPU_DCS(0xB0, 0x54, 0xCB),
	HDPU_DCS(0xCB, 0x17, 0x53, 0x00, 0x00, 0x00, 0x40, 0x17, 0x53),	/* LTPS 1, OSC 96.5: HS */
	HDPU_DCS(0xB0, 0x8E, 0xCB),
	HDPU_DCS(0xCB, 0x18, 0x1C, 0x00, 0x00, 0x00, 0xD8, 0x18, 0x1C),	/* LTPS 2, OSC 96.5: HS */
	HDPU_DCS(0x60, 0x20),				/* fps: 120 */
	HDPU_DCS(0xF7, 0x0F),				/* gamma/parameter update */
	HDPU_DCS(0xF0, 0xA5, 0xA5),
	HDPU_DCS(0x9F, 0x5A, 0x5A),
};

#endif
