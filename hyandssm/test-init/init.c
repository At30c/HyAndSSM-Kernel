// SPDX-License-Identifier: GPL-2.0
/*
 * HyAndSSM first boot test /init (Exynos 990).
 *
 * Built static with the kernel's own nolibc (tools/include/nolibc), no C library. It proves the
 * kernel reached userspace: it writes a few lines to the kernel log (which the ramoops console
 * keeps across the reset), waits so the log settles, and restarts. The ShitBootloader loader
 * kernel then saves the ramoops console to /cache/shitbootloader/logs.
 *
 * When the initramfs also carries /bin/busybox and /usbshell.sh (hyandssm/build.sh, the default
 * since 26/12/2026), it starts that script instead: a USB serial shell for live inspection.
 */
#include "nolibc.h"

static int kmsg = -1;

static void say(const char *a, const char *b)
{
	char line[512];
	size_t n = 0;

	for (const char *p = "<1>HyAndSSM init: "; *p && n < sizeof(line) - 2; p++)
		line[n++] = *p;
	for (const char *p = a; p && *p && n < sizeof(line) - 2; p++)
		line[n++] = *p;
	for (const char *p = b; p && *p && n < sizeof(line) - 2; p++)
		line[n++] = *p == '\n' ? ' ' : *p;
	line[n++] = '\n';
	if (kmsg >= 0)
		write(kmsg, line, n);
}

/* Big-endian cells of a device tree property as one hex number, or "?" */
static const char *dt_hex(const char *path, char *buf)
{
	unsigned char raw[16];
	unsigned long long v = 0;
	int fd = open(path, O_RDONLY), i, n;
	static const char hex[] = "0123456789abcdef";

	if (fd < 0)
		return "?";
	n = read(fd, raw, sizeof(raw));
	close(fd);
	if (n <= 0)
		return "?";
	for (i = 0; i < n; i++)
		v = v << 8 | raw[i];
	buf[0] = '0';
	buf[1] = 'x';
	for (i = 0; i < 16; i++)
		buf[2 + i] = hex[(v >> (60 - 4 * i)) & 15];
	buf[18] = 0;
	return buf;
}

/* Kernel log lines that mention the initrd or the initramfs, read back with syslog(2) */
static char klog_buf[1 << 18];

static void say_klog_matches(void)
{
	long n = my_syscall3(__NR_syslog, 3, klog_buf, sizeof(klog_buf) - 1);
	char *line = klog_buf, *p;

	if (n <= 0) {
		say("syslog read failed", "");
		return;
	}
	klog_buf[n] = 0;
	for (p = klog_buf; *p; p++) {
		if (*p != '\n')
			continue;
		*p = 0;
		if (strstr(line, "initrd") || strstr(line, "nitramfs") || strstr(line, "rootfs") ||
		    strstr(line, "RAMDISK") || strstr(line, "Freeing"))
			say("klog: ", line);
		line = p + 1;
	}
}

/* First line of a text file, or "?" */
static const char *first_line(const char *path, char *buf, size_t size)
{
	int fd = open(path, O_RDONLY);
	ssize_t r;

	if (fd < 0)
		return "?";
	r = read(fd, buf, size - 1);
	close(fd);
	if (r <= 0)
		return "?";
	buf[r] = 0;
	for (ssize_t i = 0; i < r; i++)
		if (buf[i] == '\n') {
			buf[i] = 0;
			break;
		}
	return buf;
}

static void write_file(const char *path, const char *val)
{
	int fd = open(path, O_WRONLY);

	if (fd < 0) {
		say("cannot open ", path);
		return;
	}
	if (write(fd, val, strlen(val)) < 0)
		say("write failed: ", path);
	close(fd);
}

int main(void)
{
	struct utsname u;
	char buf[256];

	mkdir("/dev", 0755);
	mkdir("/proc", 0555);
	mkdir("/sys", 0555);
	mount("devtmpfs", "/dev", "devtmpfs", 0, "");
	mount("proc", "/proc", "proc", 0, "");
	mount("sysfs", "/sys", "sysfs", 0, "");
	kmsg = open("/dev/kmsg", O_WRONLY);

	say("reached userspace", "");
	if (!uname(&u)) {
		say("kernel ", u.release);
		say("version ", u.version);
		say("machine ", u.machine);
	}
	say("model ", first_line("/proc/device-tree/model", buf, sizeof(buf)));
	say("", first_line("/proc/meminfo", buf, sizeof(buf)));
	say("cpus online ", first_line("/sys/devices/system/cpu/online", buf, sizeof(buf)));
	say("cmdline ", first_line("/proc/cmdline", buf, sizeof(buf)));
	say("chosen initrd-start ", dt_hex("/proc/device-tree/chosen/linux,initrd-start", buf));
	say("chosen initrd-end ", dt_hex("/proc/device-tree/chosen/linux,initrd-end", buf));
	say("loader ramdisk marker ", access("/from_loader_ramdisk", F_OK) ? "missing" : "present");
	say_klog_matches();

	/*
	 * USB shell mode (the initramfs carries busybox and usbshell.sh): the script puts a serial
	 * gadget with a shell on the DWC3 controller and owns the session limits; this PID 1 only
	 * waits for it and restarts the phone when it ends.
	 */
	if (!access("/usbshell.sh", F_OK) && !access("/bin/busybox", X_OK)) {
		char *const argv[] = { "/bin/busybox", "sh", "/usbshell.sh", NULL };
		char *const envp[] = { "PATH=/bin:/sbin", "HOME=/", "TERM=vt100", NULL };
		pid_t pid;
		int status;

		say("USB shell mode: starting /usbshell.sh", "");
		pid = fork();
		if (pid == 0) {
			execve(argv[0], argv, envp);
			say("execve /bin/busybox failed", "");
			exit(127);
		}
		if (pid < 0)
			say("fork failed", "");
		else
			while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
				;
		say("usbshell.sh ended: restart", "");
		my_syscall0(__NR_sync);
		reboot(LINUX_REBOOT_CMD_RESTART);
		for (;;)
			sleep(60);
	}

	say("restarting in a few seconds", "");

	/* Display test: four brightness levels (about 3, 15, 183 and 420 nit), then blank and unblank. */
	for (int i = 0; i < 4; i++) {
		static const char *const level[] = { "700", "5000", "12800", "25500" };

		sleep(i ? 3 : 2);
		say("brightness ", level[i]);
		write_file("/sys/class/backlight/panel/brightness", level[i]);
	}
	sleep(3);
	say("blanking fb0", "");
	write_file("/sys/class/graphics/fb0/blank", "4");
	sleep(2);
	say("unblanking fb0", "");
	write_file("/sys/class/graphics/fb0/blank", "0");
	sleep(2);
	say("restart", "");
	my_syscall0(__NR_sync); /* nolibc has no sync() */
	reboot(LINUX_REBOOT_CMD_RESTART);
	for (;;)
		sleep(60);
	return 0;
}
