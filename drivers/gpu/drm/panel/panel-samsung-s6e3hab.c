// SPDX-License-Identifier: GPL-2.0
/*
 * Samsung S6E3HAB command mode DSI panel (1440x3200 with DSC), as on the Galaxy S20+ (y2s/y2slte,
 * "hubble2" in the Samsung kernel). HyAndSSM stage 1: the panel is powered and initialised by the
 * bootloader chain, and this driver only turns the picture off and on (display off/on, sleep in/out),
 * so DRM can blank the screen, sets its brightness and turns on the touch sync output. Power rails, reset and the full initialisation
 * come later.
 *
 * Command bytes and delays from the Samsung MCD panel tables of the Galaxy S20+ 4.19 kernel
 * (drivers/video/fbdev/exynos/panel/s6e3hab/s6e3hab_hubble2_a3_s0_panel.h, Samsung Electronics, GPL-2.0):
 * level 1 key 9F A5 A5 / 9F 5A 5A around display on/off and sleep in, 20 ms after sleep out, 120 ms after
 * sleep in; the TSP_HSYNC packet (B9) under the level 2 key F0 5A 5A / F0 A5 A5.
 */
#include <linux/backlight.h>
#include <linux/ktime.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/spi/spi.h>
#include <linux/unaligned.h>

#include <drm/drm_connector.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_panel.h>

struct s6e3hab {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	const struct s6e3hab_flash *flash;
};

static inline struct s6e3hab *to_s6e3hab(struct drm_panel *panel)
{
	return container_of(panel, struct s6e3hab, panel);
}

#define s6e3hab_key1_on(ctx)	mipi_dsi_dcs_write_seq_multi(ctx, 0x9f, 0xa5, 0xa5)
#define s6e3hab_key1_off(ctx)	mipi_dsi_dcs_write_seq_multi(ctx, 0x9f, 0x5a, 0x5a)
#define s6e3hab_key2_on(ctx)	mipi_dsi_dcs_write_seq_multi(ctx, 0xf0, 0x5a, 0x5a)
#define s6e3hab_key2_off(ctx)	mipi_dsi_dcs_write_seq_multi(ctx, 0xf0, 0xa5, 0xa5)

/*
 * Brightness. Each level is a gamma set plus AOR (how long the pixels stay off in a frame), VINT, ELVSS,
 * DBV and IRC values. The factory writes the sets of each single panel in an SPI flash on the panel
 * ("dim flash" of the Samsung driver); without them the colours would be wrong, so nothing is sent until
 * a table with a good checksum is in memory. The flash is only ever read (command 0x03).
 *
 * Flash layout, level tables, packets and interpolation from the Samsung MCD panel driver (panel_bl.c,
 * panel_irc.c, dimming.c, s6e3hab.c and s6e3hab_hubble2_a3_s0_panel*.h, Samsung Electronics, GPL-2.0).
 */
#define NR_LEVELS		74	/* 2 to 420 nit; the high brightness levels come later */
#define BRT_SCALE		100
#define BRT_MAX			(255 * BRT_SCALE)
#define VTOTAL			3232
#define GAMMA_LEN		34
#define IRC_LEN			33
#define NIT_MAX			420

/* 60 Hz normal speed partition. Rows are stored from the brightest level to the dimmest. */
#define FLASH_DIM_60NS		0xf0000
#define FLASH_ROWS		90	/* AOR, VINT, ELVSS and IRC include high brightness */
#define FLASH_OFS_GAMMA		34	/* after the high brightness gamma */
#define FLASH_OFS_AOR		(FLASH_OFS_GAMMA + GAMMA_LEN * NR_LEVELS)
#define FLASH_OFS_VINT		(FLASH_OFS_AOR + 2 * FLASH_ROWS)
#define FLASH_OFS_ELVSS		(FLASH_OFS_VINT + FLASH_ROWS)
#define FLASH_OFS_IRC		(FLASH_OFS_ELVSS + 3 * FLASH_ROWS)
#define FLASH_DATA_LEN		(FLASH_OFS_IRC + IRC_LEN * FLASH_ROWS + (GAMMA_LEN + 2) * 37)
#define FLASH_OFS_CHECKSUM	0x26b4	/* big endian 16-bit byte sum, then the magic number 1 */

