# Newer kernel for the Exynos 990: feasibility study (read-only)

Started 14/12/2026 at the owner's request: could the S20+ move from the LineageOS 4.19 kernel to a
newer one (the android17-6.18 GKI line or later) by taking drivers from kernels of chips close to
the Exynos 990? Nothing here was built or flashed. Sources fetched for reading only into
`out/analysis/kernel-study-20261214/` (sparse or tree-only clones).

## State of newer kernels on related chips (14/12/2026)

| Tree | Kernel | Relevance |
|---|---|---|
| Upstream Linux | 7.x | Exynos 990 platform, clocks and S20/Note20 device trees; no y2s/y2slte board seen |
| omnipha/linux-samsung-s20-note20-exynos990 | 7.3.8 | Note20 Ultra measured (UFS, simpledrm display, touch, Wi-Fi, BT, USB gadget, Panfrost G77); no modem, audio, camera capture; Debian, not Android |
| Bentlybro/z3s-mainline-linux | 6.12 | S20 Ultra: also cpufreq on 8 cores, charging; modem, cameras, fingerprint not done |
| Redminote11tech/exynos9820-mainline-android | 7.2-rc2 | Exynos 9820 (S10+) booting Android 16: encrypted /data with TEEGRIS tzdev, fingerprint through TEEGRIS, ABOX audio, MFC v13, DECON KMS, Panfrost/PanVK; RIL and camera TODO |
| derekross/linux-omarchy-mobile | 7.3-rc6 | carries Google's cpif (gs201, S5100-family PCIe modem) on 7.3 |
| gs101-mainline/linux | 6.18, 7.0, 7.2 branches | no cpif in any branch (the gs101 cpif port is not published) |

No Android kernel newer than 4.19 exists for the Exynos 990 itself.

## TEEGRIS (tzdev)

- 990 (our LineageOS 4.19): `drivers/misc/tzdev`, 75 files, ~14.4k lines, driver code 3.0.0
  (`TZDEV_DRIVER_CODE`), `CONFIG_TEEGRIS_VERSION=4`; its `core/sysdep.h` covers kernels up to 4.13
  only. The version check SMC is defined but not called.
- 9820 on 7.2: `drivers/misc/tzdev`, 67 files, ~11.6k lines, the same driver code 3.0.0 (older
  layout, no `TEEGRIS_VERSION` option), `sysdep.c` updated for 6.5+ (`get_user_pages_remote`).
  It calls `tzdev_smc_check_version()` and, like Samsung's own code, treats `-ENOSYS`/`-EINVAL`
  ("version is not compatible. Not critical, continue") as non-fatal.
- On our CIP 4.19.325 kernel the same check aborted tzdev (docs/kernel-cip.md, item 9): TEEGRIS
  answers that it does not know the Linux version, and only drivers that stop there fail.
- Exynos 2200 uses TEEGRIS 5.0.0 (ANSSI-CC-2023-71 security target), so tzdev from newer Samsung
  chips is not a drop-in for the 990's TEEGRIS 4.
- Conclusion: feasible. Port the 990's own tzdev (TEEGRIS 4 protocol) to the new kernel APIs, using
  the 9820 7.2 `sysdep` changes as the guide, and keep the version check non-fatal.

## Modem (cpif, Exynos Modem 5123 over PCIe)

- 990: `drivers/soc/samsung/cpif`, 58 files, ~25.5k lines, `CPIF-20210901R1`, `SEC_MODEM_S5100`,
  `LINK_DEVICE_PCIE`, firmware boot over SPI (`BOOT_DEVICE_SPI`), `CP_PKTPROC_V2`.
- gs201 on 7.3-rc6: `drivers/soc/google/cpif`, 58 files, ~23.2k lines, `CPIF-20220408R1`, with
  `modem_ctrl_s5100.c` and `s51xx_pcie.c` (the same external-modem control) plus a 7.x
  compatibility layer (`cpif-compat.h`, `pcie-gs201-compat.c`).
- Only in the 990 driver: `boot_device_spi.c`, `cp_btl.c`, `mcu_ipc.c`, `link_ctrlmsg_iosm.c`,
  `link_device_memory_sbd.c`, `link_rx_zerocopy.c`, `mbim_io_device.c`, `modem_ctrl_s5000ap.c`,
  clat/tethering/qos/argos helpers.
