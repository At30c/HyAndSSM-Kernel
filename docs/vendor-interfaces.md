# Kernel interfaces the vendor uses

Written 16/12/2026. Every `/dev`, `/sys` and `/proc` path found in the binaries, libraries and rc files
of the HyOS990 vendor (LineageOS 24.0 y2s with Samsung blobs, `out/port/y2slte-lineage/fs/vendor`),
grouped by block. These are the kernel interfaces a 6.18 kernel must keep (same node names, same
ioctls, same sysfs attributes) for the vendor to work unchanged. Full list (2,242 file/path pairs):
`docs/data/vendor-kernel-paths-lineage.txt`.

Limits: found with `strings`, so paths built at run time from pieces are missed, and a path in a
binary is not proof it is used. The stock Samsung vendor is compared at the end of this file.

## By block

| Block | Device nodes | sysfs | Users |
|---|---|---|---|
| Camera (Pablo ISP) | `/dev/video100`–`video180` (sensor, ischain, PDP...), `video194`–`197`, `video210`–`254`, `v4l-subdev0`–`32`, `/dev/caminfo`, `/dev/camlog`, `/dev/metis` | `/sys/class/camera/{rear,front,ois,flash,secure}` (203 paths), `/sys/devices/svc/Camera`, `/sys/module/camera` | `libexynoscamera3.so`, `libexynosv4l2.so`, `libcameraopt.so`, camera HAL init |
| Scaler (MSCL) | `/dev/video50`, `/dev/scaler_ext`, `/dev/m2m1shot_scaler0` | | `libacryl.so`, `libhwjpeg.so`, `libgiantmscl.so`, our `libmicamera_adapter.so` and `hyos_micam_service` |
| JPEG, JSQZ | `/dev/video12`, `video13`, `/dev/jsqz`, `/dev/m2m1shot_jpeg` | | `libhwjpeg.so`, `libhwjsqz.so` |
| MFC | `/dev/video6`, `/dev/video7`, `/dev/mfc_throughput*` (PM QoS) | | OMX (`libExynosOMX_*`), our Wi-Fi Display service |
| G2D | `/dev/g2d`, `/dev/fimg2d` | `/sys/module/g2d_task` | `libacryl.so` |
| Display | `/dev/graphics/fb0`–`fb2`, `/dev/dri/card0`, `/dev/mafpc`, `/dev/self_display`, `/dev/poc` | `/sys/devices/platform/19050000.decon_f/{vsync,psr_info,hiber_exit}`, `19060000.decon_s`, `19070000.decon_t`, `/sys/class/lcd/panel` (46), `/sys/class/mdnie/mdnie` (18), `/sys/class/backlight/panel` | `libexynosdisplay.so` (fbdev and DRM backends), `gralloc.default.so`, health HAL, our DisplayFeature HAL (mDNIe) |
| GPU | `/dev/mali0`, `/dev/gpu_freq_{min,max}` | `/sys/devices/platform/18500000.mali`, `/sys/kernel/gpu` | `libGLES_mali.so` r38p1 |
| Buffers | `/dev/ion`, `/dev/dma_heap/*`, `/dev/dmabuf_container`, `/dev/ionfd2phys` | | `libion_exynos.so`, `libdmabufheap.so`, `libion.so`, `libacryl.so`, `libeden_osal.so`, our WFD service |
| Audio | `/dev/snd/*`, `/dev/seiren`, `/dev/vts_fio_dev` | `/sys/devices/platform/18c50000.abox` (9), `/sys/class/audio/amp`, `/sys/class/cirrus/{cirrus_cal,cirrus_bd,cirrus_pwr}` | `libtinyalsa*.so`, `libaudioproxy.so`, `sound_trigger.primary.universal990.so` |
| Vibrator | | `/sys/class/timed_output/vibrator` (28), cirrus nodes | our vibrator HAL |
| Modem | `/dev/umts_boot0`, `umts_ipc0/1`, `umts_rfs0`, `umts_ramdump0`, `umts_router`, `umts_csd`, `umts_dm0`, `nr_boot0`, `nr_rfs0`, `nr_ramdump0`, `mbin0/1`, `modem_br`, `ramdump_memshare`, `drb`, `dit2`, `smd4`, `ipc`, `linkforward` | `/sys/devices/platform/cpif`, `/sys/module/modem_ctrl_s5100` | `cbd`, `libsec-ril-impl.so`, tether offload HAL |
| Wi-Fi, Bluetooth | `/dev/rfkill`, `/dev/btpower`, `/dev/ttySAC1` | `/sys/module/dhd`, `/sys/module/wlan`, `/sys/class/rfkill`, `/sys/bus/pci/devices` | `wpa_supplicant`, `hostapd`, `libbt-vendor.so` |
| GNSS | `/dev/bbd_control`, `bbd_packet`, `bbd_patch`, `bbd_reliable`, `bbd_sensor`, `bbd_sio`, `bbd_urgent_patch`, `/dev/ttyBCM` | `/sys/devices/platform/bbd.0` (12) | `lhd`, `gpsd` |
| Sensors | `/dev/ssp_sensorhub`, `/dev/ssp_data_injection`, `/dev/batch_io`, `/dev/iio:device*` | `/sys/class/sensors/*` (207: grip, proximity, light, accel, gyro, magnetic, barometer, hidden_hole, flicker), `/sys/bus/iio/devices` | `sensors.sensorhub.so`, `sensors.grip.so`, `sensors.flicker.so` |
| Touch, pen, keys | `/dev/tspio`, `/dev/tsp_data`, `/dev/input/*`, `/dev/uinput` | `/sys/class/sec/{tsp,tsp1,tsp2,sec_epen,sec_key,sec_sidekey,ss_touch}`, `/sys/class/input_booster` | touch rc, our D2TW/FOD code, fingerprint HAL (uinput) |
| Fingerprint | `/dev/qbt2000_fd`, `/dev/qbt2000_ipc`, `/dev/goodix_fp`, `/dev/vfsspi`, `/dev/esfp0` | `/sys/class/fingerprint/fingerprint` | `libbauthserver.so`, fingerprint HAL |
| NFC, eSE | `/dev/sec-nfc`, `/dev/p61`, `/dev/p3`, `/dev/st21nfc`, `/dev/st54spi`, `/dev/gto` | `/sys/class/nfc_sec`, `/sys/class/nfc` | NFC and Secure Element HALs |
| TEEGRIS | `/dev/tzdev`, `/dev/tziwsock`, `/dev/tziwshmem`, `/dev/tzirs`, `/dev/tuihw`, `/dev/nwfsdev` | | `tzdaemon`, `libteecl.so` |
| Keymaster StrongBox (SSP secure processor) | `/dev/ssp` | | `libkeymaster_helper.so`, StrongBox keymaster |
| NPU, DSP | `/dev/vertex10`, `vertex0/1`, `/dev/dsp` | `/sys/devices/platform/npu_exynos`, `/sys/devices/platform/npu` | EDEN runtime (`libeden_ud_npu.so`) |
| Battery, charging, USB-C | `/dev/batt_misc`, `/dev/ccic_misc`, `/dev/android_ssusbcon`, `/dev/usb_mtp_gadget` | `/sys/class/power_supply/battery` (176), `sec_auth`, `/sys/class/sec/{ccic,switch,ap_pmic,sec_hw_param,sdcard}`, `/sys/class/usb_notify`, `/sys/class/typec`, `/sys/class/android_usb` | health HAL, init |
| Performance, PM QoS | `/dev/cluster{0,1,2}_freq_{min,max}`, `/dev/cpu_online_{min,max}`, `/dev/bus_throughput*`, `/dev/device_throughput*`, `/dev/npu_throughput*`, `/dev/exynos-migov`, `/dev/is_game`, `/dev/mode`, `/dev/hyperos_perf` | `/sys/kernel/ems`, `/sys/power/{cpufreq_max_limit,cpufreq_min_limit,cpuhp,cstate_control}`, `/sys/devices/platform/17000010.devfreq_mif`, `/sys/kernel/gmc` | init (Samsung boosts), Power HAL, our perf HAL |
| Thermal | `/dev/thermal` (links) | `/sys/class/thermal/*`, `/sys/class/thermal/thermal_message` | Pixel thermal HAL, our `thermal_message` users |
| Debug | `/dev/kmsg` | `/sys/module/sec_debug/parameters`, `/sys/fs/pstore` | init |
| Cgroups, binder | `/dev/cpuset`, `/dev/stune`, `/dev/freezer`, `/dev/cpuctl`, `/dev/binderfs` | | init (stune is 4.19-only: schedtune does not exist on 6.18, uclamp replaces it) |