static const u8 level_brt[NR_LEVELS] = {
	0, 7, 14, 21, 28, 35, 36, 38, 40, 42, 44, 46, 48, 50, 52, 54, 56, 57, 59, 61, 63, 65, 67, 69, 70,
	72, 74, 76, 78, 80, 82, 84, 86, 88, 90, 92, 94, 96, 98, 100, 102, 104, 106, 108, 110, 112, 114,
	116, 118, 120, 122, 124, 126, 128, 135, 142, 149, 157, 165, 174, 183, 193, 201, 210, 219, 223,
	227, 230, 234, 238, 242, 246, 250, 255,
};

static const u16 level_nit[NR_LEVELS] = {
	2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 19, 20, 21, 22, 24, 25, 27, 29, 30, 32, 34,
	37, 39, 41, 44, 47, 50, 53, 56, 60, 64, 68, 72, 77, 82, 87, 93, 98, 105, 111, 119, 126, 134, 143,
	152, 162, 172, 183, 195, 207, 220, 234, 249, 265, 282, 300, 316, 333, 350, 357, 365, 372, 380, 387,
	395, 403, 412, 420,
};

static const u16 level_dbv[NR_LEVELS] = {
	0x00a, 0x00f, 0x014, 0x018, 0x01d, 0x022, 0x027, 0x02b, 0x030, 0x035, 0x03a, 0x03e, 0x043, 0x048,
	0x04d, 0x052, 0x05b, 0x060, 0x065, 0x06a, 0x073, 0x078, 0x082, 0x08c, 0x090, 0x09a, 0x0a4, 0x0b2,
	0x0bc, 0x0c6, 0x0d4, 0x0e3, 0x0f1, 0x100, 0x10e, 0x121, 0x135, 0x148, 0x15c, 0x176, 0x18f, 0x1a8,
	0x1c7, 0x1e0, 0x202, 0x21e, 0x245, 0x266, 0x28d, 0x2b8, 0x2e3, 0x313, 0x343, 0x378, 0x3b3, 0x3ed,
	0x42c, 0x471, 0x4ba, 0x508, 0x55a, 0x5b1, 0x5fe, 0x650, 0x6a4, 0x6c7, 0x6ef, 0x711, 0x739, 0x75c,
	0x783, 0x7ab, 0x7d7, 0x7ff,
};

struct s6e3hab_flash {
	u8 data[FLASH_DATA_LEN];
};

static int s6e3hab_flash_read(struct spi_device *spi, u32 addr, void *buf, unsigned int len)
{
	u8 cmd[4] = { 0x03, addr >> 16, addr >> 8, addr };

	return spi_write_then_read(spi, cmd, sizeof(cmd), buf, len);
}

static int s6e3hab_flash_probe(struct spi_device *spi)
{
	struct s6e3hab_flash *flash;
	u8 tail[3], id[3] = { }, rdid = 0x9f;
	u16 sum = 0, want;
	ktime_t start = ktime_get();
	int i, ret;

	flash = devm_kzalloc(&spi->dev, sizeof(*flash), GFP_KERNEL);
	if (!flash)
		return -ENOMEM;
	ret = spi_write_then_read(spi, &rdid, 1, id, sizeof(id));
	if (!ret)
		ret = s6e3hab_flash_read(spi, FLASH_DIM_60NS, flash->data, sizeof(flash->data));
	if (!ret)
		ret = s6e3hab_flash_read(spi, FLASH_DIM_60NS + FLASH_OFS_CHECKSUM, tail, sizeof(tail));
	if (ret)
		return dev_err_probe(&spi->dev, ret, "flash read failed\n");
	for (i = 0; i < FLASH_DATA_LEN; i++)
		sum += flash->data[i];
	want = tail[0] << 8 | tail[1];
	dev_info(&spi->dev, "flash id %3ph, dimming checksum %04x/%04x, magic %u, %lld ms\n", id, sum, want,
		 tail[2], ktime_ms_delta(ktime_get(), start));
	if (sum != want || !sum || tail[2] != 1) {
		dev_err(&spi->dev, "no valid dimming table, the brightness stays as the bootloader left it\n");
		return -EINVAL;
	}
	spi_set_drvdata(spi, flash);
	return 0;
}

