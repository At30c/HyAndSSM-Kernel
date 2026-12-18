# HyAndSSM-Kernel

A newer Linux kernel for the Samsung Exynos 990 (Galaxy S20, S20+, S20 Ultra, Note20 series),
shared by two projects of the same owner:

- **HyOS990**: HyperOS port to the Galaxy S20+.
- **ShitStockModOrSomething**: One UI port (UN1CA-based) for the Exynos 990 family.

Today both run Samsung's 4.19 kernel lineage. The goal is a 6.18 kernel (Google's
`android17-6.18` Android Common Kernel) with Samsung's Exynos 990 drivers ported forward, keeping
the interfaces the stock vendor uses, so both projects can run on it. Each project adds only its
own patches on top.

Status: study only (read-only, nothing built). Documents:

- [docs/kernel-modern-study.md](docs/kernel-modern-study.md): feasibility study, decisions, sources and credits.
- [docs/driver-inventory.md](docs/driver-inventory.md): every Exynos 990 block, its 4.19 size and its 6.18 base.
- [docs/vendor-interfaces.md](docs/vendor-interfaces.md): the kernel interfaces the vendor uses.
- [docs/hyos990-kernel-needs.md](docs/hyos990-kernel-needs.md): what the HyOS990 HALs and services need from the kernel, and the 6.18 status of each.
- [docs/display-exynos990-419.md](docs/display-exynos990-419.md): how the Samsung 4.19 driver drives the panel; plan for the 6.18 display.
- [docs/touch-exynos990.md](docs/touch-exynos990.md): the Samsung sec_ts touch driver, what HyOS990 uses and the 6.18 plan.
- `docs/data/`: the raw lists behind the inventory.

## Rules

- Third-party work is always credited: author, origin and license, in the file header, the commit
  and the credits table of the study. Reused files keep their original copyright headers.
- Code, comments, commit messages and documentation are in English.
- Kernel code here is GPL-2.0 like the kernel it comes from.
