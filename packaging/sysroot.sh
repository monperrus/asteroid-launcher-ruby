#!/bin/sh
# Put the launcher's build dependencies that the AsteroidOS Qt 6 SDK lacks into
# its target sysroot, from the nightly feed, at the versions the feed has now.
# Usage: packaging/sysroot.sh SYSROOT   (SYSROOT: .../sysroots/armv7vehf-neon-oe-linux-gnueabi)
# Needs curl, ar, tar with zstd.
set -eu
sysroot=$1
feed=${ASTEROID_FEED:-https://release.asteroidos.org/nightlies/ipk}
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

for arch in armv7vehf-neon all; do
	curl -fsS "$feed/$arch/Packages.gz" | gzip -d | awk -v base="$feed/$arch" '
		/^Package: / { p = $2 } /^Filename: / { print p, base "/" $2 }' >>"$work/index"
done

grep -v '^#' "$here/sysroot-packages" | while read -r pkg; do
	[ -n "$pkg" ] || continue
	url=$(awk -v p="$pkg" '$1 == p { u = $2 } END { print u }' "$work/index")
	if [ -z "$url" ]; then echo "sysroot.sh: $pkg not in the feed" >&2; exit 1; fi
	mkdir "$work/$pkg"
	curl -fsS -o "$work/$pkg/p.ipk" "$url"
	(cd "$work/$pkg" && ar x p.ipk && tar -xf data.tar.* -C "$sysroot")
	echo "$pkg $(basename "$url")"
done
[ -e "$sysroot/include" ] || ln -s usr/include "$sysroot/include"
