#!/bin/sh
# On the watch over adb: after a launcher restart, mce's low power mode (the
# always-on display) follows the AOD setting even if mce held a stale value,
# and a brightness saved by nightstand is restored once off the charger.
# Nightstand is switched off for the test, so the USB charger does not count.
# Prints one line per case, then "ok", or exits 1. Settings are restored on exit.
set -eu
env='export XDG_RUNTIME_DIR=/run/user/1000 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus'
as_ceres() { adb shell "su ceres -c '$env; $1'"; }
mce() { adb shell mcetool | awk -F: -v k="$1" '$1==k{split($2,a," "); print a[1]}'; }
aod_old=$(as_ceres 'dconf read /org/asteroidos/settings/always-on-display')
ns_old=$(as_ceres 'dconf read /desktop/asteroid/nightstand/enabled')
saved_old=$(as_ceres 'dconf read /desktop/asteroid/nightstand/saved-brightness')
bright_old=$(mce Brightness)
# shellcheck disable=SC2317  # called by the EXIT trap
restore() {
	if [ -n "$saved_old" ]; then s="dconf write /desktop/asteroid/nightstand/saved-brightness $saved_old"
	else s='dconf reset /desktop/asteroid/nightstand/saved-brightness'; fi
	adb shell "mcetool -b $bright_old; su ceres -c '$env; $s; dconf write /desktop/asteroid/nightstand/enabled ${ns_old:-true}; dconf write /org/asteroidos/settings/always-on-display ${aod_old:-true}; systemctl --user restart asteroid-launcher'" >/dev/null 2>&1 || true
}
trap restore EXIT
as_ceres 'dconf write /desktop/asteroid/nightstand/enabled false'
fail=0
check() { if [ "$2" = "$3" ]; then echo "PASS $1"; else echo "FAIL $1: got $2, want $3"; fail=1; fi; }
restart() { as_ceres 'systemctl --user restart asteroid-launcher'; sleep 20; }

as_ceres 'dconf write /org/asteroidos/settings/always-on-display false; dconf reset /desktop/asteroid/nightstand/saved-brightness'
adb shell 'mcetool --set-low-power-mode=enabled' >/dev/null
restart; check "AOD off, mce stale on" "$(mce 'Use low power mode')" disabled

as_ceres 'dconf write /org/asteroidos/settings/always-on-display true'
adb shell 'mcetool --set-low-power-mode=disabled' >/dev/null
restart; check "AOD on, mce stale off" "$(mce 'Use low power mode')" enabled

as_ceres 'dconf write /desktop/asteroid/nightstand/saved-brightness 37'
adb shell 'mcetool -b 2' >/dev/null
restart; check "saved brightness restored" "$(mce Brightness)" 37
check "saved brightness cleared" "$(as_ceres 'dconf read /desktop/asteroid/nightstand/saved-brightness')" -1

[ $fail = 0 ] && echo ok
exit $fail
