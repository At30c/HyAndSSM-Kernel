# Exynos 990 driver inventory and a 6.18 base for each block

Written 16/12/2026 from a read-only study: nothing was built or flashed. It answers two questions for
every hardware block of the Galaxy S20+ (y2s/y2slte):

1. What our current kernel (LineageOS `android_kernel_samsung_universal9830`, Linux 4.19, with the
   HyOS990 series) builds for it, and how much of that code is not in mainline.
2. Which source is the best starting point for the same block on Linux 6.18 (`android17-6.18`).

The raw data is in `docs/data/` (regenerate it with the commands at the end).

## Size of the port

The y2slte build compiles 3,164 C files, about 2.9 million lines. Comparing each file with the same
path in Linux 7.3-rc6 (`linux-omarchy-mobile` 228a387):

| | Files | Lines |
|---|---|---|
| Path also exists in 7.3 (generic Linux, may still carry Samsung changes) | 1,914 | 1,805,000 |
| Path does not exist in 7.3 (Samsung, Broadcom, Arm and other out-of-tree code) | 1,250 | 1,103,000 |

The second row is the upper bound of what has to be ported. Part of it is code mainline only moved
or dropped (`lib/zstd` was reorganized, ION and `incfs` are gone, `fs/sdfat` is replaced by exFAT),
and part is not needed on 6.18 (Knox, debug, factory test code). Per directory:
`docs/data/out-of-tree-dirs-4.19.txt`.

## The key finding: Pixel 6 (gs101) on android17-6.18

Google ported the Pixel 6 (gs101, "Whitechapel", a Samsung SLSI design) to `android17-6.18`, and
published its kernel modules on android.googlesource.com with an `android17-6.18-gs101` branch in 21
repositories (listed 16/12/2026): `display`, `gpu`, `raviole-device` (the SoC platform drivers and
device trees), `wlan/bcmdhd/bcm4389`, `touch/sec_touch`, `touch/common`, `amplifiers`, `bms`, `nfc`,
`bluetooth/broadcom`, `power/reset`, `power/mitigation`, `aoc`, `aoc-ipc`, `lwis`, `trusty`, `uwb`,
`video/gchips`, `edgetpu/abrolhos`, `touch/fts_touch`. Most of the SoC drivers in them are Samsung's
own Exynos drivers, the same families our 4.19 tree carries, already adapted to the 6.18 kernel APIs
(dma-heap instead of ION, current DRM, V4L2, IOMMU, PM).

That makes the gs101 6.18 modules the primary base for most blocks: the work becomes "add the
Exynos 990 data and differences to a 6.18 Samsung driver" instead of "carry a 4.19 driver across
seven years of kernel API changes".

## How close the gs101 6.18 copies are to our 4.19 code

