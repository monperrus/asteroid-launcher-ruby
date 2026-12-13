#!/bin/sh
# Package a build (packaging/build.sh) as asteroid-launcher-ruby_<version>_armv7vehf-neon.ipk.
# Usage: packaging/build-ipk.sh SDK BUILDDIR OUTDIR
# The version is the upstream base's, then the number of commits and the commit:
# 2.1+161+r<count>+g<sha>, so every commit gives a newer package.
set -eu
umask 022   # modes in the package are the modes on the watch
sdk=$(cd "$1" && pwd)
build=$(cd "$2" && pwd)
mkdir -p "$3"
out=$(cd "$3" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "$here/.." && pwd)
t=$sdk/sysroots/armv7vehf-neon-oe-linux-gnueabi
strip=$(find "$sdk/sysroots" -name arm-oe-linux-gnueabi-strip -type f | head -1)

base=$(sed -n 's/^version=//p' "$src/UPSTREAM")
version="$base+r$(git -C "$src" rev-list --count HEAD)+g$(git -C "$src" rev-parse --short=10 HEAD)"
qt() { sed -n 's/^set(PACKAGE_VERSION "\([0-9.]*\)")$/\1/p' "$t/usr/lib/cmake/$1/$1ConfigVersionImpl.cmake"; }

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
d=$work/data
install -d "$d/usr/bin" "$d/usr/share/asteroid-launcher-ruby" "$d/usr/lib/systemd/user/asteroid-launcher.service.d"
"$strip" -o "$d/usr/bin/asteroid-launcher-ruby" "$build/src/asteroid-launcher"
chmod 755 "$d/usr/bin/asteroid-launcher-ruby"
install -m 755 "$here/files/asteroid-launcher-ruby-select" "$d/usr/bin/"
install -m 644 "$here/files/50-asteroid-launcher-ruby.conf" "$d/usr/lib/systemd/user/asteroid-launcher.service.d/"
printf 'qtbase %s\nqtdeclarative %s\nqtwayland %s\n' "$(qt Qt6Core)" "$(qt Qt6Quick)" "$(qt Qt6WaylandCompositor)" \
	>"$d/usr/share/asteroid-launcher-ruby/stamp"
grep -q '^qtbase [0-9]' "$d/usr/share/asteroid-launcher-ruby/stamp"

c=$work/control
mkdir "$c"
cat >"$c/control" <<CONTROL
Package: asteroid-launcher-ruby
Version: $version
Architecture: armv7vehf-neon
Maintainer: Martin Monperrus <martin.monperrus+ai@gnieh.org>
Depends: asteroid-launcher
Section: x11
Priority: optional
Homepage: https://github.com/monperrus/asteroid-launcher-ruby
Description: AsteroidOS launcher with local changes, started instead of the stock one
 Built from https://github.com/monperrus/asteroid-launcher-ruby at $(git -C "$src" rev-parse HEAD).
 Falls back to the stock launcher when the installed Qt differs from the one it was built against.
CONTROL
install -m 755 "$here/files/postinst" "$here/files/postrm" "$c/"

echo 2.0 >"$work/debian-binary"
tar --owner=0 --group=0 --numeric-owner -czf "$work/control.tar.gz" -C "$c" .
tar --owner=0 --group=0 --numeric-owner --mode=go-w,a+rX -czf "$work/data.tar.gz" -C "$d" .
ipk=$out/asteroid-launcher-ruby_${version}_armv7vehf-neon.ipk
rm -f "$ipk"
(cd "$work" && ar rc "$ipk.tmp" debian-binary control.tar.gz data.tar.gz)
mv "$ipk.tmp" "$ipk"
echo "$ipk"