static const struct of_device_id s6e3hab_flash_of_match[] = {
	{ .compatible = "samsung,s6e3hab-flash" },
	{ }
};
MODULE_DEVICE_TABLE(of, s6e3hab_flash_of_match);

static const struct spi_device_id s6e3hab_flash_ids[] = {
	{ "s6e3hab-flash" },
	{ }
};
MODULE_DEVICE_TABLE(spi, s6e3hab_flash_ids);

static struct spi_driver s6e3hab_flash_driver = {
	.probe = s6e3hab_flash_probe,
	.id_table = s6e3hab_flash_ids,
	.driver = {
		.name = "s6e3hab-flash",
		.of_match_table = s6e3hab_flash_of_match,
		.suppress_bind_attrs = true,	/* the panel keeps a pointer to the table */
	},
};

static const struct s6e3hab_flash *s6e3hab_get_flash(struct s6e3hab *ctx)
{
	struct device_node *np;
	struct device *dev;

	if (ctx->flash)
		return ctx->flash;
	np = of_parse_phandle(ctx->dsi->dev.of_node, "samsung,dimming-flash", 0);
	if (!np)
		return NULL;
	dev = bus_find_device_by_of_node(&spi_bus_type, np);
	of_node_put(np);
	if (dev) {
		ctx->flash = dev_get_drvdata(dev);
		put_device(dev);
	}
	return ctx->flash;
}

/* from + (to - from) * cur / total, half up on the distance (interpolation_round) */
static int interp(int from, int to, int cur, int total)
{
	int d = DIV_ROUND_CLOSEST_ULL((u64)abs(to - from) * cur, total);

	return to >= from ? from + d : from - d;
}

/* The first three values have 10 bits (the high ones in byte 0), the next 27 have 8 and the last six 4. */
static void interp_gamma(u8 *out, const u8 *lo, const u8 *hi, int cur, int total)
{
	int i, shift, v;

	memset(out, 0, GAMMA_LEN);
	for (i = 0; i < 3; i++) {
		shift = 4 - 2 * i;
		v = interp((lo[0] >> shift & 3) << 8 | lo[1 + i], (hi[0] >> shift & 3) << 8 | hi[1 + i], cur, total);
		out[0] |= (v >> 8 & 3) << shift;
		out[1 + i] = v;
	}
	for (i = 4; i < 31; i++)
		out[i] = interp(lo[i], hi[i], cur, total);
	for (i = 31; i < GAMMA_LEN; i++)
		out[i] = interp(lo[i] >> 4, hi[i] >> 4, cur, total) << 4 | interp(lo[i] & 15, hi[i] & 15, cur, total);
}

