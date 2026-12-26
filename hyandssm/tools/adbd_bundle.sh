#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
#
# HyAndSSM: an overlay initramfs with Android's adbd, for adb over FunctionFS on the 6.18 test /init
# (hyandssm/test-init/usbshell.sh starts it when /system/bin/adbd exists).
#
#   hyandssm/tools/adbd_bundle.sh --out DIR [--device NAME] [--model NAME]
#   cat initramfs.cpio DIR/adbd.cpio > ramdisk.cpio     # the kernel unpacks both archives
#
# The files come from an Android phone that is running and connected (root through su): the adbd of
# the com.android.adbd APEX, the bionic linker and every library adbd loads, resolved on the phone
# with toybox readelf in the order the linker searches (the adbd APEX, the runtime APEX's bionic,
# /system/lib64). Each file is checked by SHA-256 against the phone. They go to /system/bin and
# /system/lib64, the linker's default paths, so no linker configuration is needed. Nothing from
# Android is kept in the repository: the overlay is made locally for the test image.
#
# Also in the overlay: /etc/adbd/properties, a bionic property area made by prop_area.c (ro.secure=0,
# ro.debuggable=1, ro.adb.secure=0, service.adb.root=1: adbd keeps root and asks for no key), and
# /system/bin/sh pointing to the initramfs busybox (the shell of `adb shell`).
#
# Environment: ADB (default: adb; adb.exe of Windows works from WSL), ANDROID_SERIAL.
set -Eeuo pipefail

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
src=$(cd -- "$here/../.." && pwd)
out='' device=y2slte model=''
while [[ $# -gt 0 ]]; do
	case $1 in
	--out) out=${2:?}; shift 2 ;;
	--device) device=${2:?}; shift 2 ;;
	--model) model=${2:?}; shift 2 ;;
	-h|--help) sed -n '3,22p' "$0"; exit 0 ;;
	*) echo "unknown option: $1" >&2; exit 2 ;;
	esac
done
[[ -n $out ]] || { echo "--out DIR is required" >&2; exit 2; }
case $device in
y2slte) model=${model:-SM-G985F} ;;
y2s) model=${model:-SM-G986B} ;;
*) model=${model:-$device} ;;
esac
ADB=${ADB:-adb}

mkdir -p "$out"
out=$(cd -- "$out" && pwd)
files=$out/files
rm -rf "$files"
mkdir -p "$files/system/bin" "$files/system/lib64" "$files/etc/adbd"

adb_run() { "$ADB" exec-out "su -c '$1'" < /dev/null | tr -d '\r'; }
adb_cat() { "$ADB" exec-out "su -c 'cat $1'" < /dev/null; }	# binary: no CR stripping

echo "== phone"
"$ADB" get-state < /dev/null >/dev/null || { echo "no phone through adb" >&2; exit 1; }
[[ $(adb_run 'id -u') == 0 ]] || { echo "su on the phone did not give root" >&2; exit 1; }

# The closure, resolved on the phone.
closure=$(cat <<'EOF'
dirs="/apex/com.android.adbd/lib64 /apex/com.android.runtime/lib64/bionic /system/lib64 /apex/com.android.runtime/lib64"
todo=/apex/com.android.adbd/bin/adbd
seen=" "
echo "INTERP $(readelf -l /apex/com.android.adbd/bin/adbd | sed -n "s/.*interpreter: \(.*\)\]/\1/p")"
while [ -n "$todo" ]; do
	set -- $todo; f=$1; shift; todo="$*"
	case "$seen" in *" $f "*) continue;; esac
	seen="$seen$f "
	echo "FILE $f"
	for n in $(readelf -d "$f" | sed -n "s/.*Shared library: \[\(.*\)\]/\1/p"); do
		found=""
		for d in $dirs; do [ -e "$d/$n" ] && { found="$d/$n"; break; }; done
		if [ -z "$found" ]; then echo "MISSING $n $f"; else todo="$todo $found"; fi
	done
done
EOF
)
"$ADB" exec-in "cat > /data/local/tmp/hyandssm_closure.sh" <<< "$closure"
list=$(adb_run 'sh /data/local/tmp/hyandssm_closure.sh')
adb_run 'rm -f /data/local/tmp/hyandssm_closure.sh' >/dev/null
if grep -q '^MISSING' <<< "$list"; then
	grep '^MISSING' <<< "$list" >&2
	exit 1
fi
interp=$(sed -n 's/^INTERP //p' <<< "$list")
[[ $interp == /system/bin/linker64 ]] || { echo "unexpected interpreter: $interp" >&2; exit 1; }

# phone path -> overlay path
declare -A dest
dest[$(adb_run "readlink -f $interp")]=system/bin/linker64
while read -r f; do
	case $f in
	*/bin/adbd) dest[$f]=system/bin/adbd ;;
	*) dest[$f]=system/lib64/${f##*/} ;;
	esac
done < <(sed -n 's/^FILE //p' <<< "$list")

echo "== files"
: > "$out/files.txt"
for f in "${!dest[@]}"; do
	d=$files/${dest[$f]}
	adb_cat "$f" > "$d"
	want=$(adb_run "sha256sum $f" | cut -d' ' -f1)
	got=$(sha256sum "$d" | cut -d' ' -f1)
	[[ $want == "$got" ]] || { echo "$f: SHA-256 differs" >&2; exit 1; }
	printf '%s  %s  %s\n' "$got" "/${dest[$f]}" "$f" >> "$out/files.txt"
done
sort -k2 -o "$out/files.txt" "$out/files.txt"
cat "$out/files.txt"
grep -q ' /system/lib64/libc.so ' "$out/files.txt" || { echo "libc.so missing from the closure" >&2; exit 1; }

echo "== properties"
cc -O2 -Wall -o "$out/prop_area" "$here/prop_area.c"
"$out/prop_area" "$files/etc/adbd/properties" \
	ro.secure=0 ro.debuggable=1 ro.adb.secure=0 service.adb.root=1 \
	persist.adb.tls_server.enable=0 \
	ro.product.model="$model" ro.product.device="$device" ro.product.name=hyandssm \
	ro.product.brand=samsung ro.product.manufacturer=samsung

echo "== cpio"
cc -O2 -o "$out/gen_init_cpio" "$src/usr/gen_init_cpio.c"
{
	echo "dir /system 0755 0 0"
	echo "dir /system/bin 0755 0 0"
	echo "dir /system/lib64 0755 0 0"
	echo "dir /etc 0755 0 0"
	echo "dir /etc/adbd 0755 0 0"
	echo "slink /system/bin/sh /bin/busybox 0777 0 0"
	echo "file /etc/adbd/properties $files/etc/adbd/properties 0644 0 0"
	for f in "${!dest[@]}"; do
		case ${dest[$f]} in
		system/bin/*) mode=0755 ;;
		*) mode=0644 ;;
		esac
		echo "file /${dest[$f]} $files/${dest[$f]} $mode 0 0"
	done
} > "$out/adbd.list"
"$out/gen_init_cpio" "$out/adbd.list" > "$out/adbd.cpio"
(cd "$out" && sha256sum adbd.cpio > SHA256SUMS)
echo "$out/adbd.cpio ($(stat -c %s "$out/adbd.cpio") bytes)"
