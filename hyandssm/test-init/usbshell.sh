#!/bin/busybox sh
# SPDX-License-Identifier: GPL-2.0
#
# HyAndSSM test /init, USB shell mode: a configfs serial (ACM) gadget on the DWC3 controller with a
# busybox shell on it, so the 6.18 kernel can be inspected live from the PC (dmesg, sysfs,
# registers with devmem) instead of one ramoops log per reboot.
#
# The gadget is bound at SuperSpeed first and again at high speed when no host configures it in
# 40 s (a USB 2 cable or port, or a SuperSpeed link that does not train).
#
# The phone's power button is worn, so the session can never keep the 6.18 kernel up by itself:
#   - no USB host enumerates the gadget within 120 s: reboot;
#   - a session lasts 30 min; `touch /tmp/keep` in the shell adds 10 min each time it is checked.
# The cluster 0 watchdog stays armed and fed by the kernel (s3c2410_wdt.tmr_atboot=1), so a kernel
# hang still resets the phone. After any reboot the ShitBootloader loader starts the normal system
# again (the test image is one-shot) and saves this kernel's ramoops console.
#
# On the PC the gadget shows up as a serial port (Windows: "USB Serial Device (COMn)",
# VID 1d6b PID 0104); hyandssm/tools/usbshell.ps1 sends commands to it.

/bin/busybox mkdir -p /bin /sbin /tmp
/bin/busybox --install -s /bin
export PATH=/bin:/sbin HOME=/ TERM=vt100

log() { echo "<1>HyAndSSM usbshell: $*" > /dev/kmsg; }

mount -t tmpfs -o mode=1777 tmpfs /tmp
mkdir -p /sys/kernel/config
mount -t configfs configfs /sys/kernel/config || log "configfs mount failed"

# The DWC3 controller registers its UDC once the PHY and the glue probed.
i=0
while [ -z "$(ls /sys/class/udc 2>/dev/null)" ] && [ $i -lt 20 ]; do sleep 1; i=$((i + 1)); done
UDC=$(ls /sys/class/udc 2>/dev/null | head -n 1)
if [ -z "$UDC" ]; then
	log "no UDC after 20 s; USB lines of the kernel log follow"
	dmesg | grep -i -E 'dwc3|usb|phy|udc' | tail -n 30 | while read -r line; do log "$line"; done
	sync; sleep 2; reboot -f
fi

G=/sys/kernel/config/usb_gadget/hyandssm
mkdir -p $G
cd $G || exit 1
echo 0x1d6b > idVendor    # Linux Foundation
echo 0x0104 > idProduct   # Multifunction Composite Gadget
echo 0x0200 > bcdUSB
mkdir -p strings/0x409
echo HyAndSSM > strings/0x409/manufacturer
echo "Galaxy S20+ 6.18 test shell" > strings/0x409/product
echo "$(uname -r)" > strings/0x409/serialnumber
mkdir -p configs/c.1/strings/0x409
echo "serial shell" > configs/c.1/strings/0x409/configuration
echo 120 > configs/c.1/MaxPower
mkdir -p functions/acm.usb0
ln -s functions/acm.usb0 configs/c.1/
if echo "$UDC" > UDC; then log "gadget bound to $UDC"; else log "binding the gadget to $UDC failed"; fi
cd /

# Safety timers (see the header).
(
	t=0
	while [ "$(cat /sys/class/udc/$UDC/state 2>/dev/null)" != configured ]; do
		sleep 2; t=$((t + 2))
		# SuperSpeed first; not configured in 40 s (a USB 2 cable or port, or a PIPE3 link that
		# does not train): bind again at high speed.
		if [ $t -eq 40 ] && [ -e $G/max_speed ] && [ "$(cat $G/max_speed)" != high-speed ]; then
			log "not configured in 40 s at $(cat $G/max_speed): binding again at high speed"
			echo "" > $G/UDC
			echo high-speed > $G/max_speed
			echo "$UDC" > $G/UDC || log "binding the gadget to $UDC failed"
		fi
		if [ $t -ge 120 ]; then
			log "no USB host in 120 s (state: $(cat /sys/class/udc/$UDC/state 2>/dev/null)): reboot"
			sync; reboot -f
		fi
	done
	log "USB configured by the host after ${t} s at $(cat /sys/class/udc/$UDC/current_speed 2>/dev/null)"
	sleep 1800
	while [ -e /tmp/keep ]; do rm -f /tmp/keep; log "session extended by 10 min"; sleep 600; done
	log "session time over: reboot"
	sync; reboot -f
) &

# The shell on the serial gadget, started again whenever it exits.
while :; do
	if [ ! -c /dev/ttyGS0 ]; then sleep 1; continue; fi
	# A wide terminal: the shell's line editor wraps the echo of a long command at 80 columns,
	# which usbshell.ps1 could not drop from the output.
	# The tty is opened after setsid, so it becomes the shell's controlling terminal.
	setsid sh -c 'exec < /dev/ttyGS0 > /dev/ttyGS0 2>&1; stty cols 4000 rows 100; exec sh -i'
	sleep 1
done
