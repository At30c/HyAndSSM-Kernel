#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
#
# HyAndSSM: builds the Exynos 990 first boot stage: Image, the device DTB, the test /init
# (nolibc) and its initramfs (cpio).
#
#   hyandssm/build.sh --clang DIR [--device y2slte] [--out DIR] [--jobs N] [--busybox FILE] [--no-usb-shell]
#
# DIR is the Android Clang (r596125) root. Outputs go in OUT (default out/hyandssm):
#   Image, <device>.dtb, initramfs.cpio, init, .config and SHA256SUMS.
#
# By default the initramfs also carries a static busybox and hyandssm/test-init/usbshell.sh, and /init
# starts a USB serial shell (see that script). The busybox is Debian's busybox-static arm64 package,
# checked by SHA-256 (--busybox FILE gives a local binary instead); --no-usb-shell leaves both out.
set -euo pipefail

SRC=$(cd "$(dirname "$0")/.." && pwd)
CLANG='' DEVICE=y2slte OUT='' JOBS=$(nproc) BUSYBOX='' USB_SHELL=true
# Debian trixie busybox-static (static, arm64): busybox 1.37.0, GPL-2.0.
BUSYBOX_DEB_URL=https://deb.debian.org/debian/pool/main/b/busybox/busybox-static_1.37.0-6+b9_arm64.deb
BUSYBOX_DEB_SHA256=c833be48abfa16bc19c4966ec93e289ff1ce5d2f1476cad3a57bd105378cd15c
while (($#)); do
	case $1 in
	--clang) CLANG=${2:?}; shift 2 ;;
	--device) DEVICE=${2:?}; shift 2 ;;
	--out) OUT=${2:?}; shift 2 ;;
	--jobs) JOBS=${2:?}; shift 2 ;;
	--busybox) BUSYBOX=${2:?}; shift 2 ;;
	--no-usb-shell) USB_SHELL=false; shift ;;
	*) echo "unknown option: $1" >&2; exit 2 ;;
	esac
done
[[ -x $CLANG/bin/clang ]] || { echo "--clang: no clang in $CLANG/bin" >&2; exit 2; }
OUT=${OUT:-$SRC/out/hyandssm}
OBJ=$OUT/obj
mkdir -p "$OBJ"
export PATH=$CLANG/bin:$PATH
MAKE=(make -C "$SRC" O="$OBJ" ARCH=arm64 LLVM=1 LLVM_IAS=1 -j"$JOBS")
[[ -n ${CCACHE_DIR:-} ]] && command -v ccache >/dev/null && MAKE+=(CC="ccache clang")

echo "== config"
"${MAKE[@]}" defconfig hyandssm_exynos990.config
"${MAKE[@]}" headers_install INSTALL_HDR_PATH="$OBJ/hdr" >/dev/null
"${MAKE[@]}" usr/gen_init_cpio >/dev/null 2>&1 || "${MAKE[@]}" usr/ >/dev/null

echo "== /init (nolibc)"
clang --target=aarch64-linux-gnu -static -nostdlib -ffreestanding -fno-stack-protector \
	-fno-asynchronous-unwind-tables -Os -Wall -Werror \
	-I"$SRC/tools/include/nolibc" -I"$OBJ/hdr/include" \
	-fuse-ld=lld -o "$OUT/init" "$SRC/hyandssm/test-init/init.c"
llvm-strip "$OUT/init"

echo "== initramfs"
if $USB_SHELL; then
	if [[ -z $BUSYBOX ]]; then
		deb=$OBJ/busybox-static.deb
		if [[ ! -f $deb ]] || ! echo "$BUSYBOX_DEB_SHA256  $deb" | sha256sum -c --quiet - >/dev/null 2>&1; then
			curl -sfL --retry 5 -o "$deb" "$BUSYBOX_DEB_URL"
			echo "$BUSYBOX_DEB_SHA256  $deb" | sha256sum -c --quiet - || { echo "busybox-static: SHA-256 mismatch" >&2; exit 1; }
		fi
		rm -rf "$OBJ/busybox-deb"; mkdir -p "$OBJ/busybox-deb"
		dpkg-deb --fsys-tarfile "$deb" | tar -x -C "$OBJ/busybox-deb" ./usr/bin/busybox
		BUSYBOX=$OBJ/busybox-deb/usr/bin/busybox
	fi
	file -L "$BUSYBOX" | grep -q "ARM aarch64.*statically linked" || { echo "$BUSYBOX: not a static arm64 binary" >&2; exit 1; }
fi
cat >"$OBJ/initramfs.list" <<EOF
dir /dev 0755 0 0
nod /dev/console 0600 0 0 c 5 1
dir /proc 0555 0 0
dir /sys 0555 0 0
file /init $OUT/init 0755 0 0
EOF
if $USB_SHELL; then
	cat >>"$OBJ/initramfs.list" <<EOF
dir /bin 0755 0 0
dir /tmp 1777 0 0
file /bin/busybox $BUSYBOX 0755 0 0
file /usbshell.sh $SRC/hyandssm/test-init/usbshell.sh 0755 0 0
EOF
fi
"$OBJ/usr/gen_init_cpio" "$OBJ/initramfs.list" >"$OBJ/initramfs-builtin.cpio"
# The ramdisk the loader passes carries one more file, so /init can tell which one it came from.
{ cat "$OBJ/initramfs.list"; echo "file /from_loader_ramdisk $OBJ/initramfs.list 0644 0 0"; } >"$OBJ/initramfs-loader.list"
"$OBJ/usr/gen_init_cpio" "$OBJ/initramfs-loader.list" >"$OUT/initramfs.cpio"

# The test /init is also built into the Image (CONFIG_INITRAMFS_SOURCE), so the first boot does not
# depend on the loader passing the ramdisk (fifth 6.18 run: no /init in rootfs).
echo "== Image and DTB"
"$SRC/scripts/config" --file "$OBJ/.config" --set-str INITRAMFS_SOURCE "$OBJ/initramfs.list"
"${MAKE[@]}" olddefconfig >/dev/null
"${MAKE[@]}" Image "exynos/exynos990-$DEVICE.dtb"

cp "$OBJ/arch/arm64/boot/Image" "$OUT/Image"
cp "$OBJ/arch/arm64/boot/dts/exynos/exynos990-$DEVICE.dtb" "$OUT/$DEVICE.dtb"
cp "$OBJ/.config" "$OUT/.config"
(cd "$OUT" && sha256sum Image "$DEVICE.dtb" initramfs.cpio init >SHA256SUMS)
cat "$OUT/SHA256SUMS"
printf 'Image size field: %d bytes\n' "$(od -An -t u8 -j 16 -N 8 "$OUT/Image")"
