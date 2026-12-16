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
