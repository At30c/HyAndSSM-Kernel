// SPDX-License-Identifier: GPL-2.0
/*
 * Samsung S6E3HAB command mode DSI panel (1440x3200 with DSC), as on the Galaxy S20+ (y2s/y2slte,
 * "hubble2" in the Samsung kernel). HyAndSSM stage 1: the panel is powered and initialised by the
 * bootloader chain, and this driver only turns the picture off and on (display off/on, sleep in/out),
 * so DRM can blank the screen. Power rails, reset, the full initialisation and brightness (the panel
 * dims through gamma/AOR tables) come later.
 *
 * Command bytes and delays from the Samsung MCD panel tables of the Galaxy S20+ 4.19 kernel
 * (drivers/video/fbdev/exynos/panel/s6e3hab/s6e3hab_hubble2_a3_s0_panel.h, Samsung Electronics, GPL-2.0):
 * level 1 key 9F A5 A5 / 9F 5A 5A around display on/off and sleep in, 20 ms after sleep out, 120 ms after
 * sleep in.
 */
#include <linux/module.h>
#include <linux/of.h>

#include <drm/drm_connector.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_panel.h>

struct s6e3hab {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
};

static inline struct s6e3hab *to_s6e3hab(struct drm_panel *panel)
{
	return container_of(panel, struct s6e3hab, panel);
}

#define s6e3hab_key1_on(ctx)	mipi_dsi_dcs_write_seq_multi(ctx, 0x9f, 0xa5, 0xa5)
#define s6e3hab_key1_off(ctx)	mipi_dsi_dcs_write_seq_multi(ctx, 0x9f, 0x5a, 0x5a)

static int s6e3hab_prepare(struct drm_panel *panel)
{
	struct mipi_dsi_multi_context ctx = { .dsi = to_s6e3hab(panel)->dsi };

	s6e3hab_key1_on(&ctx);
	mipi_dsi_dcs_exit_sleep_mode_multi(&ctx);
	s6e3hab_key1_off(&ctx);
	mipi_dsi_msleep(&ctx, 20);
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
module_mipi_dsi_driver(s6e3hab_driver);

MODULE_DESCRIPTION("Samsung S6E3HAB DSI panel (Galaxy S20+), stage 1");
MODULE_LICENSE("GPL");
