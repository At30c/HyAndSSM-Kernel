# Agent notes — HyAndSSM-Kernel

Shared Exynos 990 kernel for HyOS990 and ShitStockModOrSomething (see README.md).

- Read `docs/kernel-modern-study.md` before working here: decisions, sources and credits.
- Every change is recorded in this file in the same delivery (reason, files, checks, pending).
- Third-party code keeps author, origin and license (credits table in the study).
- Nothing is built or flashed without the owner's request.

## 14/12/2026 — Repository created

- Reason: the owner wanted the newer-kernel work in its own private repository, apart from
  HyOS990 and ShitStockModOrSomething.
- `docs/kernel-modern-study.md` moved here from HyOS990 (its history there: HyOS990 commit
  f5027e6 added it; later additions — GPU, display, MFC, decisions, the One UI vendor idea — were
  made before the move).
- Sources read for the study were cloned under HyOS990's `out/analysis/kernel-study-20261214/`
  on the owner's machine (not part of this repository).

## 16/12/2026 — Driver inventory, vendor interfaces, the gs101 6.18 base (study)

- Reason: the owner asked to keep studying and document as much as possible before any build.
- `docs/driver-inventory.md` (new): every Exynos 990 block with its 4.19 size, what the vendor uses
  and the best 6.18 starting point. 1,250 of the 3,164 built C files (1.10M of 2.9M lines) of the
  y2slte 4.19 build do not exist at the same path in Linux 7.3.
- `docs/vendor-interfaces.md` (new): the `/dev`, `/sys`, `/proc` paths of the HyOS990 LineageOS
  vendor, grouped by block; raw lists in `docs/data/` (generated from the 4.19 build objects, the
  7.3 tree and the vendor; regeneration commands in the inventory).
- `docs/kernel-modern-study.md`: Google's `android17-6.18-gs101` modules (21 repositories) carry most
  of Samsung's Exynos SoC drivers already on 6.18 (cal-if, acpm, pd/pm, bts, iommu, dma-heap, UFS,
  PCIe, TMU, cpif, MFC v14.2, SMFC, G2D, bbdpl), the Samsung DPU as a DRM driver (990 registers 92%/
  80%/65% equal to its `cal_9820` for DECON/DSIM/DPP), Mali kbase r51/r52 (JM API 11.49 vs our blob's
  11.35), sec_ts, DHD (knows BCM4375), CS35L41/CS40L25. The vendor HWC already contains a DRM
  backend. Upstream 7.3 Exynos 990 support listed. Credits and sources extended.
- Checks: register comparison by `#define` name and value; UK versions from the UAPI headers; MFC
  `ip_ver` from the device trees; licenses from the SPDX lines (sec_touch and bcmdhd have none:
  to check before reuse). Sources cloned (shallow, read-only) under HyOS990's
  `out/analysis/kernel-study-20261214/` (`google-display-6.18/`, `gs101-6.18/`, `inventory/`).
- Pending at that point, all done later the same day (next entry).
## 16/12/2026 — Study finished: gs101 diffs, HWC backend, Samsung 6.12 modules, stock vendor

- Reason: the owner asked to finish the study before pushing.
- File-by-file comparison of our 990 drivers with the gs101 6.18 copies (table in
  `docs/driver-inventory.md`: kbase 76%, cal-if 76%, G2D 70%, cpif 65%, MFC 50%, sec_ts 45%... of
  the 990 lines unchanged).
- HWC: confirmed in AOSP `libhwc2.1` that the backend is DRM when `/dev/dri/card0` exists; the vendor
  binary has the same path and log.
- Samsung's own drivers on 6.12: the owner pointed to https://gitlab.com/Android-Dumps/samsung. The
  Galaxy A57 dump (Exynos 1580, kernel 6.12.38) lists Pablo, ABOX/VTS, `exynos_drmdpu`, `mcd-panel`,
  `tzdev`, `sec-battery`, `shub`, the `s2p` PMIC modules and the Samsung `sec_*` layer as GKI modules
  (222 `vendor_boot` modules extracted from its vendor ramdisk, 90 in `vendor_dlkm`). Their source is
  the SM-A576B kernel package on opensource.samsung.com: needs a manual download by the owner.
- Stock S20+ device tree (y2s dump, decompiled): 253 compatibles matched against 7.3, gs101 6.18 and
  the a57x aliases (`docs/data/stock-compatibles-y2s.txt`).
- Stock vendor scan: SM-G986B DBT G986BXXSNHYB1 downloaded again with samloader into HyOS990's
  `out/downloads/samsung-study/` (7.3 GB zip, vendor extracted without root, stock `boot.img` and
  `dtbo.img`, kernel config from `IKCFG_ST`); 88 stock-only nodes and the stock/LineageOS config diff
  in `docs/vendor-interfaces.md`.
- Nothing built or flashed. Binaries from dumps and firmware stay on the owner's machine; only
  derived text lists are in `docs/data/`.
- Pending: the SM-A576B kernel package (owner) for Pablo, ABOX, DPU DRM, panels, tzdev and the
  Samsung layer on 6.12.

## 16/12/2026 — android17-6.18 base fetched

- Reason: the owner asked to download the kernel we will adapt.
- Google's Android Common Kernel `android17-6.18` shallow-cloned (depth 1) into HyOS990's
  `out/kernel/ack-android17-6.18` on the owner's machine: commit 036727aa12b8 (16/12/2026, "ANDROID:
  ABI: Add wrapfd symbols into pixel list..."), `make kernelversion` 6.18.39, 2.0 GB. Not built.
- The owner is downloading the SM-A576B (Galaxy A57) kernel package for the Samsung 6.12 drivers.

## 16/12/2026 — The kernel is a private fork of android17-6.18

- Decision (owner): a fork with the full ACK history in this private repository, not a patch series
  and not a public GitHub fork (the `aosp-mirror/kernel_common` mirror is archived since 11/2025 and a
  fork of it would have to be public). The full history keeps Google's 6.18 updates a `git merge`.
