# asteroid-launcher-ruby

An AsteroidOS launcher: [asteroid-launcher](https://github.com/AsteroidOS/asteroid-launcher)
at the version the nightly ships (`UPSTREAM`), plus these changes:

- Quick panel: one sound tile. Its tap is the sound switch: off keeps the sound card
  down; on, apps bring it up when they play and it goes down after 3 min of silence
  (watch-audio, from asteroid-sawfish-audio).
- Today panel (swipe right from the watchface): today and the next 14 days, one
  header per day; events that have ended are hidden.
- Notifications panel: notifications restored at startup no longer break it
  (merged upstream as AsteroidOS/asteroid-launcher#316, not yet in the shipped version).
- Notifications panel: the launcher starts with hundreds of stored notifications; only
  the panels next to the current one are built, and restored notifications play no sound
  (merged upstream as AsteroidOS/asteroid-launcher#326, not yet in the shipped version).
- Nightstand: the always-on display and the brightness are applied at startup, so a
  restart on the charger no longer leaves them in their nightstand state after the unplug.
- First run and Bluetooth pairing dialog: the display is held on with mce's blanking
  pause, which ends with the launcher, instead of saved settings that a crash left
  behind (first run: AsteroidOS/asteroid-launcher#305 fixes the same upstream).
- Lower button: holding it for 0.7 s closes the application in the foreground. Short presses
  go to the application as before, and one that uses the hold itself keeps it
  (`lowerButtonHoldUsers` in `compositor.qml`). Needs Qt's evdev keyboard plugin to send the
  button as `Qt.Key_Open`.
- The swipe from the left edge no longer closes the application; the one from the top edge does.

History: the first commit is the upstream tree, squashed; each later commit is
one change. A newer upstream comes in the same way, with the changes rebased on it.

## Install

It is installed next to the stock `asteroid-launcher` package, which stays
installed and is still upgraded by `opkg upgrade`. Every commit on `main` has a
release `build-<sha>` with the ipk. On the watch:

```sh
adb push asteroid-launcher-ruby_*_armv7vehf-neon.ipk /var/tmp/
adb shell 'opkg install /var/tmp/asteroid-launcher-ruby_*.ipk &&
  runuser -u ceres -- env XDG_RUNTIME_DIR=/run/user/1000 systemctl --user restart asteroid-launcher'
```

Remove with `opkg remove asteroid-launcher-ruby`; the next launcher start is the
stock one.

## How it starts

The package's user drop-in
`/usr/lib/systemd/user/asteroid-launcher.service.d/50-asteroid-launcher-ruby.conf`
replaces the stock unit's `ExecStart` (same arguments) with
`asteroid-launcher-ruby-select`. It starts `/usr/bin/asteroid-launcher-ruby` when
qtbase, qtdeclarative and qtwayland have the versions it was built against
(`/usr/share/asteroid-launcher-ruby/stamp`) and the loader resolves all its
libraries; otherwise it starts the stock `/usr/bin/asteroid-launcher` and says why
in the journal (`journalctl -b | grep ruby-select`). A Qt upgrade therefore gives
the stock launcher, never a dark screen; a new build brings ruby back.
The unit keeps the stock environment files and precondition. Another drop-in that
sets `ExecStart` after this one (a higher number) starts the stock binary instead;
pass extra Qt plugins through `QT_QPA_GENERIC_PLUGINS` rather than `ExecStart`.

## Build

CI does it (`.github/workflows/ipk.yml`); by hand, on x86_64 Linux with 12 GB free:

```sh
F=https://release.asteroidos.org/nightlies/sdk
S=oecore-meta-toolchain-qt6-x86_64-armv7vehf-neon-sturgeon-toolchain-nodistro.0.sh
curl -O $F/$S && curl -s $F/SHA512SUMS | grep " $S\$" | sha512sum -c
sh $S -y -d ~/asteroid-sdk
packaging/sysroot.sh ~/asteroid-sdk/sysroots/armv7vehf-neon-oe-linux-gnueabi   # feed packages
packaging/build.sh ~/asteroid-sdk build
packaging/build-ipk.sh ~/asteroid-sdk build out
```

`tests/test-select.sh` checks the selector on the host, `tests/keyhold` (cmake, Qt 6) the button hold. `tests/test-aod-startup.sh`
checks, on a watch over adb, that a launcher restart sets the always-on display
from the setting (mce keeps its own copy across restarts).

## License

As upstream: BSD (`COPYING.BSD`), with MIT parts (`COPYING.MIT`).
