# Exynos 990 display: how the Samsung 4.19 driver drives the S20+ panel

Study of the Samsung DPU driver in our 4.19 kernel (`drivers/video/fbdev/exynos/dpu30`, the
LineageOS universal9830 tree HyOS990 builds), written before implementing the display in the
HyAndSSM 6.18 kernel. Register values read on the device are from 17-18/12/2026 (SM-G985F, y2slte).
Source files are named relative to `dpu30/`; the register layout is in `cal_9830/regs-*.h`.

## Hardware path

```
framebuffer (DRAM, IOVA) -> SysMMU DPUD0/1/2 -> IDMA (DMA channel) -> DPP (format, size)
  -> DECON0 window -> blender -> DSC encoder -> OUTFIFO -> DSIM0 -> D-PHY -> panel (command mode)
```

| Block | Address | Notes |
|---|---|---|
| CMU_DPU | 0x19000000 | DPU clocks; SysMMU gates `GOUT_BLK_DPU_UID_SYSMMU_DPUD{0,1,2}_IPCLKPORT_CLK_S{1,2}` at 0x2050-0x2064, their Q-channels at 0x306c-0x3080 |
| IDMA channel 0 | 0x19091000 | the Samsung `dpp@0x19091000` node lists it first (`dma_regs`); shadow at +0x800 |
| DPU DMA common | 0x19090000 | |
| DPP0 | 0x19041000 | |
| DECON0 | 0x19050000 | windows at 0x1000 + 0x30 * n |
| DSIM0 | 0x190c0000 | D-PHY at 0x190e0000 (PLL at 0x190e0100) |
| SysMMU DPUD0/1/2 | 0x19100000 / 0x19110000 / 0x19120000 | `REG_MMU_CTRL` 0x0 (`0x5` enable, `0` disable), version at 0x34; secure registers at 0x19130000+ |

Panel: DSI command mode (`psr_mode = 2`), DECON hardware trigger from the panel TE
(`trig_mode = 0`), DSC with two slices (OUTFIFO 240 wide per slice, DSIM line width 480 for
1440 pixels), 1440x3200. The panel keeps its own frame memory: with nothing sent it keeps
showing the last frame.

## Who owns what in the 4.19 driver

- **DSIM owns power, clocks and the SysMMU.** `dsim_drv.c` activates the IOVMM on the DSIM device
  (`iovmm_activate`, fault handler `dpu_sysmmu_fault_handler`), and its runtime PM callbacks turn
  the DPU SysMMUs on and off (`exynos_sysmmu_control`, with `CONFIG_EXYNOS_DIRECT_PD_CTRL`) and
  the `aclk` clock. A normal DPP is not an output device and never does this itself (`dpp_drv.c`:
  "If dpp becomes output device of DECON, it is responsible for clock, sysmmu and power domain").
- **Buffers are IOVA.** `decon_core.c` maps every layer with `ion_iovmm_map` on the DSIM-side
  IOMMU; the loader's last frame sat at IOVA 0x10000000 (IDMA `IN_BASE_ADDR_Y8`).
- **The SysMMU driver** (`drivers/iommu/exynos-iommu.c`): `hold-rpm-on-boot` keeps the SysMMU
  runtime-active from probe until the first master enables it (the bootloader splash scans out
  with the SysMMU untouched); `__sysmmu_enable` writes the page table base and `CTRL_ENABLE`;
  disable writes `CTRL_DISABLE` (bypass).

## Per frame (`decon_update_regs`, `__decon_update_regs`)

1. `decon_exit_hiber` (see below) if the DECON is hibernating.
2. Wait for the acquire fences of every layer.
3. `__decon_update_regs`:
   - `decon_reg_wait_update_done_and_mask`: the previous shadow update must be done.
   - `decon_reg_chmap_validate`, `dpu_set_mres_config`, `dpu_set_win_update_config` (partial
     update: also changes the DSIM size and sends the panel its column/page window),
     `dpu_set_freq_hop`.
   - `decon_set_dpp_config`: each DPP gets `dpp_set_config` (first use: `dpp_reg_init`; then
     `dpp_reg_configure_params`: CSC, scale, coordinates, base address, format, deadlock timer).
     There is no DMA "start" bit; the DMA runs when the DECON window that uses its channel starts.
   - `decon_reg_set_window_control` for every window (blend function, position, start time,
     colour map, channel, enable in `DATA_PATH_CONTROL_0`).
   - `decon_reg_all_win_shadow_update_req` (0x3f), then `decon_reg_start`: `GLOBAL_CONTROL`
     DECON_EN | DECON_EN_F, global shadow update, wait for RUN, unmask the TE trigger.
4. Wait for the frame (vsync/frame-done interrupt), `decon_reg_wait_update_done_timeout`, then
   **mask the TE trigger again** (`decon_reg_set_trigger(DISABLE)`): in command mode one frame is
   sent per update, not continuously.
