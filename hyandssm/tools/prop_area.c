// SPDX-License-Identifier: GPL-2.0
/*
 * HyAndSSM: writes a bionic property area in the single-file ("pre-split") layout. When
 * /dev/__properties__ is a regular file, bionic maps it as the only property area
 * (ContextsPreSplit), so Android programs run without Android's init see these properties: the
 * test /init copies the file there before it starts adbd (usbshell.sh).
 *
 *   prop_area OUT name=value...
 *
 * The layout follows bionic (libc/system_properties: prop_area.h/.cpp, prop_info.h; AOSP,
 * Apache-2.0): a 128-byte header (bytes used, serial, magic, version, 28 reserved words), then a
 * trie of name segments split at '.', each level a binary tree ordered by length and then by
 * strncmp, with 32-bit offsets from the start of the data. Values must be shorter than
 * PROP_VALUE_MAX (no "long" properties).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AREA_SIZE (128 * 1024)
#define PROP_AREA_MAGIC 0x504f5250
#define PROP_AREA_VERSION 0xfc6ed0ab
#define PROP_VALUE_MAX 92
#define HEADER_SIZE 128
/* struct prop_bt: namelen, prop, left, right, children, then the name */
#define BT_SIZE 20
#define BT_PROP 4
#define BT_LEFT 8
#define BT_RIGHT 12
#define BT_CHILDREN 16
/* struct prop_info: serial, value[PROP_VALUE_MAX], then the name */
#define INFO_SIZE (4 + PROP_VALUE_MAX)

static uint8_t area[AREA_SIZE];
static uint8_t *const data = area + HEADER_SIZE;
static uint32_t used;

static uint32_t get32(uint32_t off)
{
	uint32_t v;

	memcpy(&v, data + off, sizeof(v));
	return v;
}

static void put32(uint8_t *p, uint32_t v)
{
	memcpy(p, &v, sizeof(v));
}

static uint32_t alloc_obj(uint32_t size)
{
	uint32_t aligned = (size + 3) & ~3u, off = used;

	if (HEADER_SIZE + used + aligned > AREA_SIZE) {
		fprintf(stderr, "prop_area: area full\n");
		exit(1);
	}
	used += aligned;
	return off;
}

static uint32_t new_bt(const char *name, uint32_t len)
{
	uint32_t off = alloc_obj(BT_SIZE + len + 1);

	put32(data + off, len);
	memcpy(data + off + BT_SIZE, name, len);
	return off;
}

static int cmp_name(const char *name, uint32_t len, uint32_t bt)
{
	uint32_t bt_len = get32(bt);

	if (len != bt_len)
		return len < bt_len ? -1 : 1;
	return strncmp(name, (const char *)data + bt + BT_SIZE, len);
}

/* find_prop_bt with alloc_if_needed: the node of this segment in the tree at root. */
static uint32_t find_bt(uint32_t root, const char *name, uint32_t len)
{
	uint32_t cur = root;

	for (;;) {
		int ret = cmp_name(name, len, cur);
		uint32_t link, next;

		if (!ret)
			return cur;
		link = cur + (ret < 0 ? BT_LEFT : BT_RIGHT);
		next = get32(link);
		if (!next) {
			next = new_bt(name, len);
			put32(data + link, next);
			return next;
		}
		cur = next;
	}
}

static void add(const char *name, const char *value)
{
	uint32_t cur = 0, namelen = strlen(name), valuelen = strlen(value), info;
	const char *rest = name;

	if (!namelen || valuelen >= PROP_VALUE_MAX) {
		fprintf(stderr, "prop_area: bad property %s\n", name);
		exit(1);
	}
	for (;;) {
		const char *sep = strchr(rest, '.');
		uint32_t len = sep ? (uint32_t)(sep - rest) : (uint32_t)strlen(rest);
		uint32_t root = get32(cur + BT_CHILDREN);

		if (!len) {
			fprintf(stderr, "prop_area: bad property %s\n", name);
			exit(1);
		}
		if (!root) {
			root = new_bt(rest, len);
			put32(data + cur + BT_CHILDREN, root);
		}
		cur = find_bt(root, rest, len);
		if (!sep)
			break;
		rest = sep + 1;
	}
	if (get32(cur + BT_PROP)) {
		fprintf(stderr, "prop_area: %s given twice\n", name);
		exit(1);
	}
	info = alloc_obj(INFO_SIZE + namelen + 1);
	put32(data + info, valuelen << 24);	/* serial: value length, not dirty */
	memcpy(data + info + 4, value, valuelen);
	memcpy(data + info + INFO_SIZE, name, namelen);
	put32(data + cur + BT_PROP, info);
}

int main(int argc, char **argv)
{
	FILE *f;

	if (argc < 2) {
		fprintf(stderr, "usage: prop_area OUT name=value...\n");
		return 2;
	}
	used = BT_SIZE;		/* the root node: empty name, as prop_area's constructor */
	for (int i = 2; i < argc; i++) {
		char *eq = strchr(argv[i], '=');

		if (!eq) {
			fprintf(stderr, "prop_area: %s is not name=value\n", argv[i]);
			return 2;
		}
		*eq = 0;
		add(argv[i], eq + 1);
	}
	put32(area, used);
	put32(area + 4, 0);
	put32(area + 8, PROP_AREA_MAGIC);
	put32(area + 12, PROP_AREA_VERSION);
	f = fopen(argv[1], "wb");
	if (!f || fwrite(area, 1, sizeof(area), f) != sizeof(area) || fclose(f)) {
		perror(argv[1]);
		return 1;
	}
	return 0;
}