static int s6e3hab_set_level(struct s6e3hab *ctx, unsigned int brt)
{
	const struct s6e3hab_flash *flash = s6e3hab_get_flash(ctx);
	struct mipi_dsi_multi_context dsi = { .dsi = ctx->dsi };
	const u8 *gamma, *aor, *irc_max;
	unsigned int up, lo, row, cur, total, mnit, a;
	u8 pkt[1 + GAMMA_LEN], irc[1 + IRC_LEN];
	int i;

	if (!flash)
		return -ENODEV;
	for (up = 0; up < NR_LEVELS - 1 && level_brt[up] * BRT_SCALE < brt; up++)
		;
	lo = up ? up - 1 : 0;
	total = up ? (level_brt[up] - level_brt[lo]) * BRT_SCALE : 1;
	cur = up ? brt - level_brt[lo] * BRT_SCALE : 1;
	mnit = interp(level_nit[lo] * 1000, level_nit[up] * 1000, cur, total);
	row = FLASH_ROWS - 1 - up;

	gamma = flash->data + FLASH_OFS_GAMMA;
	pkt[0] = 0xca;
	interp_gamma(pkt + 1, gamma + (NR_LEVELS - 1 - lo) * GAMMA_LEN, gamma + (NR_LEVELS - 1 - up) * GAMMA_LEN,
		     cur, total);
	aor = flash->data + FLASH_OFS_AOR;
	a = interp(get_unaligned_be16(aor + 2 * (FLASH_ROWS - 1 - lo)), get_unaligned_be16(aor + 2 * row), cur,
		   total);
	/* IRC: the 15 dynamic values follow the luminance, the others come from the top level row */
	irc_max = flash->data + FLASH_OFS_IRC + (FLASH_ROWS - NR_LEVELS) * IRC_LEN;
	irc[0] = 0x92;
	memcpy(irc + 1, irc_max, IRC_LEN);
	irc[2] = 0x65;	/* "moderato" mode */
	irc[3] = 0xff;
	irc[4] = 0x01;
	irc[5] = 0x00;
	for (i = 14; i < 29; i++)
		irc[1 + i] = DIV_ROUND_CLOSEST(irc_max[i] * mnit, NIT_MAX * 1000);

	s6e3hab_key2_on(&dsi);
	mipi_dsi_dcs_write_buffer_multi(&dsi, pkt, sizeof(pkt));
	mipi_dsi_dcs_write_var_seq_multi(&dsi, 0xb1, a >> 8, a & 0xff);
	mipi_dsi_dcs_write_var_seq_multi(&dsi, 0x6a, level_dbv[up] >> 8, level_dbv[up] & 0xff, 0x01);
	mipi_dsi_dcs_write_var_seq_multi(&dsi, 0xf4, 0x30, 0x02, 0x2b, 0x6b, flash->data[FLASH_OFS_VINT + row]);
	mipi_dsi_dcs_write_seq_multi(&dsi, 0xb0, 0x0a, 0x92);
	mipi_dsi_dcs_write_buffer_multi(&dsi, irc, sizeof(irc));
	/* 25 degrees, ELVSS of the "over zero" column */
	mipi_dsi_dcs_write_var_seq_multi(&dsi, 0xb5, 0x19, level_nit[up] <= 39 ? 0xcc : 0xdc,
					 flash->data[FLASH_OFS_ELVSS + 3 * row]);
	mipi_dsi_dcs_write_seq_multi(&dsi, 0x53, 0x00);	/* high brightness off */
	mipi_dsi_dcs_write_seq_multi(&dsi, 0xf7, 0x0f);	/* latch */
	s6e3hab_key2_off(&dsi);
	dev_dbg(&ctx->dsi->dev, "brightness %u: %u.%03u nit, level %u, aor %03x\n", brt, mnit / 1000,
		mnit % 1000, up, a);
	return dsi.accum_err;
}

static int s6e3hab_bl_update_status(struct backlight_device *bd)
{
	struct s6e3hab *ctx = bl_get_data(bd);

	if (backlight_is_blank(bd))
		return 0;	/* display off does it */
	return s6e3hab_set_level(ctx, backlight_get_brightness(bd));
}

static const struct backlight_ops s6e3hab_bl_ops = {
	.update_status = s6e3hab_bl_update_status,
};


static int s6e3hab_prepare(struct drm_panel *panel)
{
	struct mipi_dsi_multi_context ctx = { .dsi = to_s6e3hab(panel)->dsi };

	s6e3hab_key1_on(&ctx);
	mipi_dsi_dcs_exit_sleep_mode_multi(&ctx);
	s6e3hab_key1_off(&ctx);
	mipi_dsi_msleep(&ctx, 20);

	/*
	 * TSP_HSYNC of the Samsung init table: the panel drives the touch controller's sync line. The
	 * bootloader leaves it unset, and the touch controller then free-runs at 60 Hz whatever the panel
	 * refresh; with it the touch reports follow the panel (120 Hz at FHD+ 120 Hz, tested on the y2slte).
	 */
	s6e3hab_key2_on(&ctx);
	mipi_dsi_dcs_write_seq_multi(&ctx, 0xb9, 0x01, 0xc0, 0x81, 0x09, 0x00, 0x00, 0x00, 0x11, 0x03);
	s6e3hab_key2_off(&ctx);
	return ctx.accum_err;
}

static int s6e3hab_enable(struct drm_panel *panel)
{
	struct mipi_dsi_multi_context ctx = { .dsi = to_s6e3hab(panel)->dsi };

	s6e3hab_key1_on(&ctx);
	mipi_dsi_dcs_set_display_on_multi(&ctx);
	s6e3hab_key1_off(&ctx);
	return ctx.accum_err;
}

static int s6e3hab_disable(struct drm_panel *panel)
{
	struct mipi_dsi_multi_context ctx = { .dsi = to_s6e3hab(panel)->dsi };

	s6e3hab_key1_on(&ctx);
	mipi_dsi_dcs_set_display_off_multi(&ctx);
	s6e3hab_key1_off(&ctx);
	return ctx.accum_err;
}

