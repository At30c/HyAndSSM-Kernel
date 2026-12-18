// SPDX-License-Identifier: GPL-2.0
/*
 * HyAndSSM first boot test /init (Exynos 990).
 *
 * Built static with the kernel's own nolibc (tools/include/nolibc), no C library. It proves the
 * kernel reached userspace: it writes a few lines to the kernel log (which the ramoops console
 * keeps across the reset), waits so the log settles, and restarts. The ShitBootloader loader
 * kernel then saves the ramoops console to /cache/shitbootloader/logs.
 */
#include "nolibc.h"

#define SETTLE_SECONDS 8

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
	say("restarting in a few seconds", "");

	sleep(SETTLE_SECONDS);
	say("restart", "");
	my_syscall0(__NR_sync); /* nolibc has no sync() */
	reboot(LINUX_REBOOT_CMD_RESTART);
	for (;;)
		sleep(60);
	return 0;
}
