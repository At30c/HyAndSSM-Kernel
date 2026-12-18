# What HyOS990 needs from the kernel (6.18 port checklist)

The HyOS990 ROM (HyperOS on the LineageOS 24.0 vendor) runs today on the Samsung 4.19 kernel with
the HyOS990 series `patches/kernel/lineage/0001`-`0029`. This file lists every kernel interface the
ROM's own HALs, services and modules use, and the HyOS990 kernel features, with what the 6.18
kernel has for each. Collected on 18/12/2026 from the HyOS990 repository (`modules/exynos990`,
`platforms/exynos990/port`, `devices/*`), the patch series README and the 6.18 tree
(`android17-6.18` + `exynos990-6.18`). It complements `driver-inventory.md` (all blocks) and
`vendor-interfaces.md` (what the stock vendor uses).

Legend for the 6.18 column: **upstream** (a driver exists, possibly with another userspace
interface), **port** (bring the 4.19 driver or our patch forward), **new** (nothing to port from;
design needed).

## Interfaces used by HyOS990 HALs and services

| Interface | Used by (HyOS990) | 4.19 provider | 6.18 |
|---|---|---|---|
| `/sys/class/sec/tsp/cmd`, `cmd_status`, `enabled`, `input/enabled` | `touchfeature` HAL (D2TW `aot_enable`, low power sensitivity), `fingerprint` HAL (FOD reader mode, `fod_enable`), `HyosTouchPower` bridge, D2TW rc | Samsung `sec_ts` (Y79A firmware `tsp_sec/y79a_y2.bin`) + `sec_cmd` class, our patch 0025 | **port**: upstream `s6sy761` only reports touches (no `cmd` node, no AOT/FOD/low power). The Google `touch/sec_touch` 6.18 tree is a closer base |
| `/sys/class/power_supply/battery/batt_full_capacity`, `wc_tx_en`, `persist.vendor.smartchg` path | `micharge` HAL (battery protection cap 80 %, reverse wireless charging tile) | Samsung `battery_v2` (sec-battery) over the MAX77705 charger/fuel gauge and the IDT MFC wireless chip | **upstream + port**: MAX77705 MFD, charger and fuel gauge (`max17042` driver, `maxim,max77705-battery`) exist, but not the Samsung battery policy nodes nor the IDT `idt,mfc-charger` (TX mode). Either port `battery_v2`/MFC or move the HAL to standard nodes (`charge_control_end_threshold`) plus a small MFC driver |
| `/sys/class/thermal/thermal_message/` (`sconfig`, board/ambient temperature) | `micharge`, `hyperos_perf` thermal scenes, HyperOS thermal | our patch 0003 (Samsung `battery`/`ac` zones) | **port** (small; zone names change with the 6.18 thermal drivers) |
| `/dev/hyperos_perf`, `/sys/kernel/hyperos_perf/*` | `hyperos_perf` vendor perf HAL | our patches 0012, 0014, 0027 (PM QoS floors for A76/M5, Mali, MIF; EMS boosts) | **port**: PM QoS and devfreq exist; the EMS (Samsung scheduler) boosts have no 6.18 equivalent (uclamp would replace them) |
| Millet netlink 29, binder/signal hooks | HyperOS GreezeManager (product/system_ext modules) | our patch 0013 | **port** (hooks in binder, signal and net; cgroup v2 freezer) |
| `hypsys` netlink | HyperOS services | our patch 0002 | **port** (small) |
| `/sys/class/mdnie/mdnie/*` | `displayfeature` HAL (reading mode, colour scheme, monochrome) | Samsung panel driver (`mdnie`) | **port** with the display (panel/DQE side), see `display-exynos990-419.md` |
| `/sys/class/timed_output/vibrator/*` (`cp_trigger_index`, `cp_trigger_queue`, `num_waves`, `intensity`, `enable`) | `vibrator` HAL (whole CS40L25 wavetable) | Samsung/Cirrus `cs40l2x` (`cirrus,cs40l25a`) | **port**: upstream has `cs40l50-vibra` (input force feedback), not CS40L25; either port `cs40l2x` or rewrite the HAL for FF |
| `/sys/class/fingerprint/fingerprint/{name,position}` | fingerprint props, HyperOS FOD | Samsung fingerprint class (`qbtspi`, ultrasonic) | **port** (Samsung `qbt2000`-style driver and class) |
| `/dev/sec-nfc` (`sec-nfc`), `/dev/p3` (eSE) | HyperOS NFC service on the Samsung chip | Samsung `sec_nfc` (S3NRN82) | **upstream?**: `s3fwrn5` covers older Samsung NFC chips over the NCI subsystem (no `/dev/sec-nfc`); check the chip, else port `sec_nfc` |
| `/dev/ion` | legacy gralloc in the HyperOS libui, WFD module | ION (4.19) | **new**: ION was removed upstream; 6.18 has dma-buf heaps (`system`, `cma`). The graphics stack (gralloc, WFD, camera) must move to heaps or get an ION shim |
| `/dev/vertex10` | NPU module | Samsung NPU/vertex driver | **port** (large) |
| `/dev/video50`, `/dev/video7` | MIVI camera adapter, WFD encoder path | Samsung camera (`is`) and MFC/scaler V4L2 | **port** (camera is the largest driver; MFC has an upstream `s5p-mfc` base for older SoCs only) |
| `/sys/kernel/debug/dma_buf/bufinfo`, `/sys/kernel/debug/mali0/gpu_memory` | `graphics_aidl` memory reporting | debugfs | upstream (dma-buf) / **port** (Mali: Arm r-series driver for 6.18) |
| `/proc/hyos_boot_watchdog`, CACHE log collector, boot timer | init rc (`system/Boot timer`), ShitBootloader boot judgement | our patches 0008, 0011, 0019, 0021, 0023 | **port** (needs the CACHE partition lookup and the Samsung reboot reasons) |
| A/B slot from misc, `/hyos990.ab` | virtual A/B boot | our patch 0001 | **port** (or let the ShitBootloader pass `androidboot.slot_suffix`, which it already does on kexec) |
| KernelSU-Next | root | our patches 0004, 0006, 0007 | **port** (KernelSU-Next supports GKI 6.x with kprobes; manual hooks not needed) |
| AF_VSOCK | Perfetto `traced` | config (patch 0024) | upstream (config) |

## HyOS990 kernel features that exist only for the 4.19 + kexec setup

These are tied to the Samsung kernel or to the ShitBootloader loader and should not be ported as
they are: kexec diagnostics (0009, 0015, 0016), `lpm_init` skip (0017), power domains on before
kexec (0018), `ois_mcu_probe` fix (0020), pinctrl EINT masking (0022), loader kernel options (0021,
0028, 0029). The 6.18 kernel is itself started by the loader, so it needs its own versions of
"start clean after a Samsung kernel" (the SMP PMU core-on of `hyandssm-exynos990-cpupwr.c` is the
first one).

## Risks to plan for

- **Graphics without ION** is the biggest userspace risk: the HyperOS libui we ship talks to ION;
  the Mali userspace and gralloc must match the 6.18 Mali kernel driver version.
- **Touch features**: D2TW, AOD touch and FOD all go through the Samsung `cmd` node; the basic
  upstream driver would lose them.
- **Battery protection and reverse charging** depend on Samsung battery nodes; mainline gives the
  chip but not the policy.
- **Samsung scheduler (EMS)**: `hyperos_perf` boosts and the HyperOS perf hints need a uclamp-based
  rewrite.
- **Display**: no DPU driver yet (study in `display-exynos990-419.md`); `mdnie` and the panel
  framework come with it.