static int s6e3hab_unprepare(struct drm_panel *panel)
{
	struct mipi_dsi_multi_context ctx = { .dsi = to_s6e3hab(panel)->dsi };

	s6e3hab_key1_on(&ctx);
	mipi_dsi_dcs_enter_sleep_mode_multi(&ctx);
	s6e3hab_key1_off(&ctx);
	mipi_dsi_msleep(&ctx, 120);
	return ctx.accum_err;
}

static const struct drm_panel_funcs s6e3hab_funcs = {
	.prepare = s6e3hab_prepare,
	.enable = s6e3hab_enable,
	.disable = s6e3hab_disable,
	.unprepare = s6e3hab_unprepare,
};

static int s6e3hab_probe(struct mipi_dsi_device *dsi)
{
	const struct backlight_properties props = {
		.type = BACKLIGHT_RAW,
		.brightness = 128 * BRT_SCALE,
		.max_brightness = BRT_MAX,
	};
	struct s6e3hab *ctx;
	int ret;

	ctx = devm_drm_panel_alloc(&dsi->dev, struct s6e3hab, panel, &s6e3hab_funcs,
				   DRM_MODE_CONNECTOR_DSI);
	if (IS_ERR(ctx))
		return PTR_ERR(ctx);
	ctx->dsi = dsi;
	mipi_dsi_set_drvdata(dsi, ctx);
	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = MIPI_DSI_CLOCK_NON_CONTINUOUS;

	/* Panel id (0x04, 3 bytes, S6E3HAB_ID_REG of the Samsung driver): proves DSI reads work. */
	{
		u8 id[3] = { };

		ret = mipi_dsi_set_maximum_return_packet_size(dsi, sizeof(id));
		if (!ret)
			ret = mipi_dsi_dcs_read(dsi, 0x04, id, sizeof(id));
		if (ret == sizeof(id))
			dev_info(&dsi->dev, "panel id %02x %02x %02x\n", id[0], id[1], id[2]);
		else
			dev_warn(&dsi->dev, "panel id read failed: %d\n", ret);
	}

	ctx->panel.backlight = devm_backlight_device_register(&dsi->dev, "panel", &dsi->dev, ctx,
							      &s6e3hab_bl_ops, &props);
	if (IS_ERR(ctx->panel.backlight))
		return dev_err_probe(&dsi->dev, PTR_ERR(ctx->panel.backlight), "backlight\n");

	drm_panel_add(&ctx->panel);
	ret = mipi_dsi_attach(dsi);
	if (ret) {
		drm_panel_remove(&ctx->panel);
		return ret;
	}
	return 0;
}

static void s6e3hab_remove(struct mipi_dsi_device *dsi)
{
	struct s6e3hab *ctx = mipi_dsi_get_drvdata(dsi);

	mipi_dsi_detach(dsi);
	drm_panel_remove(&ctx->panel);
}

static const struct of_device_id s6e3hab_of_match[] = {
	{ .compatible = "samsung,s6e3hab" },
	{ }
};
MODULE_DEVICE_TABLE(of, s6e3hab_of_match);

static struct mipi_dsi_driver s6e3hab_driver = {
	.probe = s6e3hab_probe,
	.remove = s6e3hab_remove,
	.driver = {
		.name = "panel-samsung-s6e3hab",
		.of_match_table = s6e3hab_of_match,
	},
};
static int __init s6e3hab_init(void)
{
	int ret = spi_register_driver(&s6e3hab_flash_driver);

	if (ret)
		return ret;
	ret = mipi_dsi_driver_register(&s6e3hab_driver);
	if (ret)
		spi_unregister_driver(&s6e3hab_flash_driver);
	return ret;
}
module_init(s6e3hab_init);

static void __exit s6e3hab_exit(void)
{
	mipi_dsi_driver_unregister(&s6e3hab_driver);
	spi_unregister_driver(&s6e3hab_flash_driver);
}
module_exit(s6e3hab_exit);

MODULE_DESCRIPTION("Samsung S6E3HAB DSI panel (Galaxy S20+), stage 1");
MODULE_LICENSE("GPL");