5. `decon_dpp_stop`: the DPPs of the frame are stopped after it.

With no window, the driver unmasks the trigger, disables every window, requests the shadow update
and the global update, waits for vsync and masks the trigger again.

## Hibernation (`decon_dsi.c`)

- **Enter** (`decon_enter_hiber`, idle after a few frames): interrupts off,
  `decon_reg_stop(..., rst = true)` (the DECON is **reset**), `decon_dpp_stop`, BTS bandwidth
  released, DSIM to `DECON_STATE_HIBER` = `dsim_enter_ulps`: `dsim_reg_stop_and_enter_ulps`,
  D-PHY power off, `dpu_power_off` (runtime PM put: SysMMU and clocks off).
- **Exit** (`decon_exit_hiber`, on the next frame): DSIM `dsim_exit_ulps`: `dpu_power_on`, D-PHY on
  (isolation release), **`dsim_reg_init`**, `dsim_reg_exit_ulps_and_start`; then
  **`decon_reg_init`** (full DECON set-up, DSC included), DQE restore, partial-size restore,
  interrupts on.
- So a full DECON + DSIM re-initialisation after a reset is the normal path, many times a second.
  The ShitBootloader-kept configuration (HyOS990 lineage patch 0029) was only a shortcut.

## What the HyAndSSM 6.18 attempts showed (17/12/2026)

- With the configuration kept by the loader, the DECON starts (RUN), the TE arrives, one frame
  starts and never completes; the OUTFIFO stays empty: no pixel reaches the DECON. Without a
  window (blender background only) no frame starts at all.
- IDMA bus/QoS registers and the DECON output/DSC/data-path registers match the working 4.19
  values; the DSIM PLL is on and locked.
- The display SysMMU registers read 0 in 6.18, the version register included; on the running
  4.19 a read of the same SysMMU raised a synchronous external abort (the phone rebooted), while
  the DECON, IDMA, DPP and DSIM reads worked. Either the SysMMU clock is off or its registers are
  not reachable from the normal world.

## Leading hypothesis

The IDMA reads go through a DPU SysMMU that is clock-gated, or still enabled with the 4.19 page
table the kexec overwrote, so the first fetch stalls. 6.18 has no driver for these SysMMUs and no
owner for the DPU power domain and `aclk`.

## What the 6.18 display needs (plan)

1. **Power and clocks**: hold the DPU power domain and the DSIM `aclk` (CMU_DPU) on; make sure
   the SysMMU gates/Q-channels (CMU_DPU 0x2050-0x2064, 0x306c-0x3080) let it run.
2. **SysMMU**: either bypass (`REG_MMU_CTRL` = 0 on the three DPU SysMMUs, if the normal world may
   write it) or a real page table (6.18 has an Exynos SysMMU driver only for older SoCs; v8 would
   be new work). First check: read CMU_DPU and the SysMMU state on the working 4.19 between and
   during frames.
3. **DSIM**: `dsim_reg_init` + `dsim_reg_exit_ulps_and_start` from the Samsung CAL
   (`cal_9830/dsim_reg.c`) with the panel timing of the Samsung device tree.
4. **DECON**: `decon_reg_init` (`cal_9830/decon_reg.c`: SRAM share, operation mode, blender and
   scaled size, `decon_reg_configure_lcd` with DSC, interface), then per frame the sequence above:
   window, shadow updates, start, unmask, wait frame done, mask.
5. **DPP/IDMA**: `dpp_reg_init` + `dpp_reg_configure_params` for one ARGB plane.
6. Later: BTS bandwidth votes, DQE (colour), panel commands (brightness, AOD), partial update.

Values on the working 4.19 (screen on): `docs/data/cmudpu-419-y2slte-20261218.txt`. All DPU gates on (CG_VAL=1),
all DPU Q-channels disabled with CLOCK_REQ=1, the DPU bus USER mux on the CMU_TOP clock (MUX_SEL=1).

The 6.18 kernel after its scan-out attempt reads the same 65 values (`docs/data/cmudpu-618-y2slte-20261218.txt`):
clocks and SysMMU clocking are not the problem; the DECON -> DSC -> DSIM -> panel configuration is.

Learned on 18/12/2026: CMU_DPU is inside the DPU power domain (PMU 0x15860000 + 0x1e84 bit 0 = on);
reading it with the domain off, or reading an unlisted offset, ends in an ITMON SLVERR and a hard
lockup. Only the registers `cmucal-sfr.c` lists for `CMU_DPU` (gates 0x2000-0x2064, Q-channels 0x3000-0x3080,
0x600/0x604, 0x800, 0x1800) are safe to read.

Open questions for the device: CMU_DPU gate and Q-channel values on the working 4.19, whether the
normal world can write the SysMMU `REG_MMU_CTRL`, and whether the S-Boot splash already runs with
the SysMMU in bypass (`hold-rpm-on-boot`).