Each C/H file of the 990 driver was matched by name with the gs101 6.18 copy and diffed (`diff -w`);
"unchanged" is the share of the 990 lines that are still present as-is in the 6.18 file (16/12/2026,
per-file list in HyOS990's `out/analysis/kernel-study-20261214/inventory/gs101-diff.txt`).

| Block | 990 lines compared | Unchanged in the gs101 6.18 copy | Files matched / only in the 990 |
|---|---|---|---|
| Mali kbase (r38p1 vs r52) | 148,456 | 76% | 312 / 23 |
| cal-if core (without the 9830 data) | 10,531 | 76% | 34 / 5 |
| G2D | 6,409 | 70% | 19 / 0 |
| cpif (modem) | 25,476 | 65% | 51 / 7 |
| CS40L25 (vibrator) | 13,180 | 65% | 3 / 5 |
| `pcie-exynos-rc.c` | 3,466 | 61% | 1 file |
| SMFC (JPEG) | 3,508 | 59% | 6 / 1 |
| ACPM | 2,489 | 56% | 7 / 1 |
| MFC | 33,362 | 50% | 37 / 25 |
| BTS | 2,288 | 49% | 2 / 2 |
| `sec_ts` (Y761) | 12,881 | 45% | 5 / 1 |
| TMU (`exynos_tmu_v2.c` vs `gs_tmu_v2.c`; `exynos_acpm_tmu.c`) | 1,392; 364 | 42%; 85% | renamed |
| `ufs-exynos.c` | 1,562 | 35% | 1 file |
| GNSS `bbd.c` | 1,450 | 30% | 1 file (our `bbdpl` also carries ~116k lines of firmware tables) |

Reading: above ~50% the 6.18 copy is the same driver with API updates and Google's changes, so the
990 port is a merge of our device-specific parts into it. Lower values (UFS, TMU, GNSS) mean Google
restructured the driver; there the 6.18 copy shows the API changes and our file stays the reference
for the 990 behavior.

## Per block

Sizes are the lines of the built C files of our 4.19 tree that are not in mainline (headers not
counted). "Vendor" lists what the LineageOS vendor opens (`docs/vendor-interfaces.md`).

### SoC platform

| Block | 4.19 (990) | Vendor uses | 6.18 base | Notes |
|---|---|---|---|---|
| Clocks (CMU) | `drivers/clk/samsung` 2.6k + `cal-if` 7.2k | — | Upstream `clk-exynos990.c` (top, peric0/1, peris, hsi0 only) plus gs101 `cal-if` (58.9k, same cmucal/pmucal/ra/vclk/fvmap layout) | The 990's own cal data (`cal-if/exynos9830`) has to move into the gs101 cal-if structure. Upstream lacks most CMUs |
| Power domains, PMU, CPU PM, DVFS manager, PM QoS | `drivers/soc/samsung` 24k | `/sys/power/*`, cluster freq nodes in init | gs101 `soc/google`: `exynos-pd`, `exynos-pmu-if`, `exynos-cpupm`, `exynos-cpuhp`, `exynos-dm`, `exynos_pm_qos`, `ect_parser` | Same driver names as our tree |
| ACPM (APM firmware IPC) | `drivers/soc/samsung/acpm` 1.6k | — | gs101 `soc/google/acpm` (4.9k); upstream also has `exynos-acpm` for gs101 | The CPU temperature sensors and DVFS go through it |
| TMU (thermal) | `drivers/thermal/samsung` 1.8k + 5.3k | `thermal_zone*`, `thermal_message` | gs101 `thermal/samsung` (`gs_tmu_v2.c`, `exynos_acpm_tmu.c`, cpu/gpu/isp cooling, 6.7k) | Same ACPM TMU protocol. See the y2slte stuck-sensor issue (HyOS990 devices/y2slte/AGENTS.md, 15-16/12/2026) |
| BTS (bus QoS) | `drivers/bts` 2k | — | gs101 `bts` (3.4k) | Needed by display and camera |
| devfreq (MIF/INT/DISP/CAM...) | `drivers/devfreq/exynos` 2.7k | `devfreq_mif` | gs101 `devfreq/google` | |
| IOMMU (sysmmu) | inside `drivers/iommu` | — | gs101 `iommu/samsung-iommu*` (3.9k) | Replaces the 4.19 IOVMM |
| dma-buf heaps (ION replacement) | `drivers/staging/android/ion` 4.7k + `drivers/dma-buf` | `/dev/ion` (gralloc, camera, OMX, WFD, EDEN), `/dev/dma_heap` | gs101 `dma-buf/heaps` and the ACK system/CMA heaps | Biggest userspace change: every ION user needs dma-heap. The vendor's `libion_exynos.so` and `libdmabufheap.so` already know `/dev/dma_heap` |
| CPU frequency | `drivers/cpufreq` 3.5k | cluster freq nodes | gs101 `cpufreq/exynos-acme.c` | Same driver name (ACME) |
| EMS scheduler | `kernel/sched/ems` 10.8k | `/sys/kernel/ems` | none (gs101 uses vendor hooks, `soc/google/vh`) | Decide later; the HyOS990 schedtune groups depend on it |
| PMIC | `drivers/mfd` + `drivers/regulator` (S2MPS19, S2MPS22, S2MPB02/03, S2DOS05) | `/sys/class/sec/ap_pmic` | Upstream `sec-*` MFD core and `s2dos05-regulator`; gs101 has S2MPG10-13 (other parts) | S2MPS19/22 and S2MPB02 need porting into the upstream `sec` MFD framework |
| Serial, SPI, I2C, watchdog, MCT, pinctrl | small | `ttySAC1` (BT) | Upstream (990 pinctrl, MCT, wdt) and gs101 (`exynos_tty`, `spi-s3c64xx`, `i2c-exynos5`, `i2c-acpm`) | |
| Debug | `drivers/samsung/debug`, `drivers/soc/samsung/debug` 12.8k | `sec_debug` params | gs101 `soc/google/debug` (debug-snapshot, 16.8k) | Keep only what the logs need (ramoops, last_kmsg) |

### Storage, buses, USB

| Block | 4.19 (990) | Vendor uses | 6.18 base | Notes |
|---|---|---|---|---|
| UFS | `drivers/scsi/ufs` 23k | `/sys/class/scsi_host/host0` | Upstream `ufs-exynos.c` (no 990 variant yet) and gs101 `ufs-exynos` + `ufs-cal-if` (7.8k) | |
| PCIe (modem and Wi-Fi links) | `drivers/pci/controller/dwc` 8.3k | `133b0000.pcie` | gs101 `pci/pcie-exynos-rc.c` + rc-cal (7.1k) | The 990 has two RCs: Wi-Fi (BCM4375) and the S5100 modem |
| USB (DWC3, PHY, Type-C) | `drivers/usb/*`, `drivers/phy/samsung` 11k, `usb/typec/maxim` 8.6k, `usb/notify` 7.5k | `usb_notify`, `ccic`, `android_usb` | Upstream 990 USB DRD PHY and dwc3 (already in `exynos990.dtsi`); gs101 `usb/dwc3` and `phy/samsung` | Samsung's `usb_notify`/`ccic` layer only matters to Samsung userspace (One UI) |

### Display, GPU, media

| Block | 4.19 (990) | Vendor uses | 6.18 base | Notes |
|---|---|---|---|---|
| Display (DPU 3.0: DECON, DPP, DSIM, DQE, panel) | `drivers/video/fbdev/exynos/dpu30` 70.6k, fbdev | `/dev/graphics/fb0`, decon sysfs, `/sys/class/lcd/panel`, `mdnie`, `backlight` | Google `display` `android17-6.18-gs101`: Samsung DPU as a DRM driver (48.8k with panels) | Registers: DECON 92%, DSIM 80%, DPP 65% identical to its `cal_9820` (see the study). The vendor HWC already has a DRM backend |
| GPU (Mali-G77) | kbase r38p1 64.9k + `gpu/arm/exynos` 7.9k | `/dev/mali0`, `18500000.mali` sysfs | Google `gpu` 6.18: kbase r51p0/r52p0 (still knows tTRx, the G77) + `mali_pixel` | UK API: our blob r38p1 speaks JM 11.35, the 6.18 kbase 11.49 (same major; handshake takes the lower minor). Untested |
| G2D | `drivers/gpu/exynos/g2d` 5.2k | `/dev/g2d`, `/dev/fimg2d` (libacryl) | gs101 `gpu/g2d` (5.1k) | |
| MFC (video codec) | `media/platform/exynos/mfc` 24.7k (v14.0.1) | `/dev/video6`, `/dev/video7` (OMX, WFD) | gs101 `media/.../mfc` (MFC v14.2, `samsung,exynos-mfc`) | Same generation (v14) and compatible |
| JPEG (SMFC) | `smfc` 3k | `/dev/video12`, `video13` (libhwjpeg) | gs101 `media/.../smfc` | |
| Scaler (MSCL), JSQZ, TSMUX, repeater | 6.7k + 2.7k + 3.4k + 1.1k | `/dev/video50` (scaler, used by the MIVI camera), `jsqz`, `tsmux`, `repeater` | none found | Port from 4.19; small |
| Camera ISP (Pablo v8.1.0, sensors, actuators, OIS, flash, PDP) | `media/platform/exynos/camera` 143k + `camera-pp` 4.2k | `/dev/video100+`, `v4l-subdev*`, `/sys/class/camera/*` (Samsung camera HAL3) | none (gs101 uses Google's LWIS) | The largest single port. Later Samsung Pablo versions exist only in Samsung's own kernel packages (opensource.samsung.com) |
| NPU, DSP (vision) | `drivers/vision` ~40k | `/dev/vertex10` (EDEN), `/dev/dsp` | none (gs101 has the EdgeTPU) | Only the EDEN runtime and the MIVI NPU work use it |
| HDCP, DisplayPort | `exynos-hdcp` 7.2k, in dpu30 | `hdcp2` | — | DisplayPort over USB-C; low priority |

### Audio

| Block | 4.19 (990) | Vendor uses | 6.18 base | Notes |
|---|---|---|---|---|
| ABOX (audio DSP, UAIF, RDMA/WDMA) | `sound/soc/samsung/abox` 26.8k + `samsung` 5k | `/dev/snd/*`, `18c50000.abox` sysfs, `seiren` | none (gs101 uses the AoC) | 9820 7.2 has a firmware-less ABOX (DMA only); the 990 audio HAL needs the full driver |
| VTS (voice trigger) | `sound/soc/samsung/vts` 8.3k | `vts_fio_dev` (sound trigger HAL) | none | |
| Amplifier CS35L41 | `MFD_CS35L41` | `/sys/class/cirrus/*` | gs101 `amplifiers/cs35l41`; upstream `cs35l41` codec | |
| Vibrator CS40L25 | `drivers/motor` 10.8k | `/sys/class/timed_output/vibrator`, cirrus nodes | gs101 `amplifiers/cs40l25`; `cs40l25-vibra` in the 7.3 tree | Our HyOS990 vibrator HAL uses the Samsung nodes |

### Connectivity

| Block | 4.19 (990) | Vendor uses | 6.18 base | Notes |
|---|---|---|---|---|
| Modem (cpif, S5100) | `drivers/soc/samsung/cpif` 16.5k | `umts_*`, `nr_*`, `mbin*`, `ramdump_memshare`, `drb`, `dit2` | gs101 `soc/google/cpif` on 6.18 (CPIF-20220408R1, 31.6k; 29 files in common with ours) | Only ours: `cpif_clat_info`, `cpif_tethering_info`, `mbim_io_device`; keep the 990 ioctl table (see the study) |
| Wi-Fi (BCM4375 over PCIe) | `drivers/net/wireless/broadcom` 201.5k (DHD) | `/sys/module/dhd`, `wlan` | Google `wlan/bcmdhd/bcm4389` 6.18 (DHD 101.x; its headers know BCM4375) | Firmware and NVRAM stay the vendor's |
| Bluetooth (BCM4375 over UART) | `net/bluetooth`, UART | `ttySAC1`, `btpower`, `rfkill` | Google `bluetooth/broadcom` 6.18; upstream `hci_bcm` | |
| GNSS (BCM4775, bbd) | `drivers/sensorhub/brcm/bbdpl` 4.3k | `/dev/bbd_*` (lhd, gpsd) | gs101 `misc/bbdpl` (2.8k) | Same "bbd" interface |
| NFC (Samsung sec-nfc) | `drivers/nfc` 2.2k | `/dev/sec-nfc`, `p61`/`p3` (eSE) | — (gs101 has ST NFC) | Small, port from 4.19 |

### Input, sensors, biometrics, power

| Block | 4.19 (990) | Vendor uses | 6.18 base | Notes |
|---|---|---|---|---|
| Touch (Samsung Y761 / `sec_ts`) | `drivers/input/touchscreen/sec_ts` 12.7k | `/sys/class/sec/tsp`, `tsp_data`, `tspio` | Google `touch/sec_touch` 6.18 (Samsung `sec_ts`); upstream `s6sy761` (basic) | Our D2TW/AOD/FOD bridges use the Samsung `cmd` node |
| Sensor hub (SSP on the Broadcom hub) | `drivers/sensorhub/brcm` 11.2k + factory 5.7k | `/dev/ssp*`, `/sys/class/sensors/*`, iio | none | Port from 4.19 |
| Fingerprint (Qualcomm QBT2000 ultrasonic) | `drivers/fingerprint` 2.6k | `qbt2000_fd`, `qbt2000_ipc`, `vfsspi`, `esfp0` | none | Small |
| Battery and charger (MAX77705, Samsung battery_v2) | `drivers/battery_v2` 35.5k, `drivers/muic` 4.2k, `mfd` | `/sys/class/power_supply/battery` (176 paths), `batt_misc`, `ccic` | Upstream `max77705` MFD, charger, extcon, hwmon | Upstream covers the chip; Samsung's battery_v2 policy and its many sysfs nodes are what the vendor health HAL and One UI read |
| Keys, hall, side key | `drivers/input/keyboard/stm` 3.9k | `sec_key`, `sec_sidekey` | gpio-keys (upstream) | |

### TEE and security

| Block | 4.19 (990) | Vendor uses | 6.18 base | Notes |
|---|---|---|---|---|
| TEEGRIS (tzdev) | `drivers/misc/tzdev` 6.4k (+ headers) | `/dev/tzdev`, `tziwsock`, `tziwshmem`, `tuihw` | 9820 tzdev on 7.2 (same driver code 3.0.0) | See the study; keep the version check non-fatal |
| Knox (DEFEX, PROCA, FIVE), sec_debug, ABC | various | — | drop | Already off in both projects |

## Device tree

- 4.19: the SoC tree is Samsung's `arch/arm64/boot/dts/exynos/exynos9830.dts` (3.5k lines) plus about
  50 `exynos9830-*.dtsi` files (pinctrl 2.3k, USI 2.3k, EMS 2.5k, BTS 1.8k, camera 0.9-2k each,
  power, sysmmu, PM domains, MFC, DPU, audio, PCIe, modem), about 30k lines in total; the board
  files are in `arch/arm64/boot/dts/samsung/` (S20+: `exynos9830-y2s_pm_*.dtsi` ~0.9k each,
  `exynos9830-y2s_camera.dtsi` 2.2k, sensor hub, fingerprint, NFC, sound, input), applied as DTBO.
- Upstream 7.3: `exynos990.dtsi` (420 lines: CPUs, GIC, timers, pinctrl, five CMUs, chipid, PMU,
  watchdog, USB) and S20/Note20/S20 FE board files (~140 lines each); none for the S20+.
- 6.18 plan: start from the upstream `exynos990.dtsi` and its bindings for what upstream covers,
  and carry the Samsung nodes for everything else in the binding style of the gs101 6.18 drivers
  (`raviole-device/arch/arm64/boot/dts/google/gs101*.dtsi` show the 6.18 form of the same
  Samsung nodes: MFC, sysmmu, BTS, PM domains, ACPM, TMU, UFS, PCIe, cpif). A `y2s`/`y2slte` board
  file has to be written (none exists upstream).

## Update 16/12/2026: the SM-A576B source

The owner downloaded the Galaxy A57 kernel package; it is read in the study ("The SM-A576B kernel
source"). In short, for the blocks below: camera from its multi-generation Pablo (still has v8.1.0
and every S20+ sensor), ABOX (69% of our lines unchanged) and tzdev (64%) from it, the panel
framework (70%) from it, display registers from Google's `cal_9820`, cpif and MFC from gs101 (closer
than the A57 copies), battery/NFC/MUIC/sensor hub rewritten on both sides (port our 4.19 drivers).

## Blocks with no Google 6.18 copy: Samsung's own 6.12 drivers

The Pablo camera ISP, the full ABOX and VTS audio, the sensor hub layer, the Samsung PMICs, Samsung
NFC, the Samsung panel framework, the battery/USB-C layer and tzdev have no public git copy newer than
our 4.19 (searched 16/12/2026: GitHub, android.googlesource.com). But Samsung itself ships all of them
on Linux 6.12 as GKI modules: the Galaxy A57 (Exynos 1580, Android 16) dump on
https://gitlab.com/Android-Dumps/samsung lists `pablo-*`, `snd-soc-samsung-abox`, `snd-soc-samsung-vts`,
`exynos_drmdpu`, `mcd-panel`, `tzdev`, `sec-battery`, `shub`, `s2p_*` PMIC modules and more (full table
in the study). Their source is the SM-A576B kernel package on opensource.samsung.com (manual download
by the owner, as the S20 packages were on 14/11/2026). That package is the next source to get: it
covers the camera and audio, the two largest blocks without a 6.18 base.

## Regenerating the data

On the owner's machine (WSL), with the 4.19 build objects in `out/kernel/build-lineage/y2slte` and the
7.3 tree in `out/analysis/kernel-study-20261214/linux-omarchy-mobile`:

```sh
# built objects -> C files, each marked "up" if the same path exists in 7.3, else "oot"
find "$OBJ" -name '*.o' ! -name '*.mod.o' ! -name 'built-in*' | sed "s|$OBJ/||" > objects.txt
while read -r o; do s=${o%.o}.c; [ -f "$K/$s" ] || continue
  [ -f "$U/$s" ] && st=up || st=oot; echo "$st $(wc -l < "$K/$s") $s"; done < objects.txt
# vendor kernel paths
find vendor -type f \( -path '*/bin/*' -o -path '*/lib*/*' -o -name '*.rc' \) | while read -r f; do
  strings -a "$f" | grep -oE '/(dev|sys|proc)/[A-Za-z0-9_./%:-]+' | sort -u | sed "s|^|$f |"; done
```
