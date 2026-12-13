#!/bin/sh
# asteroid-launcher-ruby-select on the host with fake binaries, opkg status and
# loader: ruby when the stamp matches, stock otherwise. Prints "ok" or exits 1.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
printf '#!/bin/sh\necho "ruby $*"\n' >"$t/ruby"
printf '#!/bin/sh\necho "stock $*"\n' >"$t/stock"
printf '#!/bin/sh\ncat "%s/ldlist"\n' "$t" >"$t/loader"
chmod +x "$t/ruby" "$t/stock" "$t/loader"
printf 'qtbase 6.11.3\nqtwayland 6.11.3\n' >"$t/stamp"
status() { printf 'Package: qtbase\nVersion: %s\n\nPackage: qtwayland\nVersion: 6.11.3-r0\n' "$1" >"$t/status"; }
echo '	libQt6Core.so.6 => /usr/lib/libQt6Core.so.6' >"$t/ldlist"
run() { RUBY_BIN=$t/ruby STOCK_BIN=$t/stock RUBY_STAMP=$t/stamp OPKG_STATUS=$t/status RUBY_LOADER=$t/loader \
	sh "$here/packaging/files/asteroid-launcher-ruby-select" -plugin x 2>/dev/null; }
fail=0
check() { if [ "$2" = "$3" ]; then :; else echo "FAIL $1: got '$2', want '$3'"; fail=1; fi; }

status 6.11.3-r0;  check "match" "$(run)" "ruby -plugin x"
status 1:6.11.3-r2; check "epoch and revision ignored" "$(run)" "ruby -plugin x"
status 6.11.4-r0;  check "qt upgraded" "$(run)" "stock -plugin x"
printf 'Package: qtwayland\nVersion: 6.11.3-r0\n' >"$t/status"; check "qtbase missing" "$(run)" "stock -plugin x"
status 6.11.3-r0; echo '	libmce-qt6.so.1 => not found' >"$t/ldlist"; check "library gone" "$(run)" "stock -plugin x"
echo '	libQt6Core.so.6 => /usr/lib/libQt6Core.so.6' >"$t/ldlist"; rm "$t/ruby"; check "binary missing" "$(run)" "stock -plugin x"
[ $fail = 0 ] && echo ok
exit $fail
