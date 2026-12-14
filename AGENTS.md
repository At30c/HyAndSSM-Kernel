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