## The stock Samsung vendor (ShitStockModOrSomething)

Scanned 16/12/2026 the same way: the vendor of SM-G986B DBT G986BXXSNHYB1 (Android 13), downloaded with
samloader and extracted without root into HyOS990's `out/downloads/samsung-study/` (2,527 file/path
pairs: `docs/data/vendor-kernel-paths-stock.txt`). After folding paths to the same depth, the
LineageOS vendor references 534 distinct nodes and the stock one 529; 88 are used only by the stock
vendor:

| Area | Stock-only nodes |
|---|---|
| Samsung logs and statistics | `/proc/sec_log`, `/proc/boot_stat`, `/proc/enhanced_boot_stat`, `/proc/dplog`, `/proc/fslog/*`, `/proc/usblog`, `/proc/sec_pm_log/{exynos_pm_qos,thermal_log}`, `/proc/meminfo_extra`, `/proc/memsize/*`, `/proc/lmkd_debug/*`, `/sys/kernel/blk_sec_stats`, `/proc/mcps/mcps_dump`, `/dev/fsdbg` |
| Touch factory data | `/proc/tsp_cmd_hist`, `tsp_raw_data`, `tsp_cmoffset_*`, `tsp_fail_hist_all` |
| TEE, security | `/dev/mobicore`, `/dev/mobicore-user` (older TEE path, still probed), `/proc/self/integrity` (FIVE), `/dev/k250a` (eSE) |
| Samsung Pay MST | `/dev/mst_ctrl` |
| Modem, network | `/dev/umts_cass`, `/dev/ipc_loopback0`, `/dev/dun`, `/dev/dun2`, `/dev/radio0`, `/dev/network_throughput`, `/sys/module/{cpif,mcps,modem_argos_notifier}`, `/proc/device-tree/argos` |
| Display, panel | `/dev/sec_display_debug`, `/dev/panel_spi`, `/dev/secdp_aux` |
| Audio | `/sys/class/spk_params`, `/sys/class/richtek_spm`, `/sys/class/nxp`, `/sys/class/dsm` |
| Other | `/dev/qbtspi`, `/dev/wbrc`, `/dev/usbmon`, `/sys/class/secgpio_check`, `/sys/class/switch`, `/sys/class/ion_cma`, `/sys/power/asv_g_spec`, `/sys/wifi/dump_in_progress`, `/sys/kernel/hdm_wlan_loader`, `/sys/module/kzerod`, `/sys/android_power/*` (old wakelock API), `/proc/ecd/load_firmware` |