- ioctls (the interface of the vendor's `cbd`/`rild`): 24 in the 990 driver, 28 in gs201's,
  19 identical. Only in the 990: `IOCTL_GET_BTL_SIZE`, `IOCTL_SET_INTERNET_PDN_CID`,
  `IOCTL_SET_MULTIPLE_PDN_INFO`, `IOCTL_SET/GET_IP_PACKET_FILTERS`. Numbers 0x59 and 0x60 mean
  different calls in the two drivers: a port must keep the 990's table, the one the Samsung RIL in
  the vendor uses.
- The PCIe host itself already works on mainline Exynos 990 trees (BCM4375 Wi-Fi over PCIe on the
  S20 Ultra and Note20 Ultra), which the modem's PCIe channel would build on.
- Conclusion: feasible. Start from the gs201 7.3 cpif (S5100 control and the 7.x compat layer),
  add back the 990-only pieces (SPI boot, BTL, the RIL ioctls) from our 4.19 tree.

## GPU (Mali-G77)

- 990 today: kbase Valhall r38p1 (`drivers/gpu/arm/bv_r38p1`, ~148k lines, Arm, built-in) and the
  vendor's `libGLES_mali.so` r38p1-01bet0: a matched pair. The vendor's gralloc and our AIDL
  graphics shim allocate through ION, which no longer exists after 5.10 (dma-heap replaced it).
- Path A, keep the Arm driver: port kbase r38p1 to the new kernel, or move both kbase and the
  userspace blob to a newer Valhall JM release (the Pixel 6's G78 one is the closest). Keeps the
  Exynos gralloc/HWC buffer formats our camera (MIVI adapter) and Wi-Fi Display rely on, but every
  ION user (gralloc, camera, MFC, WFD) needs a dma-heap path.
- Path B, open drivers (what the 9820 does): Panfrost in the kernel (accepts Valhall JM through
  `arm,mali-valhall-jm`; G77 works on the S20 Ultra and Note20 Ultra mainline trees with a Mesa
  G77 model entry), Mesa (GLES 3.1, PanVK Vulkan 1.3 on the 9820's G76), minigbm, drm_hwcomposer.
  Replaces the Samsung graphics HALs; the camera adapter and WFD would need the new buffer stack.

## Display

- 990 today: Samsung DPU 3.0 fbdev driver (`drivers/video/fbdev/exynos/dpu30`, ~69k lines) plus
  the panel drivers (`panel/`, ~694k lines with tables; the S20+ panel is `s6e3hab`), driven by the
  Exynos HWC3 composer: several hardware layers, 120 Hz modes, mDNIe, HDR.
- 9820 on 7.2: `drivers/gpu/drm/tiny/exynos9820-decon-kms.c` (~1.1k lines, GPL-2.0, adapted from
  pulpoff/linux-beyond0lte), a "handover" driver: it keeps the DECON0 + IDMA + DSIM0 pipeline
  S-Boot leaves running in command mode and only flips buffers, one plane, RGB formats, 60 Hz with
  hardware TE vblank. No overlay planes, no mode switch, no panel bring-up from scratch.
- For the S20+: a handover driver is the fast way to a picture (the S20 Ultra and Note20 Ultra
  trees use a simpler framebuffer handover), but 120 Hz, HDR and hardware composition need a real
  DPU driver: port dpu30 to DRM, or start from a Samsung DRM DPU driver of a later Exynos (not yet
  checked which Exynos generation moved to DRM and how close its DPU is to the 990's).

### Samsung DPU as a DRM driver on 6.18 (16/12/2026)

- Google's `kernel/google-modules/display` has an `android17-6.18-gs101` branch (699a59e, 30/10/2025):
  Samsung's DPU (DECON, DPP, DSIM, DQE, writeback, BTS, hibernation, partial update, recovery) as a
  DRM/KMS driver (`samsung/exynos_drm_*.c`) plus a Samsung panel framework (`samsung/panel`,
  S6E3HC2/HC3/HC4, S6E3FC3/FC5 panels). The register layer (CAL) exists for three SoCs: `cal_9820`
  (Exynos 9820), `cal_9845` (gs101) and `cal_9855` (gs201).
- The 990 (9830) DPU registers against those CAL headers (name and value of each `#define`):

  | Block | 990 defines | Same as 9820 | Same as gs101 (9845) |
  |---|---|---|---|
  | DECON | 281 | 258 (92%) | 56 |
  | DSIM | 331 | 266 (80%) | 180 |
  | DPP | 565 | 368 (65%) | 134 |

  So the 990 DPU is a small step from the 9820 one. Path: the Google DRM driver with a new
  `cal_9830` written from our `dpu30/cal_9830` (already in our tree, in the same CAL style).
- Caveats: the current `Kbuild` builds only `cal_9845`/`cal_9855` (the `cal_9820` files are left
  over, not wired); `Kconfig` still depends on `ION`; the driver uses Google's platform headers
  (`soc/google/{bts,cal-if,exynos_pm_qos,exynos-devfreq,exynos-itmon,debug-snapshot}.h`), which come
  from the gs101 platform drivers below.
- Userspace: the vendor's HWC (`libexynosdisplay.so`, Samsung/Google `libhwc2.1`) already contains
  the DRM backend (`ExynosDeviceDrmInterface`, `ExynosDisplayDrmInterface`, `libdrmresource.so`,
  `/dev/dri/card0`) next to the fbdev one it uses today. If, as in `libhwc2.1`, it picks the backend
  by the presence of the DRM device, the DRM path needs no new HWC (to be confirmed). The S20+ panel
  (S6E3HAB) has to be written for the Samsung panel framework from our `dpu30/panels` driver.
- This replaces the earlier open question "which later Exynos moved its DPU to DRM": the Tensor
  generation did, and its code is on 6.18.

## The Pixel 6 (gs101) port to android17-6.18 (16/12/2026)

Google published `android17-6.18-gs101` branches in 21 `kernel/google-modules/*` repositories
(display, gpu, raviole-device, wlan/bcmdhd/bcm4389, touch/sec_touch, amplifiers, bms, nfc,
bluetooth/broadcom, power/*, aoc, lwis, trusty, ...). `raviole-device` holds the SoC platform drivers,
most of them Samsung's Exynos drivers adapted to 6.18: `cal-if` (cmucal/pmucal, 58.9k lines, same
structure as ours), `acpm`, `exynos-pd`, `exynos-pmu-if`, `exynos-cpupm`, `exynos-cpuhp`,
`exynos-dm`, `exynos_pm_qos`, `ect_parser`, `bts`, devfreq, the Samsung IOMMU, dma-buf heaps, UFS,
PCIe (`pcie-exynos-rc`), TMU over ACPM, `cpif`, MFC, SMFC (JPEG), G2D, `bbdpl` (Broadcom GNSS),
serial, SPI, I2C, USB. Full per-block mapping in `docs/driver-inventory.md`. This is the main base
found so far for the port: most of the "port Samsung's driver to the new kernel" work was already done
by Google for a sibling SoC.

Points checked against the 990:
- **GPU:** the 6.18 kbase is r51p0/r52p0 and still has the tTRx (Mali-G77) hardware tables. Our
  vendor blob `libGLES_mali.so` is r38p1 (JM user-kernel API 11.35); the 6.18 kbase offers JM 11.49
  and its handshake answers with the lower minor, so the old blob should be accepted (Arm keeps the
  JM API backward compatible within a major; not tested).
- **MFC:** gs101 is MFC v14.2 (`ip_ver 0x14020000/0x14020100`), the 990 v14.0.1, both with the
  `samsung,exynos-mfc` compatible.
- **Modem:** gs101's `cpif` on 6.18 is CPIF-20220408R1, the same version as derekross's 7.3 copy; 29
  of our C files exist there by name; only ours: `cpif_clat_info.c`, `cpif_tethering_info.c`,
  `mbim_io_device.c`. The 990 ioctl table still has to be kept.
- **Wi-Fi:** Google's DHD (101.x) on 6.18 is the same Broadcom driver family; its headers list the
  BCM4375 chip ID.
- **Touch:** `touch/sec_touch` is Samsung's `sec_ts`, the driver family of our Y761 touch.
- **Amplifiers:** `cs40l25` (our vibrator) and `cs35l41` (our speaker amplifier) are on 6.18.
- Not covered by gs101 (other hardware there): ABOX audio (gs101 uses the AoC), the Pablo camera ISP
  (gs101 uses LWIS), the sensor hub, the S2MPS19/22 PMICs, the MAX77705 charger (upstream has it),
  NFC (Samsung sec-nfc), the QBT2000 fingerprint, the NPU/DSP.

## Samsung's own Exynos drivers on Linux 6.12 (Galaxy A57, 16/12/2026)

The Android-Dumps project on GitLab (https://gitlab.com/Android-Dumps/samsung, pointed out by the
owner) has extracted stock firmware of many Galaxy devices, including the Exynos 990 ones (`y2s`
G986BXXSDEVB1 Android 12, `x1s`, `z3s`, `c1s`, `c2s`, `r8s`) and newer Exynos devices. The `a57x` dump
(Galaxy A57, SM-A576B, Exynos 1580 `s5e8865`, Android 16, A576BXXS4AZG5) has kernel **6.12.38** with
its `ikconfig`, `kallsyms`, `vendor_dlkm` (90 modules loaded) and `vendor_boot`. The vendor ramdisk of
`vendor_boot.img` (header v4, three concatenated cpio archives after LZ4; the third one) holds 222
more modules. Together they show that Samsung kept its own driver families on a 6.12 GKI kernel, as
loadable modules:

| Area | Modules on 6.12 (a57x) | 990 counterpart on 4.19 |
|---|---|---|
| Display | `exynos_drmdpu.ko` (Samsung DPU as DRM), `mcd-panel.ko` + `mcd-panel-samsung-drv-mod.ko` + per-panel modules, `usdm-panel-*`, `phy-exynos-mipi-dsim.ko` | `dpu30` fbdev + `panels` (MCD) |
| Audio | `snd-soc-samsung-abox.ko`, `-abox-gic`, `-slif`, `snd-soc-samsung-vts.ko`, `-vts-mailbox`, `exynos-usb-audio-offloading.ko` | `sound/soc/samsung/abox`, `vts` |
| Camera | `pablo-core`, `pablo-libs`, `pablo-icpu`, `pablo-hws`, `pablo-gdc`, `pablo-votf`, `pablo-smc`, `pablo-init`, `pablo-cis-*`, `pablo-actuator-ak737x` (same actuator as the S20+), `pablo-flash-*`, `is-vendor-interface` | Pablo v8.1.0 (`camera`, `camera-pp`) |
| Codec, JPEG, scaler | `exynos_mfc.ko`, `smfc.ko`, `scaler.ko` | `mfc`, `smfc`, `scaler` |
| TEE | `tzdev.ko`, `tuihw.ko` | `drivers/misc/tzdev` |
| Modem, GNSS | `cpif.ko`, `cpif_page.ko`, `cpif_cma_mem.ko`, `shm_ipc.ko`, `mcu_ipc.ko`, `gnssif.ko`, `gnss_mbox.ko` | `cpif` (the A57 modem is integrated) |
| Platform | `cmupmucal.ko`, `exynos-pmu-if`, `exynos-pd`, `exynos-pm`, `ect_parser`, `exynos_devfreq`, `exynos-pm-qos`, `exynosbts`, `exynos-cpufreq`, `exynos-cpupm`, `exynos-cpuhp`, `ems.ko`, `exynos_thermal_v2`, `samsung_iommu_v9`, `samsung_dma_heap`, `ufs-exynos-core`, `exynos-usi_v2`, `exynos-itmon`, `dss` (debug-snapshot), `exynos-esca` (the ACPM successor) | `drivers/soc/samsung`, `cal-if`, `kernel/sched/ems`, ... |
| PMIC | `s2p_mfd`, `main_pmic_mfd`, `sub_pmic_mfd`, `s2p_regulator`, `s2mpb03_regulator`, `s2dos05_regulator`, `s2p_rtc`, `s2p_key`, `s2p_adc` | S2MPS19/22, S2MPB02/03, S2DOS05 |
| Battery, USB-C | `sec-battery.ko`, `sec-direct-charger.ko`, `sec-pd.ko`, `sb-core.ko`, `muic_platform`, `pdic_notifier_module`, `usb_notify_layer`, `usb_typec_manager`, `vbus_notifier` | `battery_v2`, `muic`, `ccic`, `usb_notify` |
| Sensors, input | `shub.ko`, `sensors_core.ko`, `contexthub.ko`, `input_booster_lkm.ko`, `sec_input_notifier`, `hall_ic` | `sensorhub/brcm` (SSP), `input_booster` |
| Samsung layer | `sec_class`, `sec_debug*` (20 modules), `sec_reboot`, `sec_bootstat`, `abc`, `nfc_slsi_sec`, `fingerprint_module` | the same names on 4.19 |
| GPU | `sgpu.ko` (AMD Xclipse, not useful for the Mali-G77) | Mali kbase |

What this means: the blocks gs101 does not cover (Pablo, ABOX/VTS, the Samsung panel framework, the
Samsung battery and USB-C layer, the PMICs, tzdev, the sensor hub layer, the `sec_*` interfaces One UI
reads) all exist as Samsung code on 6.12. Their source is in the A57's kernel package
(SM-A576B, `Kernel.tar.gz` of the A576BXXS4AZG5 or later release) on opensource.samsung.com, which
needs a manual download by the owner. 6.12 to 6.18 is a small API step. The dumps contain binaries
only (`.ko` files, `kallsyms`), used here just to list module names and device tree aliases; nothing
from them goes into this repository.

### The SM-A576B kernel source (16/12/2026)

The owner downloaded Samsung's package (`SM-A576B_16_Opensource.zip`, Kernel.tar.gz of 355 MB, plus
six incremental packages up to A576BXXS6AZI3), extracted in HyOS990's `out/kernel/samsung-a57x-src`
(2.9 GB). Layout: `kernel-6.12/` (Samsung's copy of the 6.12 common kernel), `exynos/soc-series/common/`
(Samsung's Exynos drivers shared by several SoCs: `drivers/{dpu,mfc,scaler,smfc,soc/samsung/exynos/cpif,...}`,
`sound/soc/samsung/exynos/{abox,vts}`, `kernel/sched/ems`), `exynos/device/erd/erd8865/` (device:
battery, sensor hub, MUIC, NFC, fingerprint, touch, panels, tzdev, Knox), `exynos/external-modules/`
(`camera` = Pablo, `sec_input`, `sec_ts`, `sgpu`). Built with Bazel (Kleaf) as GKI modules.

How much of our 990 code is still present in it (same method as for gs101; per file in HyOS990's
`out/analysis/kernel-study-20261214/inventory/a57x-diff.txt`):

| Block | 990 lines | Unchanged in the A57 6.12 copy | Note |
|---|---|---|---|
| Samsung panel framework (MCD: `copr`, `dimming`, `dpui`, `mdnie`, `mafpc`, `aod`, `panel_bl`...) | 29,094 (top level) | 70% | A57: `drivers/gpu/drm/samsung/panel`, already on DRM |
| ABOX | 33,306 | 69% | the full ABOX driver, not a DMA-only one |
| Scaler (MSCL) | 7,790 | 68% | |
| tzdev | 14,399 | 64% | TEEGRIS driver on 6.12 |
| cpif | 25,476 | 50% | gs101's 6.18 copy is closer (65%) |
| MFC | 33,362 | 35% | gs101's is closer (50%) |
| Pablo camera | 835,516 (with headers and sensor tables) | 26% | see below |
| VTS | 9,928 | 25% | |
| Battery (`battery_v2` vs `battery`) | 62,981 | 18% | rewritten |
| NFC, MUIC, EMS | 35.7k, 4.2k, 11.1k | 11-12% | rewritten |
| Sensor hub | 197,295 | ~0% | different architecture (no SSP) |

- **Camera (Pablo):** the A57 tree is one multi-generation Pablo (Kconfig `PABLO_V8_1_0` up to
  `PABLO_V14_20_0`) and still has the build rules of **v8.1.0, the 990's version** (`is-hw-3aa`,
  `is-hw-api-vra`, `is-hw-mcscaler-v3`, CSI v8.1, MCSC SFR v8.1), plus the drivers of every S20+
  sensor (`is-cis-2la/2ld/3j1/gw2/imx516/imx518`) and the AK737X actuator. 33 of the 47 hardware API,
  CSI, interface and include files of our 4.19 driver exist there by name; most of the 14 others
  were renamed (`is-helper-i2c` to `is-helper-ixc`, `is-vender` to `is-vendor`, `is-binary` to
  `pablo-binary`). Missing for real: the SoC configuration directory (`include/v8_1_0`, which the
  tree keeps only from v10 on) and the old MC-Scaler v5/v8 and PDP v1 APIs. So the 6.12 Pablo is the
  base for the 990 camera on the new kernel, with the 990 SoC configuration brought back from 4.19.
- **Display:** Samsung's DRM DPU here supports eight Exynos SoCs (`SOC_S5E9955/9945/8845/8855/9965/
  8865/8535/8365`) with CAL variants `cal_rc/sl/tl/tr/ts`. Their registers are further from the 990
  than Google's `cal_9820`: DECON 125 of 281 equal (Google 258), DPP ~128 of 565 (Google 368), DSIM
  265 of 331 (Google 266). Plan for display: register layer from Google's `cal_9820`, the DRM driver
  from Google (`android17-6.18-gs101`, same Samsung codebase), the panel framework and the S20+ panel
  from Samsung's 6.12 MCD panel code.
- **Audio, TEE:** ABOX (69%) and tzdev (64%) from this tree.
- Everything here is GPL-2.0 Samsung kernel code (Samsung Open Source Release Center); credits below.

### The stock S20+ device tree

The y2s dump carries the stock boot and DTBO images already decompiled (`bootdts/`, `dtbodts/`;
G986BXXSDEVB1, Android 12): the SoC tree is 17.5k lines, the board overlay `Y2S_EUR_OPEN_21` 12k
lines. Their 253 distinct `compatible` strings (the full list, with matches, in
`docs/data/stock-compatibles-y2s.txt`) were matched by exact string with the C sources of the 7.3
tree (28 match), the gs101 6.18 modules (41) and the aliases of the 222 a57x `vendor_boot` modules
(46); 87 match at least one. That is a lower bound: many names changed between generations (the
990's `samsung,exynos9-decon` is `samsung,exynos-decon` in gs101), the a57x `vendor_dlkm` modules
(Pablo...) were not scanned for aliases, and part of the list are reserved-memory and debug nodes,
not drivers.

## Upstream Exynos 990 in 7.3 (16/12/2026)

`exynos990.dtsi` in the 7.3 tree describes only the core: CPUs (A55, A76, Mongoose M5), GIC, arch
timer, MCT, pinctrl, five CMUs (top, peric0, peric1, peris, hsi0), chipid, PMU, watchdogs, the USB DRD
PHY and DWC3, and a simple-framebuffer. No UFS, PCIe, PMIC, ACPM, other CMUs or multimedia. Device
trees exist for `x1s` and `x1slte` (Galaxy S20), `c1s` (Note20) and `r8s` (S20 FE), not for the S20+
(y2s/y2slte). Upstream also has drivers for some S20+ chips: MAX77705 (MFD, charger, extcon, hwmon),
S2DOS05 regulator, CS35L41, S6SY761 touch (basic), and the 7.3 tree carries a CS40L25 vibrator.

## Audio (seen in passing)

- 9820 on 7.2: `sound/soc/samsung/exynos9820-abox.c` (~2.8k lines, GPL-2.0), "firmware-less
  RDMA/WDMA/UAIF" (ABOX DMA only, without the ABOX DSP firmware) with its own audio HAL
  (`android/audio_hw_exynos9820.c`). The 990's audio HAL in the vendor expects the full ABOX
  driver, so the same trade applies: simpler open stack or a port of the Samsung driver.

## What the 9820 shows overall

The 9820 reached Android 16 on 7.2 by replacing the Samsung HALs with small open ones (Mesa,
drm_hwcomposer, minigbm, its own audio, V4L2 OMX for the MFC, sensors, vibrator, Bluetooth) over
simplified kernel drivers. For HyOS990 that trade costs what the vendor HALs give today (Exynos
HWC, 120 Hz, the camera HAL3 the MIVI adapter runs on, ION buffers for WFD). The deciding question
for the next step: keep the Samsung vendor (port its kernel drivers and add dma-heap paths) or
move to an open graphics/audio stack like the 9820.

## Video codec (MFC)

- 990 today: Samsung's own MFC driver (`drivers/media/platform/exynos/mfc`, 62 files, ~33.4k
  lines, V4L2 with Samsung extensions), firmware `/vendor/firmware/mfc_fw.bin` (697 KB, reported
  as "MFC v14000100"), decoder `/dev/video6`, encoder `/dev/video7`. The device tree gives
  `ip_ver = <0x14000100>` (MFC v14.0.1) and the features the driver turns on: RGB input to the
  encoder (`support_rgb`, used by our Wi-Fi Display encoder), 10-bit, 4:2:2, Samsung's SBWC
  compressed format (camera buffers), HDR static info and color aspects for the encoder. Users
  today: the Exynos OMX libraries we build from LineageOS (`scripts/omx_build.sh`) and the
  Wi-Fi Display service, both on the Samsung driver's controls.
- 9820 on 7.2: upstream `s5p-mfc` (32 files, ~14.2k lines) extended with MFC v13
  (`IS_MFCV13`, compatible `samsung,exynos9820-mfc`, version register at 0xF028 like our driver's
  `MFC_VERSION`, a few v13 register fields), with its own OMX IL core
  (`android/exynos_v4l2_omx.cpp`, ~1.6k lines) exposing decoders only (AVC, HEVC, VP8, VP9) as a
  drop-in for `libExynosOMX_Core.so`. No encoder.
- Path A, port Samsung's MFC driver: keeps every user as it is (OMX, Codec2 if re-enabled, the
  Wi-Fi Display RGB encoder, SBWC, 10-bit, HDR); the work is the kernel API drift since 4.19
  (vb2/V4L2, dma-buf, the Exynos IOMMU/IOVMM and ION buffer paths).
- Path B, extend upstream `s5p-mfc` to v14 the way the 9820 did for v13: smaller kernel work and
  a maintained base, but no RGB input, SBWC, 10-bit encode or HDR metadata; the OMX/Codec2 layer
  would need a V4L2 stateful HAL (the 9820's is decode-only) and the Wi-Fi Display encoder an
  RGB to NV12 step (G2D or GPU) before the MFC.
- Firmware is the same file on both paths.

## Decisions (14/12/2026, owner)

- Target: Linux **6.18**, based on Google's Android Common Kernel `android17-6.18`. HyperOS 4's
  framework matrices list 6.18 for its newest level (202604; 202504 lists 6.12, 202404 6.6, level
  8 5.15/6.1, level 7 5.10/5.15), it is supported until 2030, and the community 7.x code (tzdev,
  cpif, the Exynos 990 platform) moves back to 6.18 with small changes. GKI ABI compliance is not
  needed (everything built in, as today).
- The kernel is shared: HyOS990 **and** ShitStockModOrSomething (the owner's UN1CA-based One UI
  port: One UI 8/9 system from newer Galaxys over the stock S20+ vendor, SDK 30, today on the
  ExtremeKRNL 4.19). It should live in its own repository used by both projects, each adding only
  its own patches on top (like the ShitBootloader).
- Strategy: port Samsung's drivers, keeping the interfaces the stock vendor uses (DPU, ABOX, MFC
  with its extensions, Mali r38p1 matched to the vendor, tzdev for TEEGRIS 4, cpif with the 990's
  ioctl table, camera). The 9820's open model (simplified drivers and new HALs) is out: One UI's
  stock vendor talks to those Samsung sysfs nodes and ioctls directly, and the same path keeps
  HyOS990's MIVI camera, 120 Hz and Wi-Fi Display.
- Extra study block: the Samsung kernel interfaces One UI and the stock vendor use beyond HyOS990
  (`/sys/class/sec` nodes, freecess, performance and memory drivers, sec_debug...), read from the
  S20+ stock vendor binaries. Knox protections (DEFEX, PROCA, FIVE) are already off in both
  projects' kernels.

## Idea for One UI: a vendor close to the new kernel (owner, 14/12/2026)

For ShitStockModOrSomething, port a vendor from a newer Samsung Exynos device whose kernel is close
to 6.18, and patch only the services that depend on the SoC (video codecs, display composer,
camera, audio, modem, GPU). That trades porting old Samsung drivers forward for adapting newer HALs
back to the 990 hardware. Points to check before choosing a donor:
- GPU: Exynos 2200, 2400, 1480 and 2500 use AMD Xclipse GPUs; their graphics blobs do not run on
  the Mali-G77. Donors with Mali Valhall are the Exynos 2100 (G78, kernel 5.4) and the
  Exynos 1380/1330 (G68, kernel 5.15), so the Mali userspace would likely stay the 990's own.
- Hardware generations differ in every SoC block (DPU, MFC, ABOX, camera ISP), so each of those
  HALs needs either the donor's driver ported to the 990 hardware or the 990's HAL kept.
- Modem: newer Exynos chips integrate the modem; the 990 uses the external 5123 over PCIe, so the
  RIL side stays the 990's.
- TEEGRIS: newer devices run TEEGRIS 5 or later; their trustlets and keymaster do not match the
  990's TEEGRIS 4.
Not studied further yet.

## Next blocks to study

Updated 16/12/2026 (the DPU question is answered above):
- Done 16/12/2026: the SM-A576B kernel package (owner) read against ours (section above).
- Next, when porting starts: the first boot of `exynos990-6.18` (platform from gs101 + upstream, UFS,
  console, ramoops through the ShitBootloader kexec), then the blocks in the order of the inventory.
- Done 16/12/2026: the HWC backend choice (by `/dev/dri/card0`, `docs/vendor-interfaces.md`), the
  file-by-file comparison with the gs101 6.18 copies (`docs/driver-inventory.md`), the stock device
  tree compatibles (above), the stock vendor scan (`docs/vendor-interfaces.md`).

## Credits

Everything this study reads, quotes or may reuse keeps its authorship, origin and license. If the
port goes ahead, each reused file keeps its original copyright header, and the commit, the
module README and this table name where it came from (rule of the project: third-party code,
patches and protocols are always credited).

| Work | Author(s) | Origin | License |
|---|---|---|---|
| tzdev (TEEGRIS driver), 990 and 9820 copies | Samsung Electronics Co., Ltd. | LineageOS `android_kernel_samsung_universal9830` (990); Redminote11tech/exynos9820-mainline-android (9820) | GPL-2.0 (file headers) |
| tzdev port to Linux 7.2 (`sysdep.c` changes) | Redminote11tech | https://github.com/Redminote11tech/exynos9820-mainline-android | GPL-2.0 (kernel tree; `COPYING`/`LICENSES` not opened) |
| Exynos 9820 mainline Android work the above builds on | chiffathefox, tannerbruhn, omnipha, pulpoff (as credited in its README) | linked from the repository README | kernel GPL-2.0 (not verified per file) |
| cpif (Samsung modem interface), 990 copy | Samsung Electronics | LineageOS `android_kernel_samsung_universal9830` | GPL-2.0 |
| cpif, gs201 copy on Linux 7.3 | Samsung Electronics and Google (driver); carried to 7.3 in PR #144 "Modem on gs201: the CP PCIe link and cpif" | https://github.com/derekross/linux-omarchy-mobile (Derek Ross) | GPL-2.0 / GPL-2.0-only (SPDX) |
| exynos9820 DECON0 handover KMS driver (`drivers/gpu/drm/tiny/exynos9820-decon-kms.c`) | Redminote11tech, adapted from pulpoff/linux-beyond0lte | Redminote11tech/exynos9820-mainline-android | GPL-2.0 (SPDX) |
| exynos9820 firmware-less ABOX driver (`sound/soc/samsung/exynos9820-abox.c`) | Redminote11tech | same repository | GPL-2.0 (SPDX) |
| Panfrost (kernel) | upstream Linux DRM Panfrost authors | Linux kernel | GPL-2.0 |
| s5p-mfc (upstream MFC driver) | Samsung Electronics and the upstream s5p-mfc authors | Linux kernel `drivers/media/platform/samsung/s5p-mfc` | GPL-2.0 |
| s5p-mfc MFC v13 support for the 9820 | Redminote11tech | Redminote11tech/exynos9820-mainline-android | GPL-2.0 (kernel tree) |
| V4L2 OMX IL decoder core for the 9820 (`android/exynos_v4l2_omx.cpp`) | Redminote11tech | same repository | no license header in the file: ask the author before reusing any of it |
| Samsung MFC driver (990, referenced) | Samsung Electronics | LineageOS `android_kernel_samsung_universal9830` | GPL-2.0 |
| Mesa Panfrost / PanVK | Mesa project | https://mesa3d.org | MIT |
| Mali kbase r38p1 (990, referenced) | Arm Ltd. (Samsung platform glue) | LineageOS `android_kernel_samsung_universal9830` | GPL-2.0 |
| DPU 3.0 and panel drivers (990, referenced) | Samsung Electronics | LineageOS `android_kernel_samsung_universal9830` | GPL-2.0 |
| tinycbd (Shannon s5123 CP boot daemon, referenced only) | m8l8th814n-eng | https://github.com/m8l8th814n-eng/tinycbd | not checked |
| gs101 mainline tree (referenced only) | gs101-mainline project | https://github.com/gs101-mainline/linux | GPL-2.0 (kernel) |
| Exynos 990 mainline status data | omnipha; Bentlybro | the two repositories below | not checked |
| Upstream Exynos 990 / Galaxy S20 support | Igor Belwon, Umer Uddin (mentallysanemainliners); review by Krzysztof Kozlowski | linux-samsung-soc mailing list | GPL-2.0 |
| TEEGRIS 5.0.0 on Exynos 2200 (fact only) | Samsung, ANSSI certification | ANSSI-CC-2023-71 security target | public document |
| Samsung DPU DRM driver and panel framework (`google-modules/display`, `android17-6.18-gs101`) | Samsung Electronics and Google | https://android.googlesource.com/kernel/google-modules/display | GPL-2.0-only / GPL-2.0 (SPDX) |
| gs101 SoC platform drivers on 6.18 (`raviole-device`: cal-if, acpm, pd, pm, bts, iommu, ufs, pcie, tmu, cpif, mfc, smfc, g2d, bbdpl...) | Samsung Electronics and Google | https://android.googlesource.com/kernel/google-modules/raviole-device | GPL-2.0-only / GPL-2.0 / GPL-2.0+ (SPDX) |
| Mali kbase r51p0/r52p0 and `mali_pixel` on 6.18 (`google-modules/gpu`) | Arm Ltd. and Google | https://android.googlesource.com/kernel/google-modules/gpu | GPL-2.0 (with Linux-syscall-note for the UAPI) |
| Samsung `sec_ts` touch on 6.18 (`google-modules/touch/sec_touch`) | Samsung Electronics and Google | https://android.googlesource.com/kernel/google-modules/touch/sec_touch | no SPDX in the files: check the headers before reuse |
| Broadcom DHD on 6.18 (`google-modules/wlan/bcmdhd/bcm4389`) | Broadcom and Google | https://android.googlesource.com/kernel/google-modules/wlan/bcmdhd/bcm4389 | no SPDX: check the Broadcom license header before reuse |
| Cirrus CS35L41/CS40L25 and other amplifiers on 6.18 (`google-modules/amplifiers`) | Cirrus Logic and Google | https://android.googlesource.com/kernel/google-modules/amplifiers | GPL-2.0 / GPL-2.0-only (SPDX) |
| Galaxy A57 (SM-A576B) kernel source, Linux 6.12: Pablo, ABOX/VTS, DRM DPU, MCD panels, tzdev, cpif, MFC, battery... | Samsung Electronics | Samsung Open Source Release Center, `SM-A576B_16_Opensource.zip` (downloaded by the owner, 16/12/2026) | GPL-2.0 (kernel) |
| Stock firmware dumps (y2s device trees, a57x module lists, ikconfig, kallsyms; facts only, no file reused) | Android-Dumps project (dumpyara-based) | https://gitlab.com/Android-Dumps/samsung | firmware content of Samsung; used for reading only |
| Libhwc2.1 `ExynosDevice.cpp` (backend selection, read only) | Samsung and Google (AOSP) | https://android.googlesource.com/platform/hardware/google/graphics/common | Apache-2.0 |

## Sources

- https://github.com/Redminote11tech/exynos9820-mainline-android (commit 57815ef, 13/12/2026)
- https://github.com/derekross/linux-omarchy-mobile (commit 228a387, 11/12/2026)
- https://github.com/gs101-mainline/linux (branches gs101-6.18, gs101-7.0, gs101-7.2)
- https://github.com/omnipha/linux-samsung-s20-note20-exynos990
- https://github.com/Bentlybro/z3s-mainline-linux
- https://github.com/m8l8th814n-eng/tinycbd
- https://messervices.cyber.gouv.fr/visas/ANSSI-CC-2023-71-cible.pdf (TEEGRIS 5.0.0 on Exynos 2200)
- https://android.googlesource.com/kernel/google-modules/display (branch android17-6.18-gs101, 699a59e)
- https://android.googlesource.com/kernel/google-modules/raviole-device (android17-6.18-gs101, 17dda29)
- https://android.googlesource.com/kernel/google-modules/gpu (android17-6.18-gs101, b48e56c)
- https://android.googlesource.com/kernel/google-modules/wlan/bcmdhd/bcm4389 (3c27c64), and the
  sibling repositories touch/sec_touch (60c7285), amplifiers (2736a94), bms (958fc61), nfc, bluetooth/broadcom,
  power/reset, power/mitigation, video/gchips, aoc, lwis, trusty (all android17-6.18-gs101,
  cloned 16/12/2026 into `out/analysis/kernel-study-20261214/gs101-6.18/`)
