# Exynos 990 touch (S20+): the Samsung `sec_ts` driver and the 6.18 plan

Study of 18/12/2026 for the HyAndSSM 6.18 kernel. Sources: the Samsung 4.19 driver in our kernel
(`drivers/input/touchscreen/sec_ts/y79a`, 14,065 lines with `sec_ts.c`, `sec_ts_fn.c`,
`sec_ts_fw.c`, `sec_ts_ioctl.c`, `sec_ts_only_vendor.c`), the Samsung device tree of our SM-G985F,
the HyOS990 userspace that talks to it, and the upstream `drivers/input/touchscreen/s6sy761.c` in
6.18.

## Hardware

- Samsung LSI touch controller, firmware `tsp_sec/y79a_y2.bin`, I2C address 0x48 (node
  `sec,sec_ts`), 4096 x 4096 coordinates, regulators `tsp_io` (DVDD) and `tsp_avdd`, interrupt on a
  GPIO (`sec,irq_gpio`), TCLM level 2 (factory calibration), AFE base 0x117.
- "Sponge": the low power processor inside the controller that runs the gestures while the screen is
  off (double tap, single tap, swipe, AOD touch, long press for the fingerprint).

## Same protocol family as upstream `s6sy761`

| Command | Samsung Y79A | upstream S6SY761 |
|---|---|---|
| sense on / off | 0x10 / 0x11 | 0x10 / 0x11 |
| firmware integrity | 0x21 | 0x21 |
| panel info | 0x23 | 0x23 |
| device id | **0x22** | **0x52** |
| boot status | 0x55 | 0x55 |
| read one / all events, clear stack | 0x60 / 0x61 / 0x62 | same |
| power mode (normal / low power / sleep) | 0xE4 | 0xE4 (`APPLICATION_MODE`) |

The coordinate events (`EVENT_ID_COORDINATE`, touch state, ID, X/Y/Z) share the layout. So the
upstream driver is a usable base for plain touch: it needs the Y79A device id command, the
regulator and reset sequence of this board, and probably the TCLM/firmware handling. It has no
gestures, no sponge, no `cmd` node and no firmware update.

## What HyOS990 uses (all through `/sys/class/sec/tsp/cmd`, `cmd_status`, `enabled`, `input/enabled`)

| Command | Used by | Samsung implementation |
|---|---|---|
| `aot_enable,0/1` | `touchfeature` HAL, D2TW bridge (`HyosTouchPower`) | sponge mode bit `DOUBLETAP_TO_WAKEUP` (1 << 5) and low power mode |
| `set_low_power_sensitivity,1` | D2TW bridge before every screen-off; patch `0025` makes it the default and rewrites it at every low power entry | sponge parameter |
| `aod_enable,0/1` | AOD/D2TW bridge | sponge mode bit `AOD` (1 << 2) |
| `singletap_enable` | AOD tap | sponge mode bit `SINGLE_TAP` (1 << 3) |
| `spay` | swipe gesture (kept off) | sponge mode bit `SWIPE` (1 << 1) |
| `fod_enable,1,1,0` | `fingerprint` HAL (reader mode, long press) | sponge `PRESS` (1 << 4) and `FOD_INFO` 0x15 |
| `set_fod_rect,l,t,r,b` | `fingerprint` HAL (sensor area 627,2388 r=186 at 1440x3200) | sponge `FOD_POSITION` 0x19 |
| `set_temperature,1` | `fingerprint` HAL | controller temperature compensation |
| `glove_mode` | HyperOS settings | touch function register |
| `enabled` = 1/2 | D2TW bridge on every wakefulness change | input open/close path (low power instead of off) |

Sponge commands: `0x90` get info, `0x91` write parameter, `0x92` read parameter, `0x93` notify
packet, `0xF0` low power dump; AOD active info `0x0A`, UTC offset `0x10`, press property `0x14`.

## Screen-off path and the open D2TW problem

The double tap is detected by the sponge; the controller raises the interrupt and the driver,
resuming from system suspend, reads a gesture event (`SEC_TS_GESTURE_CODE_DOUBLE_TAP` 0x01, press
0x03) and reports the wake key. The 4.19 handler waits up to 500 ms for the system resume
(`LPM: pm resume is not handled`) and drops the event if it times out. Our D2TW failures after hours
idle (owner report, parked on 18/12) fit a slow resume, a controller that left low power after a
reset (the reason for patch 0025), or a lost interrupt; a direct boot without the ShitBootloader did
not help. A 6.18 driver should log every low power entry/exit, gesture event and resume delay.

## Plan for 6.18

1. Start from upstream `s6sy761`: add the Y79A id (0x22), this board's power sequence, and confirm
   coordinates on the device.
2. Add a minimal `sec_cmd`-compatible class (`/sys/class/sec/tsp/cmd`, `cmd_status`, `cmd_result`,
   `enabled`) with only the commands above, so the HyOS990 HALs keep working unchanged.
3. Port the sponge access (0x90-0x93) and the low power entry/exit with the sensitivity rewrite of
   patch 0025.
4. Firmware: keep the flashed firmware (no update path at first); later port `sec_ts_fw.c`.
5. Leave out the factory test commands (raw data, CM offsets, history) unless a user asks.
The alternative base is Google's `touch/sec_touch` for 6.18 (Samsung `sec_ts` on Pixel), closer to
the Samsung driver but tied to Google's touch framework.