Most of these are logging, factory and diagnostics nodes; One UI services tolerate their absence in
many cases but each must be checked when ShitStockModOrSomething moves to the new kernel.

### Stock kernel configuration

The stock boot image carries its configuration (`IKCFG_ST`): Linux 4.19.87 built by Samsung
(clang 8.0.8, 27/02/2025). Compared with the LineageOS y2slte `.config`: 84 options are on only in the
stock kernel, 187 only in ours. The stock-only ones are almost all Knox and Samsung security (UH/RKP,
KDP, DEFEX, PROCA, FIVE, DSMS, SDP, DDAR, eCryptfs: off in both projects by decision), Samsung Pay MST
(`MST_*`), the IDT wireless charger (`MFC_CHARGER`), `HDM`, `GAF`, MPTCP, `SDCARD_FS`,
`PM_AUTOSLEEP`, `SEC_INPUT_BOOSTER`, FAT/VFAT and older filesystems. The stock boot image
(`64b6e20a...`) and DTBO image (`f5fd66cd...`) are kept with the firmware in
`out/downloads/samsung-study/` on the owner's machine (not in this repository).

## Notes for 6.18

- ION: the vendor libraries already carry dma-heap paths (`/dev/dma_heap`, `libdmabufheap.so`), so a
  6.18 kernel without ION can work if the heap names the libraries ask for exist.
- Display: `libexynosdisplay.so` contains both `ExynosDeviceFbInterface` (used today, fbdev
  `S3CFB_WIN_CONFIG`) and `ExynosDeviceDrmInterface` (`libdrmresource.so`, `/dev/dri/card0`).
  Confirmed 16/12/2026: in the open `libhwc2.1` (AOSP `platform/hardware/google/graphics/common`,
  `libhwc2.1/libdevice/ExynosDevice.cpp`, main), `getDeviceInterfaceType()` returns the DRM backend
  when `access(DRM_DEVICE_PATH)` succeeds (`DRM_DEVICE_PATH` is `/dev/dri/card0` in
  `ExynosDevice.h`) and fbdev otherwise; the vendor binary carries the same `/dev/dri/card0` path and
  the same `%s : interface type(%d)` log. So with a DRM display driver the same HWC switches to DRM by
  itself (whether its DRM backend copes with the 990's DPU features is to be tested).
- `/dev/stune`: schedtune is gone on 6.18; the HyOS990 `system/EAS schedtune groups` module and the
  Samsung boost scripts would move to uclamp / cpu cgroup attributes.