- Branches: `main` (documentation), `android17-6.18` (Google's branch as is, updated only by fetching
  from https://android.googlesource.com/kernel/common), `exynos990-6.18` (our work, branched from it).
  Both kernel branches start at 036727aa12b8 (6.18.39, 16/12/2026).
- How: the local clone was unshallowed (1,420,505 commits, 3.9 GB pack) and pushed in 12 steps along
  the first-parent history to a temporary branch (each push under GitHub's 2 GB limit), then the two
  branches were created and the temporary one deleted (18:30-19:00, log in HyOS990's
  `out/logs/kernel-import-20261216T183055.log`). Local clone: HyOS990's `out/kernel/ack-android17-6.18`
  with remotes `origin` (Google) and `hyos` (this repository).

## 16/12/2026 — SM-A576B (Galaxy A57) kernel source read

- The owner downloaded `SM-A576B.zip` (base package + six incrementals up to A576BXXS6AZI3); the base
  Kernel.tar.gz is extracted in HyOS990's `out/kernel/samsung-a57x-src` (2.9 GB, not built).
- Compared with our 990 drivers (study, "The SM-A576B kernel source"): its Pablo still builds v8.1.0
  (the 990's) and has every S20+ sensor driver; ABOX 69%, tzdev 64%, MCD panel framework 70%, scaler 68%
  of our lines unchanged; its DPU CAL is further from the 990 than Google's `cal_9820`. Inventory
  updated with the per-block choice of base.

## 17/12/2026 — Stage 2: first boot of the 6.18 kernel on the y2slte (branch exynos990-6.18)

- Reason: the owner asked to go on with the 6.18 (stage 2 of the plan: device tree, monolithic
  config and a first boot that leaves logs).
- `arch/arm64/boot/dts/exynos/exynos990-y2slte.dts` (new, in the Makefile): on top of the upstream
  `exynos990.dtsi`. Framebuffer, keys and their pins from `exynos990-x1s-common.dtsi` (Umer Uddin,
  GPL-2.0 OR BSD-3-Clause). Memory banks and reserved regions read from the device tree S-Boot gives
  the running kernel on our SM-G985F (`/sys/firmware/fdt`, kept in HyOS990's
  `out/analysis/kernel-6.18-boot/`): the banks match the upstream S20 LTE (x1slte); the 31 fixed
  regions there (EL2/EL3 code, S2MPU tables, TEEGRIS, modem, ABOX, camera, Samsung debug buffers)
  are `no-map`, generated by a script and kept in the file as they are. The Samsung pstore region
  (0xeb308000, 32 KiB) is a `ramoops` node with the layout of our 4.19 kernel (16 KiB records,
  8 KiB console, 8 KiB pmsg), so the ShitBootloader loader kernel saves this kernel's console after
  the reset. Both watchdogs are disabled: the driver would stop the hardware watchdog at probe.
- `arch/arm64/configs/hyandssm_exynos990.config` (new fragment over `defconfig`): Exynos only (every other ARCH_ off), command line appended after the loader's (`clk_ignore_unused
  pd_ignore_unused panic=5 loglevel=8 ignore_loglevel`), panic on soft lockup and hung task,
  no KASLR or EFI, pstore RAM console without compression, initramfs, simpledrm and fbcon, no
  S3C2410 watchdog.
- `hyandssm/test-init/init.c` (new): static /init built with the kernel's nolibc. It writes
  "HyAndSSM init: ..." lines to the kernel log (kernel release, model, memory, CPUs online, command
  line), waits 8 s and restarts.
- `hyandssm/build.sh` (new): `--clang DIR [--device y2slte] [--out DIR]`; builds Image, the DTB,
  /init and its cpio (`usr/gen_init_cpio`) into `out/hyandssm`.
- How it boots: the loader cannot start it as a slot (its device tree would be the Samsung one, and a
  boot that never reaches Android counts as a failed slot boot). ShitBootloader 0.3.1 adds a one-shot
  test image on CACHE (`/cache/shitbootloader/test_boot.img`, boot.img v2 with its own dtb section),
  renamed before the kexec; see that repository.
- The display: the loader kernel stops the DECON DMA before every kexec, so the panel keeps the
  loader's last message; this stage reports through ramoops only.
- Two fixes while building: `CONFIG_VIRTUALIZATION` off (the ACK pKVM code fails with defconfig:
  `struct pkvm_device_ops` in `nvhe/pkvm.h`, and EL2 belongs to the Samsung hypervisor anyway), and
  modules stay enabled: with `CONFIG_MODULES` off Kconfig turns every defconfig `=m` driver into a
  built-in (the build went into nouveau). Only `make Image` runs, so no module is built or used.
  The test /init uses `my_syscall0(__NR_sync)` (nolibc has no `sync()`).
- Local build (17/12/2026, Clang r596125, log in HyOS990's `out/logs/hyandssm-y2slte-build.log`):
  Image 23,509,000 bytes (image size field 24,182,784, under the loader's 0x88000000 limit), DTB
  40,162 bytes, initramfs 4,096 bytes. Test image (HyOS990 `scripts/bootimg.sh boot-repack` of the
  LineageOS stock boot.img with this Image, DTB and initramfs): HyOS990
  `out/diagnostics/kernel-6.18-test/test_boot.img` (c345d08e...). Not run on the device yet.

## 17/12/2026 — First 6.18 run on the y2slte: dies before pstore, no log

- Run on the device (owner present): ShitBootloader 0.3.1 written to `boot` (loader 0028 kept on prism as
  `boot_loader_0028.img`), `test_boot.img` (c345d08e…) in `/cache/shitbootloader/`. The loader kexec'd it once
  (`test_boot.img.used`), and the phone came back to HyOS990 0.3.0 by itself.
- The reset was the 30 s watchdog the loader kernel arms before the kexec (bootloader log: `RESET CAUSE -
  WATCHDOG RESET`, rst_stat 0x20000000), not the test `/init` restart.
- The saved ramoops console (`/cache/shitbootloader/logs/3`) holds only the loader kernel, up to `kexec step 8`:
  the 6.18 never wrote to it. pstore replays the whole log buffer when it registers, so the 6.18 died before
  ramoops registered (early boot: setup_arch, memory, GIC, timer or early initcalls). DRAM survived the reset
  (the loader's own console was intact). The 6.18 config has PSTORE_RAM, PSTORE_CONSOLE and DEVTMPFS.
- Logs in `out/diagnostics/kernel-6.18-test/run1/` (HyOS990 out/).
- Next: an early console that writes printk straight into a reserved RAM buffer from the first message (the
  loader kernel then saves it), to see where it stops.

## 17/12/2026 — 6.18 reaches userspace on the y2slte (runs 2 to 6)

- `drivers/tty/serial/earlycon-hyosram.c` (new, `obj-$(CONFIG_SERIAL_EARLYCON)`): `earlycon=hyosram,<addr>` writes the
  console straight into DRAM in the pstore persistent_ram layout ("DBGC", start, size, data), one-page ring (4084
  bytes; the earlycon core maps one page). Pointed at the y2slte pmsg zone (0xeb30e000, the 4.19 ramoops layout:
  base 0xeb308000, 16 KiB records, 8 KiB console, 8 KiB pmsg, ecc 0), the loader kernel saves it as
  `pmsg-ramoops-0` after the reset. The test command line is forced (`CONFIG_CMDLINE_FORCE`: the loader's 2.8 KB
  Samsung command line is over the 2048-byte limit, so an appended one was cut): `earlycon=hyosram,0xeb30e000
  keep_bootcon initcall_debug printk.time=1 ...`.
- Run 2: everything up to `smp: Bringing up secondary CPUs` is fine; CPU1 comes up, CPU2..7 "failed to come online"
  5 s each, and the loader's 30 s watchdog resets.
- Run 3: cpu reg = the real MPIDR (0x100 ... 0x500, 0x10000, 0x10100, from the 4.19 "Booted secondary processor"
  lines) hangs CPU_ON at once. This firmware takes the Samsung device tree ids: 0x0..0x5 and 0x100/0x101 for the
  Mongoose M5. `exynos990-y2slte.dts` now sets `&cpu6`/`&cpu7` to 0x100/0x101 (the SoC dtsi gives 0x6/0x7).
- Cause of run 2: the loader kernel took the cores down through the Samsung hotplug code, which runs the flexible
  PMU "core off" sequence (exynos-cpupm, `cal_cpu_disable`); the 4.19 kernel undoes it on every core it brings up.
  Read in run 4: `GRP2_INTR_BID_ENABLE` 0xfe (cores 1-7 off) and `CLUSTERx_CPUy_INT_EN` 0x8fc on cores 1-7.
  `drivers/soc/samsung/hyandssm-exynos990-cpupwr.c` (new, early_initcall, before smp_init) runs the kernel side of
  the Samsung "core on" sequence for the eight cores (clear GRP2 enable bit, clear its pending bit, clear INT_EN
  bit 3; values from the Samsung `flexpmu_cal_cpu_exynos9830.h`, GPL-2.0). Run 4 also wrote the cluster 2
  `SYSREG_CPUCL2` DRCG register: SError (cluster down), panic, and a hang the watchdog did not catch (forced
  restart); that write is gone.
- Run 5: all initcalls, CPUs 0-7 online, ramoops (the 6.18's own pstore) kept the panic record, and the restart
  works; it stopped at `check access for rdinit=/init failed: -2` (no /init: the loader-passed ramdisk is not seen;
  not investigated). `hyandssm/build.sh` now builds the test /init into the Image (`CONFIG_INITRAMFS_SOURCE` =
  `obj/initramfs.list`, set before `make Image`).
- Run 6 (Image 8435c578…, test image `out/diagnostics/kernel-6.18-test/test_boot_run6.img` fc4814b8… in HyOS990
  out/): **"HyAndSSM init: reached userspace"**, kernel 6.18.39-hyandssm+, model Samsung Galaxy S20+ LTE, MemTotal
  7514312 kB, cpus online 0-7, then a clean `reboot: Restarting system`. Logs of every run in HyOS990
  `out/diagnostics/kernel-6.18-test/run*/`.
- Device state after the runs: `boot` holds ShitBootloader 0.3.1 (af862dd6…), the loader 0028 backup stays on prism.
- Next: why the loader's ramdisk is not seen (initrd props in /chosen), then display (simpledrm on the
  framebuffer the loader leaves), storage (UFS) and the drivers in the plan.

## 17/12/2026 — The loader's ramdisk reaches the 6.18 (run 8)

- Run 7: the test /init (now printing the /chosen initrd properties, a marker file only the loader's ramdisk
  carries, and the kernel log lines about the initrd, read with syslog(2)) showed no `linux,initrd-start/end` in
  /chosen. Cause in the ShitBootloader: it wrote bootargs and the initrd properties at the end of /chosen, after
  the simple-framebuffer subnode, where Linux ignores them. Fixed in ShitBootloader 0.3.2 (see that repository).
- Run 8 (loader 0.3.2): `chosen initrd-start 0x99800000`, `Unpacking initramfs...`, `loader ramdisk marker
  present`. The test /init stays built into the Image as well (the loader's ramdisk is unpacked over it).
- `hyandssm/build.sh`: the cpio passed in the test boot.img is `initramfs-loader.list` (the built-in list plus
  `/from_loader_ramdisk`).

## 17/12/2026 — Display bring-up on the y2slte: first attempts (not working yet)

- Facts read on the device (6.18 started by the loader): the S20+ panel is DSI command mode (DECON0 `psr_mode=2`,
  `trig_mode=0`: hardware trigger from the panel TE) with DSC (DSIM line width 480 = 1440/3). The loader kernel stops
  the DECON and DPP DMA before every kexec (their IOMMU tables do not survive it) and normally resets the DECON;
  DSIM and the panel stay on and the panel keeps its last frame (the loader's message). The display SysMMUs
  (0x19100000/0x19110000/0x19120000) read all zero. IDMA channel 0 is 0x19091000, DPP0 0x19041000 (the Samsung
  dpp node lists the DMA block first); the loader's last frame was IOVA 0x10000000, 1440x6400 source, ABGR.
- `drivers/soc/samsung/hyandssm-exynos990-dispdump.c` (off by default, `hyandssm_exynos990_dispdump.dispdump=1`):
  prints the non-zero words of the display blocks, optional panic for the 16 KiB ramoops record.
- `drivers/soc/samsung/hyandssm-exynos990-dispboot.c` (late_initcall_sync): test bands at the bottom of the
  simple-framebuffer (0xf1000000), IDMA/DPP channel 0 for 1440x3200 ARGB at that physical address, window 5 on
  channel 0, DECON start (`decon_reg_start` of the Samsung CAL) and the TE trigger unmasked; then samples the DECON
  and DSIM counters. Needs the DECON configuration kept: HyOS990 lineage patch `0029` (loader kernel,
  `decon.kexec_keep_config`) and ShitBootloader 0.3.3, which sets it before a test kernel.
- Result (runs disp2 to disp5): the DECON keeps its configuration (GLOBAL 0x120 before, command mode), starts (RUN,
  0x113), the TE arrives (~70 Hz, `HW_TE_CNT`), but only one frame starts (`FRAME_COUNT` 1, FRAME_START pending,
  never FRAME_DONE) and the OUTFIFO counter stays 0: no pixels reach the DECON. DSIM stays idle with the lanes in
  stop state; its PHY PLL is on and locked (PLL_CON0 0x1202, STAT0 1). The panel keeps the loader's message.
- Next suspects: the IDMA not fetching (a shadow/SFR update it still needs, or the window to channel mapping), and
  the data path register (DATA_PATH_CONTROL_2) after the stop. The full DECON/DPP/DSIM init from the Samsung CAL
  remains the long-term path.

## 18/12/2026 — Display study of the 4.19 driver (docs/display-exynos990-419.md)

- At the owner's request the 6.18 display work now starts from a study of how the Samsung 4.19 DPU driver drives
  the command-mode DSC panel: `docs/display-exynos990-419.md` (hardware path, register blocks, who owns power,
  clocks and the SysMMU, the per-frame sequence, hibernation, the 17/12 results and the plan).
- Main findings: DSIM owns the DPU power, `aclk` and the SysMMUs (IOVMM on the DSIM device); buffers are IOVA;
  hibernation resets the DECON and puts DSIM in ULPS, and every exit re-runs `dsim_reg_init` and `decon_reg_init`;
  command mode sends one frame per update (trigger unmasked, frame, trigger masked). Leading hypothesis for the
  stuck frame: the IDMA reads stall in a clock-gated (or stale) DPU SysMMU, which 6.18 does not drive.

## 18/12/2026 — HyOS990 kernel needs (docs/hyos990-kernel-needs.md)

- Every kernel interface the HyOS990 HALs, services and modules use (touch `cmd` node, Samsung battery nodes,
  thermal_message, hyperos_perf, Millet, hypsys, mDNIe, CS40L25 timed_output, fingerprint class, sec-nfc, ION,
  NPU, camera/WFD video nodes, boot watchdog/CACHE logs, A/B slot, KernelSU, AF_VSOCK) with the 4.19 provider and
  the 6.18 status (upstream/port/new), the 4.19-only kexec features not to port, and the main risks (graphics
  without ION, touch features, battery policy, EMS boosts, display). README links both new docs.

## 18/12/2026 — Touch study (docs/touch-exynos990.md)

- The S20+ Y79A controller speaks the same protocol family as upstream `s6sy761` (same sense, event and power mode
  commands; device id 0x22 instead of 0x52), so plain touch can start from upstream. Everything HyOS990 uses goes
  through the Samsung `cmd` node and the sponge low power processor: `aot_enable`, `set_low_power_sensitivity`,
  `aod_enable`, `singletap_enable`, `spay`, `fod_enable`, `set_fod_rect`, `set_temperature`, `glove_mode`, and the
  `enabled` node. Plan: upstream base + a minimal sec_cmd-compatible class with only those commands + sponge access.

## 18/12/2026 — CMU_DPU read on the working 4.19 (two hangs, method fixed)

- First load of the HyOS990 diagnostics module (`hyos_dispregs.ko`, on the y2slte 4.19 kernel #32): the screen was
  dozing, `decon_hiber_block_exit` returned 0 but the DPU power domain stayed off ("DPU power off state", DECON0
  state 6), and the first read, CMU_DPU 0x19002000 (a valid gate register), ended in `ITMON: CPU2 / DPU /
  0x19002000 / R / SLVERR` and a hard lockup; only `sysrq b` rebooted the phone.
- So CMU_DPU (0x19000000) lives inside the DPU power domain: nothing in it may be touched before the domain is on.
  The domain status is PMU 0x15860000 + 0x1e84, bit 0 (the CAL `dpu_on` sequence writes `DPU_CONFIGURATION`
  0x1e80 bit 0 and waits for that bit). On 6.18 the power domain must be on before any CMU_DPU, DECON or DSIM access.
- Second load (screen on, status 0x00000001): the module still read whole ranges (0x2000-0x2100, 0x3000-0x3100,
  0x600-0x700, 0x7000-0x7100, 0x1800-0x1900) and the phone locked up hard again with no log kept; the ranges have
  holes that answer with an error. The module now reads only the 51 registers `cal-if/exynos9830/cmucal-sfr.c`
  lists for CMU_DPU plus the 14 `DBG_NFO_QCH_CON_*` words pmucal `dpu_save` reads (0x7050-0x7084). Not run yet.
- Third load (only the 65 listed registers, screen on, PD status 1): no hang. Values on the working 4.19 in
  `docs/data/cmudpu-419-y2slte-20261218.txt`: every DPU gate (DECON, DMA, DPP, WB mux, PPMU, LH, the three
  SysMMU S1/S2 clocks, SYSREG) reads `0x00200000` (CG_VAL=1, MANUAL=0, no automatic gating: clock on); every DPU
  Q-channel reads `0x003f0002` (ENABLE=0, CLOCK_REQ=1: hardware gating off, clock always requested);
  `PLL_CON0_MUX_CLKCMU_DPU_BUS_USER` = 0x10 (MUX_SEL=1: the CMU_TOP clock, not OSCCLK); `DIV_CLK_DPU_BUSP` = 2;
  `CONTROLLER_OPTION` = 0xf1000000; DBG_NFO 0x7054-0x7084 = 4. The 6.18 command line already has
  `clk_ignore_unused pd_ignore_unused`, so unused-clock gating is not the cause there.
- Next: dump the same registers (guarded by the PD status) from the 6.18 kernel and compare.

## 18/12/2026 — 6.18 test cmu1: CMU_DPU identical to the working 4.19

- `hyandssm-exynos990-dispboot` reads the 65 listed CMU_DPU registers (`hyandssm-exynos990-cmudpu.h`, from the 9830
  CAL) before and after the scan-out attempt, only when the DPU power domain is on. Test image
  `test_boot_cmu1.img` (HyOS990 `out/diagnostics/kernel-6.18-test/`, `72d870b2...`) run once through ShitBootloader
  0.3.3 with the DECON configuration kept; the phone came back to HyOS normally.
- After the attempt (`docs/data/cmudpu-618-y2slte-20261218.txt`; the "pre" lines fell out of the 8 KiB console
  record): PD status 1 and all 65 values equal to the working 4.19 (gates 0x00200000, Q-channels 0x003f0002, USER mux
  0x10, CONTROLLER_OPTION 0xf1000000).
- So clocks and the SysMMU clocking are ruled out. With `bgtest` (background colour only, no memory read) also not
  reaching the panel, the problem is in the DECON -> DSC -> DSIM -> panel configuration. Next: compare the DECON and
  DSIM registers of a working 4.19 frame with the 6.18 state, block by block (`decon_reg_init`/`dsim_reg_init`).

## 18/12/2026 — DECON/DSIM comparison with the working 4.19

- 4.19 reference (`docs/data/decon-dsim-419-y2slte-20261218.txt`, HyOS990 module `hyos_dispregs2`, screen on, after
  `decon_hiber_block_exit`): DECON0 0x0000-0x0400, blender 0x1000-0x1200, DSC0/DSC1, the shadows (0x7000, 0x8000,
  0xb000, 0xc000), DSIM0 0x000-0x300, DCPHY 0x000-0x800, IDMA0 and DPP0. The shadows read as after a reset (no frame
  since the hibernation exit), so only the main registers are a valid reference.
- 6.18 (`dispboot` snapshot before touching anything, then compare after the attempt;
  `docs/data/decon-dsim-618-cmp1-20261218.txt`): the main DECON and DSC registers equal 4.19 apart from what dispboot
  writes and the loader's window 5; DSIM equal apart from `DSIM_LINK_STATUS1` = 0x04000000 already before dispboot
  (bit 26 CMD_MODE_STATUS active, transfer count 0: stuck in a command mode transfer the loader cut) and the RXFIFO
  pop at 0x60.
- `disp_ss` 0x19021008 (`DISP_DPU_MIPI_PHY_CON`) is 0x1 on both kernels (D-PHY reset released). Offsets 0x0 and 0x4
  of `disp_ss` answer SLVERR (a read panicked the 4.19 kernel); only 0x8 may be read.
- Test fr1 (`docs/data/decon-dsim-618-fr1-20261218.txt`): `DSIM_SWRST.FUNCRST` (the CAL `dsim_reg_function_reset`,
  state machine only, SFRs kept) takes the DSIM back to idle (link1 0x04000000 -> 0), but once the DECON starts the
  DSIM goes active again and no frame completes (frame counter 0, DECON OUTFIFO empty), also with the background-only
  bgtest. The DECON produces no pixels: its internal state (FIFOs, SRAM, DSC) is probably stuck like the DSIM was.
- Next: a DECON software reset followed by the CAL `decon_reg_init` sequence (or a replay of the main registers), or
  making the loader stop the DECON at a frame boundary instead of mid-frame.
- Tests rs1/rs2 (`docs/data/decon-dsim-618-rs{1,2}-20261218.txt`): DECON software reset (`GLOBAL_CONTROL.SRESET`,
  the CAL `decon_reg_reset`), then the main configuration written back from the 4.19 values (498 words: DECON
  0x0004-0x03fc, blender, DSC0, DSC1; GLOBAL_CONTROL, interrupt/timeout, shadow request, SECURE_CONTROL and counters
  skipped), command mode set again (rs1 forgot it: the reset clears `GLOBAL_CONTROL.OPERATION_MODE`, the DECON ran in
  video mode), then the DSIM function reset and the usual start with the background-only bgtest. Same result: the
  DECON runs (0x113), TE arrives, the DSIM goes active with a zero transfer count, nothing reaches the panel. A stuck
  DECON internal state is ruled out too.
- Note: the dispboot "frames" (0x2a0) and "intpend" (0x04c) samples are not named registers in the 9830 CAL; use
  the CAL interrupt pending and OUTFIFO counter registers in the next round.
- Remaining differences with a working frame: the 4.19 reference was idle (no frame in flight), so the next useful
  4.19 capture is during an update (registers sampled while a frame is being sent), and the per-frame sequence of the
  CAL (`decon_reg_update_req_and_unmask`, `decon_reg_set_trigger`, DSIM `dsim_reg_start`/HS clock) is what 6.18 still
  does differently. Also open: the secure trigger mask `HW_SW_TRIG_CONTROL_SECURE` (0x7c) reads 0x70 on both.

## 18/12/2026 — 6.18: frames reach the DSIM (DPU SysMMU left enabled by the loader)

- Per-frame capture on the working 4.19 (`docs/data/frame-sequence-419-y2slte-20261218.txt`, HyOS990 module
  `hyos_dispregs4`, UI animating): between frames SHADOW_REG_UPDATE_REQ = 0x8000003f is pending, the trigger
  unmasked, DSIM_LINK_STATUS1 = 0x04000000 (that is the normal wait state, not a hang); the TE starts the frame
  (FRAME_COUNT +1), consumes the request, the DECON leaves IDLE (0x133 -> 0x113), the OUTFIFO fills, the DSIM counts
  transfers, the D-PHY goes HS (0x7fc00), then the driver masks the trigger. Windows 0-2 on channels 5, 3, 1
  (DATA_PATH_CONTROL_0 0x111, _1 0x135); window 0 shadow: WIN_CONTROL_0 0x00ff0d02, _1 0x06000600, start 0, end
  0x0c7f059f.
- 6.18 fixes found step by step (`docs/data/display-618-*-20261218.txt`):
  1. pf1: a frame starts only on a TE with an update request pending; dispboot made the request before the DECON
     ran, so it was consumed at the start. Now: DECON running, then SHADOW_REG_UPDATE_REQ = global | windows and the
     trigger unmasked (the CAL `decon_reg_update_req_and_unmask`).
  2. w01/wg2: the background colour alone (no window) never makes a frame; window 0 with the 4.19 geometry starts
     one (FRAME_START pending), but the IDMA stays busy with no data.
  3. mm1: the DPU SysMMUs (0x19100000/0x19110000/0x19120000) arrive with REG_MMU_CTRL 0x5 (CTRL_ENABLE) and
     REG_MMU_CTRL_VM 0x9: translation on, with the loader kernel's page table, which 6.18 has overwritten.
     Writing 0 (CTRL_DISABLE) to both lets the physical framebuffer address through: FRAME_COUNT climbs on every TE
     (0x1a after ~400 ms), INTERRUPT_PENDING 0x3000 (frame start + done), OUTFIFO and DSIM transfer counts move, the
     D-PHY is in HS, and frames keep coming after dispboot stops requesting them.
- **First picture from the 6.18 kernel on the S20+ panel** (owner, test mm1, 18/12/2026): the kernel console text with
  the penguin logo at the top and the red/green/blue/white test band at the bottom. Next: turn dispboot into the real
  display driver (DRM, from the Pixel 6 `google-modules/display` 6.18 driver and the 990 CAL), and decide where the
  SysMMU is put in bypass (this kernel or the ShitBootloader loader before the kexec).

## 18/12/2026 — Stage 1 DRM driver: the 6.18 console on the panel through KMS

- `drivers/gpu/drm/hyandssm/hyandssm_exynos990_drm.c` (branch `exynos990-6.18`, `CONFIG_DRM_HYANDSSM_EXYNOS990`): a
  `drm_simple_display_pipe` driver on DECON0. At probe it repeats the sequence that lit the panel in test mm1 (display
  SysMMUs CTRL_DISABLE, DECON SRESET + the 4.19 main configuration from `hyandssm_exynos990_decon_cfg.h` + command
  mode, DSIM function reset, IDMA/DPP channel 0, window 0 with the 4.19 geometry, DECON start, TE trigger) and keeps
  scanning the S-Boot splash until the first commit. Every commit points IDMA channel 0 at the new GEM DMA buffer and
  requests a frame (SHADOW_REG_UPDATE_REQ global | windows, trigger unmasked); the DECON frame done interrupt (SPI
  253) drives vblank and page flip events. Fixed 1440x3200 mode on a DSI connector, XRGB8888/ARGB8888, fbdev
  emulation; `aperture_remove_conflicting_devices` takes 0xf1000000 over from simpledrm. Device tree node
  `display-controller@19050000` on the y2slte; CMA 128 MiB; `dispboot` off by default.
- Test drm1 (`docs/data/display-618-drm1-20261218.txt`): "DECON0 started, global 0x00000133", "Initialized
  hyandssm-exynos990 1.0.0 for 19050000.display-controller on minor 1", "fb0: hyandssm-exynos frame buffer
  device", userspace reached. Owner: the console with the penguin on the panel as in mm1, without the RGB band
  (that band was painted by dispboot into the splash; the console now draws into the driver's own buffers).
- Not done yet: panel power and commands (it relies on the loader keeping the panel on), brightness, blanking/DPMS,
  more planes, the HW cursor, the SysMMU with real page tables, BTS bandwidth votes. Stage 2 is the port of the
  Samsung DPU DRM driver (Pixel 6 `google-modules/display`, 6.18) with the 990 CAL and the S20+ panel driver.
- Note: the 6.18 config starts from the generic arm64 defconfig (e.g. the Intel e1000/e1000e/igb/igbvf PCI network
  drivers print their banners at boot); trimming it to the Exynos 990 is pending.

## 18/12/2026 — DSI host and the S6E3HAB panel: DRM blanks and unblanks the screen

- The S20+ panel is a Samsung S6E3HAB ("hubble2", 1440x3200 with DSC; `panel-lookup` of the Samsung y2s device
  tree), driven on 4.19 by the Samsung MCD panel framework (`drivers/video/fbdev/exynos/panel/s6e3hab`).
- `hyandssm-exynos990` DRM driver: `mipi_dsi_host` on the DSIM command FIFOs (`DSIM_CMD_CONFIG.PKT_GO_EN` on,
  payload words in `DSIM_PAYLOAD` 0x5c, header in `DSIM_PKTHDR` 0x58, packet go off, poll `DSIM_FIFOCTRL` empty
  bits 8/10 for up to 50 ms; writes only). The panel is a DSI child node (`panel@0`, `samsung,s6e3hab`) looked up
  lazily; pipe enable runs `drm_panel_prepare` + `drm_panel_enable`, pipe disable `drm_panel_disable` +
  `drm_panel_unprepare`.
- `panel-samsung-s6e3hab` (new, `drivers/gpu/drm/panel`): prepare = sleep out + 20 ms, enable = display on,
  disable = display off, unprepare = sleep in + 120 ms, each inside the level 1 key (9F A5 A5 / 9F 5A 5A), bytes
  and delays from `s6e3hab_hubble2_a3_s0_panel.h`.
- Test pnl1 (`docs/data/display-618-pnl1-20261218.txt`): the test /init blanks fb0 (DPMS off) 4 s after start and
  unblanks it 3 s later. Owner: the console appeared, went dark, came back. No DSI command error in the log.
- Next for the panel: power rails and reset (the 6.18 kernel has no S2MPS19 PMIC driver yet), the full init
  sequence from cold, DSC PPS, brightness (the S6E3HAB dims through gamma/AOR/ELVSS tables, the MCD dimming
  code), DSI reads (panel id), AOD.

## 19/12/2026 — DSI reads, and brightness from the factory tables on the panel

- **DSI reads** (`hdpu_dsi_read_reply`): the header gets the bus turnaround bit (24), then wait for
  `DSIM_INTSRC.RX_DATA_DONE` (0x50 bit 18) and parse `DSIM_RXFIFO` (0x60). Run `dsiread`: panel id `81 11 04`,
  the value 4.19 gives in `/sys/class/lcd/panel/window_type`.
- **Where the brightness comes from**: 4.19 logs `dim:flash`. The factory writes the gamma, AOR, VINT, ELVSS and IRC
  values of each single panel in a 1 MiB SPI flash on the panel (Winbond, id `ef 60 14`, Samsung `spi_20`: clock
  gpm4-0, MOSI gpm5-0, MISO gpm6-0, CS gpm7-0), so the 1,700-line Samsung dimming calculation is not needed. Partitions:
  60 Hz normal at 0xf0000, 120 Hz at 0xf3000, 60 Hz high speed at 0xf6000. Data 7,392 bytes, 16-bit byte sum
  (big endian) at +0x26b4, magic 1 after it. Rows go from the brightest level to the dimmest.
- `panel-samsung-s6e3hab`: an SPI driver (`samsung,s6e3hab-flash`, on `spi-gpio`, so no USI or clock driver) reads the
  60 Hz partition once (356 ms) with command 0x03 only. **Never write to this flash**: the data is unique to each
  panel. Without a good checksum no brightness command is sent. Backlight `panel`, 0 to 25500 (Samsung scale without
  high brightness, 2 to 420 nit); each write sends CA gamma, B1 AOR, 6A DBV, F4 VINT, 92 IRC, B5 ELVSS and F7 0F inside the
  level 2 key, interpolated between levels as the Samsung code does.
- Run `bright`: checksum `27bf/27bf`, the same as `gamma_flash` on 4.19; levels 700, 5000, 12800 and 25500 sent without
  DSI errors. What the panel showed still has to be confirmed by the owner.
- Open: the first backlight enable runs before the flash is read (-19, ignored), so the bootloader level stays until the
  first write. Not done: high brightness (up to 800 nit), ACL, panel temperature (25 °C and the "over zero" ELVSS column are
  fixed), 120 Hz tables, power rails and reset, full init from cold, DSC PPS, AOD.

## 26/12/2026 — USB serial shell on the 6.18 kernel (test usb1)

- Reason: the owner asked to go on with the 6.18 through USB, so the kernel can be inspected live from the PC
  instead of one ramoops log per reboot.
- Branch `exynos990-6.18`, commit `09f4b0b5e`:
  - `exynos990-y2slte.dts`: `usbdrd` (DWC3 glue, dummy 1.0/3.3 V supplies until there is a PMIC driver), `usbdrd_dwc3`
    peripheral at high speed, `usbdrd_phy` on (upstream Exynos 990 USB DRD PHY); the cluster 0 watchdog is enabled again.
  - Config: DWC3 + `USB_DWC3_EXYNOS`, `PHY_EXYNOS5_USBDRD` (needs `TYPEC=y`: it depends on `TYPEC || !TYPEC`, so
    `TYPEC=m` made it a module, and only `make Image` runs), configfs ACM/serial/FFS gadget, S3C2410 watchdog with
    `WATCHDOG_HANDLE_BOOT_ENABLED` and `s3c2410_wdt.tmr_atboot=1` on the command line: the driver keeps the watchdog the
    loader leaves armed (30 s) running and the watchdog core feeds it, so a hang still resets the phone.
  - `hyandssm/test-init/usbshell.sh` (new): started by the test /init when the initramfs has it and busybox. configfs
    gadget `1d6b:0104` with `acm.usb0`, a busybox shell on `/dev/ttyGS0` started again when it exits. Safety (worn power
    button): reboot when no host configures the gadget in 120 s; a session lasts 30 min, `touch /tmp/keep` adds 10 min.
  - `hyandssm/build.sh`: `--busybox FILE`, `--no-usb-shell`; by default Debian trixie `busybox-static` 1.37.0 arm64
    (GPL-2.0), checked by SHA-256. `hyandssm/tools/usbshell.ps1` (new): finds the COM port by VID/PID on Windows and
    runs a command with an end marker.
  - `.github/workflows/hyandssm.yml` (new): builds Image, DTB, /init and the initramfs on push and on request; artifact
    per commit.
- Build: Actions run 51977634613 (Image size field 25,559,040, under the loader limit). Test image: HyOS990
  `scripts/bootimg.sh boot-repack` of the 0.4.4 `boot_slot.img` with this Image, DTB and initramfs, HyOS990
  `out/diagnostics/kernel-6.18-test/usb1/test_boot_usb1.img` (`6f23c553…`), one-shot through ShitBootloader 0.3.6.
- Test usb1 (26/12/2026, y2slte): **works**. Windows showed "USB Serial Device (COM12)" (inbox CDC ACM driver, serial
  `6.18.39-HYANDSSM+`) 25 s after `adb reboot`; the gadget was bound at 1.84 s and configured by the host at 3.86 s
  of kernel time. Live: UDC `10e00000.usb` configured at high speed, no deferred probe, 8 CPUs, 7.5 GB, watchdog
  started at 1.62 s and fed (uptime passed 54 s), DECON, DSI panel, CMUs, pinctrl, chipid, PMU, ramoops bound. Only
  errors: `exynos-clkout` probe -22 and the known backlight -19. `reboot -f` from the shell went back to HyOS990
  (loader: normal boot, slot state untouched). Log: `docs/data/usb-618-usb1-20261226.txt`.
- After the test (branch `exynos990-6.18`, not run yet): the shell opens with `stty cols 4000` (the line editor wrapped
  the echo of a long command at 80 columns, so `usbshell.ps1` could not drop it), and `build.sh` no longer prints a
  `sha256sum` error before the first busybox download.
- Next: USB 3 (the PHY's SuperSpeed side and `maximum-speed`), `adb` through FunctionFS (`USB_CONFIGFS_F_FS` is in) for
  file transfer, watchdog sysfs, and using the shell for the open display and touch work.

## 26/12/2026 — SuperSpeed through the Exynos 990 USBDP combo PHY (built, not run yet)

- Reason: the owner asked to go on with USB 3 after the serial shell (test usb1).
- Finding: the upstream `phy-exynos5-usbdrd` drives only the USB 2.0 (UTMI) side of the 990. The 990 SuperSpeed PHY
  is Samsung's USBDP gen2 combo PHY (4.19: `phy-exynos-usbdrd.c` + CAL `phy-exynos-usbdp-gen2-v2.c`, sub PHY version
  0x400), the same family as the gs101 one upstream already drives ("usbdp_g2_v4"): the same steps (PMA ready, AUX off,
  PMA and PCS defaults, lane mux by orientation, reset release, PLL and CDR lock) and the same register offsets and
  fields, checked one by one (control 0x04/0x20/0x48, PMA CMN 0x0020/0x02e0/0x0700, TRSV 0x0f0c/0x1f0c/0x104c/0x204c,
  PCS 0x010c-0x0410).
- Branch `exynos990-6.18`, commit `adbda552d` (and `188e751bc`):
  - `phy-exynos5-usbdrd.c`: `phy_cfg_exynos990` with the PIPE3 PHY on the gs101 sequence, the 990 tables and the
    post-lock "squelch off in U3" (upstream defines a POSTLOCK table for gs101 but never applies it); PHY init releases
    the PMU isolation first (the PMA registers need it), at `EXYNOS990_PHY_CTRL_USBDP` 0x704 (`pmu_offset_dp` of the
    Samsung tree). The tables were generated by running the Samsung CAL (`pma_default_sfr_update`, `set_pcs`; EVT1,
    subrevision 1, our chips report REV 0x11) on simulated registers: 110 PMA and 13 PCS writes, mask = the bits each
    step touches. One Samsung comment (0x0420 = 0x77) disagrees with the header fields the code uses (bits 5:3, 2:0);
    the code is what ran on the phones. The y2s board tunes are all 0xffffffff (default) and the Gen2 link settings of
    `tune_late` are left out (Samsung forces Gen1).
  - Orientation: no MAX77705 Type-C driver yet, so an optional `orientation-gpios` input (gpm26-0, the CC direction
    output the Samsung tree reads as `phy,gpio_phy_port`; 0 = USB on lanes 0/1) is read when the PIPE3 PHY starts.
    A cable flipped later needs a new PHY init (in practice a reboot) until there is a Type-C driver.
  - `exynos990.dtsi`: PHY regions `phy`/`pcs` (0x10af0000)/`pma` (0x10ae0000) and the `scl_pclk`/`pcs_pclk` APB gates;
    the DWC3 gets `usb3-phy`. Binding `samsung,usb3-drd-phy.yaml` updated. y2slte: `maximum-speed = "super-speed"`,
    `snps,dis_u3_susphy_quirk`.
  - `usbshell.sh`: binds at SuperSpeed and, if no host configures the gadget in 40 s, again at high speed.
  - `188e751bc`: `hyandssm/build.sh` had lost its exec bit when edited from Windows (`c1a99d2a6`, CI exit 126); mode
    restored and the workflow now runs it with `bash`.
- Checks: the y2slte DTB built locally (Clang 21 tree, nodes as above); Actions run 52003142655 built the Image with no
  warning in the PHY driver. Test image HyOS990 `out/diagnostics/kernel-6.18-test/usb2/test_boot_usb2.img`
  (`88fdfa55…`). Not run on the device.
- Device limit: this PC's port is on an Intel USB 3.1 xHCI, but even the Samsung 4.19 kernel links at high speed here,
  so the cable (the S20+ one is USB 2) cannot carry SuperSpeed. The owner will get a USB 3 cable; until then a run can
  only show that the PIPE3 PHY starts and its PLL locks (the CDR lock needs a SuperSpeed partner) and that the gadget
  falls back to high speed.
- Test usb2 (26/12/2026, y2slte, the USB 2 cable; owner's request): the PIPE3 PHY started with the kernel: orientation
  GPIO read 1 (flipped), no PLL or CDR lock timeout (the CDR check passes without a SuperSpeed partner: in PLL mode it
  locks to the reference), and the gadget connected at once at high speed (the host saw no SuperSpeed lines, so the
  40 s fallback was not needed). USB 2 kept working with the PIPE3 PHY on.
- The run ended in a panic caused by the probing, not by the driver: `devmem` reads of the PHY blocks after init
  (their APB clocks are gated by then; the PHY control region returned the same 0x03010241 at three offsets) and the
  read of PMA 0x02e0 hung the HSI0 bus, so the next DWC3 access aborted (synchronous external abort, panic, the loader
  saved the console and started HyOS990). Do not read the PHY, PMA or PCS with devmem after init. Commit `143a6f65b`
  (`[skip ci]`, not built yet) logs the PLL (CMN_REG01C0) and CDR (TRSV_REG03C3/07C3) registers during init instead,
  while the clocks are on. Log: `docs/data/usb-618-usb2-20261226.txt`.
- Next: a USB 3 cable (the owner is getting one), a build of `143a6f65b`, and a run in each cable orientation.

## 26/12/2026 — adb over FunctionFS on the 6.18 test /init (test usb3: works)

- Reason: the owner asked for adb through FunctionFS, for file transfer and a better shell than the serial one.
- Branch `exynos990-6.18`, commit `e021f6e82`:
  - `hyandssm/test-init/usbshell.sh`: when the initramfs has `/system/bin/adbd`, the gadget gets an `ffs.adb` function
    next to the serial `acm.usb0` (which stays as the way in); FunctionFS is mounted at `/dev/usb-ffs/adb`, devpts at
    `/dev/pts`, the property area is copied to `/dev/__properties__`, adbd starts before the UDC is bound (FunctionFS
    needs its descriptors first; without them in 10 s, the adb function is removed and the serial shell goes on
    alone). MS OS descriptors are on and `bcdDevice` is 0x0618: Windows reads them once per VID/PID/bcdDevice, and with
    them binds WinUSB to the adb interface (adbd sends the WINUSB compatible ID and the Android interface GUID).
  - `hyandssm/tools/adbd_bundle.sh --out DIR`: makes the overlay `adbd.cpio` from a running Android phone through adb
    and su: adbd of the com.android.adbd APEX, the bionic linker and the 16 libraries it loads, resolved on the phone
    with toybox readelf in the linker's order and checked by SHA-256, in `/system/bin` and `/system/lib64` (the
    linker's default paths, no linker configuration). Appended to the test initramfs (`cat initramfs.cpio adbd.cpio`;
    the kernel unpacks both). Nothing from Android goes into the repository or the CI artifacts.
  - `hyandssm/tools/prop_area.c`: writes a bionic property area in the single-file ("pre-split") layout that bionic
    maps when `/dev/__properties__` is a regular file (no Android init or property service): `ro.secure=0`,
    `ro.debuggable=1`, `ro.adb.secure=0`, `service.adb.root=1`, the product names. Checked first on HyOS990 0.4.4: in a
    private mount namespace with its own /dev (busybox `--make-rprivate`, checked not shared before mounting),
    bionic's `getprop` read each property and listed them all; the system's properties were untouched.
- Test usb3 (26/12/2026, y2slte, USB 2 cable, owner's request; image HyOS990
  `out/diagnostics/kernel-6.18-test/usb3/test_boot_usb3.img`, `7c8e365a…`, ramdisk 13.9 MB in the loader's free range
  from 0x99800000): **works**. Windows: "ADB Interface" (WinUSB, no driver install) next to COM12; `adb devices -l`:
  `6.18.39-hyandssm+ device product:hyandssm model:SM_G985F device:y2slte`. `adb shell` as uid 0 (busybox sh), PTY with
  `-tt`, push 64 MB at 32.2 MB/s and pull at 38.9 MB/s (near the high speed limit), SHA-256 identical; the serial shell
  answered at the same time. `adb shell 'sync; reboot -f'` went back to HyOS990 (`adb reboot` needs Android's init).
  The PIPE3 log of `143a6f65b`: PLL `0xc6` (LCPLL lock and AFC done) and CDR `0xf` (all four lock bits), orientation 1.
  adbd logs to `/tmp/adbd.log`. Log: `docs/data/usb-618-usb3-20261226.txt`.
- How to use: build the overlay with the phone on HyOS990 (`ADB=/mnt/c/Windows/ADB/adb.exe
  hyandssm/tools/adbd_bundle.sh --out DIR` from WSL), append it to the CI `initramfs.cpio`, repack the test boot.img
  (HyOS990 `scripts/bootimg.sh boot-repack`), copy it to `/cache/shitbootloader/test_boot.img`, reboot; then plain
  `adb -s 6.18.39-hyandssm+ ...`. Remake the overlay when HyOS990 updates adbd.

## 26/12/2026 — Touch on the 6.18 kernel (test touch1: works)

- Reason: the owner asked to go on with the touch (plan step 1 of `docs/touch-exynos990.md`: upstream `s6sy761` with
  the Y79A differences and this board's power).
- Read from the running Samsung 4.19 device tree of our SM-G985F (`/proc/device-tree`): the controller is at 0x48 on the
  HSI2C at 0x108d0000 (gpp5-6 SCL, gpp5-7 SDA), interrupt gpa1-0 level low; its supplies `tsp_io` (1.8 V) and
  `tsp_avdd` (3.0 V) are LDO2 and LDO3 of the S2DOS05 display/touch power IC at 0x60 on the HSI2C at 0x10590000
  (gpp1-0 SCL, gpp1-1 SDA). The Samsung Y79A driver differs from upstream S6SY761 in 16-byte events (the first 8 bytes
  share the layout), a 5-bit left event count, the device id command 0x22 (0x52 is `READ_ID` there) and the software
  reset 0x12; panel info (0x23) has the same layout.
- Branch `exynos990-6.18`, commit `497a7691a`:
  - `s6sy761.c`: per-variant data (`event_size`, `left_events_mask`, `devid_cmd`, `sw_reset_cmd`) and a
    `samsung,s6sy79a` compatible (binding updated). When the supplies were already on and no boot event comes, the Y79A
    variant sends the software reset and waits up to 2 s for the boot event, as Samsung's `sec_ts_sw_reset`. The probe
    logs the device id, resolution and TX channels.
  - y2slte DT: the S2DOS05 (upstream `s2dos05` regulator and `sec` MFD, no interrupt) with only `ldo2`/`ldo3`; the panel
    rails (buck, ldo1, ldo4, elvss) have no node, so the regulator core never changes them. Both buses through
    `i2c-gpio` on the HSI2C pins (no upstream Exynos 990 HSI2C/USI driver yet). Config: `I2C_GPIO`,
    `REGULATOR_S2DOS05`, `TOUCHSCREEN_S6SY761`.
- Test touch1 (26/12/2026, owner holding the phone; image HyOS990 `out/diagnostics/kernel-6.18-test/touch1/`
  `test_boot_touch1.img`, `ba7e6e7d…`, with the adbd overlay): **works**. Probe at 1.53 s: device id 0x4537, 4096x4096,
  17 TX channels, `/dev/input/event0`; the boot event came at power on, no software reset needed. 25 s of events while
  the owner touched: X 0..4095, Y 367..3982 (edges not reached), 80 touches, up to 3 fingers at once, 83 Hz with a
  finger down, no read error. `reboot -f` back to HyOS990. Log: `docs/data/touch-618-touch1-20261226.txt`.
- Open: the report rate (83 Hz; the Samsung tree has `sync-reportrate-120`; the i2c-gpio transfers may limit it), the
  upstream "axis have not been set" warning (only MT axes), the hardware HSI2C (USI) driver, then plan steps 2-4
  (`/sys/class/sec/tsp` commands for the HyOS990 HALs, sponge low power and gestures, firmware update).

## 26/12/2026 — Touch report rate: it follows the panel (test touch2)

- Reason: the owner asked for the touch at 120 Hz after touch1.
- touch1 re-read: the "83 Hz" was a measuring error. Upstream `s6sy761` calls `input_sync` once per finger event, so a
  multi-finger frame gives several SYN reports; grouping SYNs within 2 ms as one frame, 865 of 1,039 intervals are
  16-17 ms: the controller reports at **60 Hz** and loses no frame (i2c-gpio is not the limit).
- Samsung's Y79A driver has a factory/sec_cmd command `set_scan_rate` (0x94, two bytes; its comment: byte 0 "Game Mode
  with 240Hz scan rate", byte 1 "Vsync mode" 0 normal 60, 1 HS60, 2 HS120, 3 VSYNC 48, 4 VSYNC 96). Nothing in HyOS990
  calls it, and Samsung's `sync-reportrate-120` is only a feature flag reported to userspace. The 240 Hz is a touch
  sampling rate in that comment, not a display rate (the S20+ panel tops at 120 Hz); not checked beyond this test.
- Test touch2 (26/12/2026, owner holding the phone; touch1 image, commands from `adb shell` with busybox `i2ctransfer`
  on `/dev/i2c-1`): 0x94 reads `00 00` at boot; HS120 (`00 02`) and game mode (`01 02`) were accepted and read back, but
  the frame intervals stayed at 16-17 ms in both (59 and 60 Hz). Restored to `00 00` before `reboot -f`; HyOS990 0.4.4
  came back (failures 0). Log: `docs/data/touch-618-touch2-20261226.txt`.
- Conclusion: the controller paces its reports on the panel (the "vsync mode" byte only tells it which panel mode to
  expect); with the 6.18 panel at 60 Hz the touch reports at 60 Hz. A 120 Hz touch needs the panel at 120 Hz, which on
  the S20+ is the FHD+ mode (the Samsung HWC lists 120 Hz only at 1080/720 wide; see HyOS990
  `docs/surfaceflinger-refresh-rates.md`).
- Confirmed on HyOS990 0.4.4 the same day (no 6.18 boot): with the display at 1080x2400 120 Hz, the Samsung 4.19 driver
  reported 61 of 64 frame intervals at 8-9 ms (117 Hz mean; a short swipe, 66 frames). The touch follows the panel
  rate on both kernels, so the 6.18 touch gets 120 Hz with the panel's FHD+ 120 Hz mode (display work).

## 26/12/2026 — Panel in FHD+ 120 Hz, and the touch sync (test fhd1)

- Reason: the owner asked for the panel's FHD+ 120 Hz mode on the 6.18 (the S20+ allows 120 Hz only at FHD+/HD;
  touch2 showed the touch follows the panel).
- `drivers/gpu/drm/hyandssm/hyandssm_exynos990_fhd120.h` and `hyandssm_exynos990_drm.c` (`4010b534e`): module
  parameter `fhd120` (on in the config's command line, `hyandssm_exynos990_drm.fhd120=1`). In `hdpu_hw_init`, after the
  DSIM function reset and with the DECON stopped, `hdpu_fhd120_switch` does what `dpu_set_mres_config` of the Samsung
  driver does: the panel display-mode sequence of `osc_96_5m_display_mode_cmdtbl` (panel id `81 11 04` → index 2,
  `hubble2_a3_s0_default_osc_96_5m_rev03`: keys, DSC on with the DSU mode 2 PPS, CASET/PASET 1080x2400, scaler BA,
  the gpara (`B0 <offset> <cmd>`) writes of F2/F3/F6/CB, `60 20` for 120 Hz HS, F7 latch), then the DSIM and DECON
  multi-resolution register deltas. The panel's display scaler (DSU) takes 1080x2400 and scales to 1440x3200.
- The deltas come from a host harness: the Samsung CAL functions (`dsim_reg_set_mres`, `decon_reg_set_mres` and their
  helpers) compiled over simulated registers loaded from the 4.19 capture (`docs/data/decon-dsim-419-y2slte-20261218.txt`).
  Replaying WQHD changes nothing (model checked); FHD gives 5 DECON, 7 per DSC encoder and 5 DSIM registers. The panel
  PPS matches the DECON DSC fields. The IDMA, DPP, window and DRM mode follow `h->width/height`; the mode clock is
  w × h × 120 / 1000.
- Test fhd1 (26/12/2026, owner holding the phone; `test_boot_fhd1.img`, kernel `4010b534e`, Actions run 52013891714,
  no compiler warning): `panel, DSIM and DECON switched to 1080x2400 at 120 Hz`; DECON FRAME_COUNT and HW_TE_CNT both
  +243 in 2.01 s (**120.9 frames/s**). Log: `docs/data/display-618-fhd1-20261226.txt`.
- **Touch sync found**: with the panel at 120 Hz the touch still reported at 60 Hz (16-17 ms). The Samsung touch
  driver sends `0x97` (fps, LFD max, LFD min; the S6E3HAB has no LFD, so `120 0 0`) on every panel mode change: sent by
  hand, no change. The Samsung panel init table sends **TSP_HSYNC** `B9 01 C0 81 09 00 00 00 11 03` (level 2 key),
  which the bootloader does not: sent by hand through the DSIM command FIFO (devmem on DSIM `0x190c0000`: CMD_CONFIG
  PKT_GO_EN, payload words, header, PKT_GO_EN off), the touch went to **120 Hz** (2,469 of 2,473 intervals 8-9 ms, IRQ
  121/s), and stayed there with `0x97` set back to 60. The controller free-runs at 60 Hz without the panel's sync.
- `panel-samsung-s6e3hab` (`149213dca`): `prepare` sends TSP_HSYNC after sleep out, as the Samsung init does (the
  DRM driver calls prepare before each enable, boot included). Test fhd2 the same day (run 52015968803, nothing sent
  by hand): 1,011 of 1,077 touch intervals at 8-9 ms, IRQ ~122/s while swiping, panel 121 frames/s, no DSI error;
  HyOS990 0.4.4 came back (failures 0).
- Back to HyOS990 0.4.4 with `reboot -f` (failures 0). What the screen looked like at FHD+ (picture, brightness) still
  needs the owner's word: brightness still uses the 60 Hz normal speed flash tables (0xf0000); the 120 Hz tables at
  0xf3000 are not used yet.
- Tooling: the uutils `od` 0.10.0 of Ubuntu 26.04 breaks its lines at every 8192-byte read, so `od -w24` records go out
  of line after the first 8 KiB; the histogram script regroups the bytes into 24-byte records in awk instead. The
  touch1/touch2 numbers above were made with GNU od and are unaffected (rechecked).
- Next: the 120 Hz brightness tables (flash 0xf3000,
  `set_bl_param_seq`); a runtime mode switch (60/120, WQHD) instead of the boot parameter.
