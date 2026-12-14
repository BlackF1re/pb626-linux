#!/usr/bin/env bash
# Compile the native target binaries only; packaging has a separate recipe.
set -Eeuo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
build=$(realpath "${1:?build chroot}")
kernel=$(realpath "${2:?kernel stage}")
profile=${3:-all}
case "$profile" in all|renderer|charge|xorg|matchbox) ;; *) exit 2 ;; esac
cd "$repo"
in_build() { sudo chroot "$build" "$@"; }
sudo install -d "$build/tmp/pb626-build"
sudo install -m 644 display/{pb626-epd.c,pb626-epd.h,pb626-rotation.h,pb626-ddx-fb.h,pb626-x11-epd.c,test-pb626-epd.c,test-pb626-x11-epd.c} "$build/tmp/pb626-build/"
sudo install -d "$build/tmp/pb626-build/uapi"
sudo cp -a "$kernel/uapi/." "$build/tmp/pb626-build/uapi/"
sudo install -m 644 boot/debian/pb626-charge.c display/kaarne/{pb626-battery-sample.h,pb626-fuel-gauge.h} "$build/tmp/pb626-build/"
sudo install -m 644 display/{prepare-matchbox-wm.py,test-matchbox-wm.c,xorg-dummy-pb626-shared.patch,xorg-dummy-pb626-rotation.patch} "$build/tmp/pb626-build/"

in_build /bin/bash -euc '
  cd /tmp/pb626-build
  # Use the target distribution ABI and hardening defaults, retaining the
  # measured baseline optimization levels. Test the same flags as release.
  read -ra cppflags <<< "$(dpkg-buildflags --get CPPFLAGS)"
  read -ra cflags <<< "$(dpkg-buildflags --get CFLAGS)"
  read -ra ldflags <<< "$(dpkg-buildflags --get LDFLAGS)"
  # ARMv7 PB626 uses 4 KiB kernel pages. Keep RELRO and the GNU stack
  # contract while avoiding the default 64 KiB ELF segment padding.
  native_cc() {
    cc "${cppflags[@]}" "${cflags[@]}" "${ldflags[@]}" -Wl,-z,max-page-size=4096 -Wall -Wextra -Werror "$@"
  }
  check_native_elf() {
    readelf -Wl "$1" | awk "
      /LOAD/ {
        loads++; flags=\"\";
        for (i=7; i<NF; i++) flags=flags \$i;
        if (\$NF != \"0x1000\" || (flags ~ /W/ && flags ~ /E/)) bad=1
      }
      /GNU_STACK/ {
        stack++; flags=\"\";
        for (i=7; i<NF; i++) flags=flags \$i;
        if (flags ~ /E/) bad=1
      }
      /GNU_RELRO/ { relro++ }
      END { exit !(loads >= 2 && stack == 1 && relro == 1 && !bad) }
    "
  }
  profile="$1"
  if [[ "$profile" == all || "$profile" == renderer ]]; then
  native_cc -O3 -I uapi pb626-epd.c -o pb626-epd
  native_cc -O3 -DPB626_PACKED_TRANSITIONS -I uapi pb626-epd.c -o pb626-epd-packed
  native_cc -mfpu=neon -O2 pb626-x11-epd.c -o pb626-x11-epd -lX11 -lXext -lXtst -lXdamage -lXfixes -lXrandr -lm
  native_cc -O3 -I uapi test-pb626-epd.c -o test-pb626-epd
  native_cc -mfpu=neon -O2 test-pb626-x11-epd.c -o test-pb626-x11-epd -lX11 -lXext -lXtst -lXdamage -lXfixes -lXrandr -lm
  ./test-pb626-epd
  native_cc -O3 -DPB626_PACKED_TRANSITIONS -I uapi test-pb626-epd.c -o test-pb626-epd-packed
  ./test-pb626-epd-packed
  ./test-pb626-x11-epd
  test "$(./pb626-epd --protocol)" = pb626-epd-shm-5
  test "$(./pb626-epd-packed --protocol)" = pb626-epd-shm-5
  strip pb626-epd pb626-epd-packed pb626-x11-epd
  for binary in pb626-epd pb626-epd-packed pb626-x11-epd; do
    check_native_elf "$binary"
  done
  fi
  if [[ "$profile" == all || "$profile" == charge ]]; then
  # Charger-only UI spends most of its lifetime waiting for events.
  native_cc -Os -ffunction-sections -fdata-sections -Wl,--gc-sections pb626-charge.c -o pb626-charge
  ./pb626-charge --self-test
  cc -O2 -Wall -Wextra -Werror -static -s pb626-charge.c -o pb626-charge-init
  cc -O3 -Wall -Wextra -Werror -static -s -I uapi pb626-epd.c -o pb626-charge-epd
  ./pb626-charge-init --self-test
  test "$(./pb626-charge-epd --protocol)" = pb626-epd-shm-5
  strip pb626-charge
  check_native_elf pb626-charge
  fi
  if [[ "$profile" == all || "$profile" == xorg ]]; then
  # Build against the actual target Xorg module ABI. The vendor package is
  # retained unmodified, and the private module is not selected by default.
  apt-get source --only-source xserver-xorg-video-dummy=1:0.4.0-1
  cd xserver-xorg-video-dummy-0.4.0
  cp ../pb626-ddx-fb.h src/
  patch --fuzz=0 -p1 < ../xorg-dummy-pb626-shared.patch
  patch --fuzz=0 -p1 < ../xorg-dummy-pb626-rotation.patch
  autoreconf -fi
  ./configure --prefix=/usr
  make -j2
  test -s src/.libs/dummy_drv.so
  strip --strip-unneeded src/.libs/dummy_drv.so
  cd ..
  fi
  if [[ "$profile" == all || "$profile" == matchbox ]]; then
  # Keep the Debian Matchbox configuration; adapt classification and partial dock geometry.
  apt-get source --only-source matchbox-window-manager=1.2.2+git20200512-2
  cd matchbox-window-manager-1.2.2+git20200512
  python3 ../prepare-matchbox-wm.py src/wm.c
  dpkg-buildpackage -b -us -uc
  cd ..
  dpkg-deb -x matchbox-window-manager_1.2.2+git20200512-2_armhf.deb wm-install
  test -x wm-install/usr/bin/matchbox-window-manager
  native_cc -O2 test-matchbox-wm.c -o test-matchbox-wm -lX11
  fi
' bash "$profile"
if [[ "$profile" == all || "$profile" == matchbox ]]; then
    sudo install -m 755 tests/run-x11-test.sh "$build/tmp/pb626-run-x11-test"
    sudo unshare --net -- chroot "$build" /tmp/pb626-run-x11-test \
        /tmp/pb626-build/test-matchbox-wm /tmp/pb626-build/wm-install/usr/bin/matchbox-window-manager
fi
