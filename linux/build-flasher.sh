#!/usr/bin/env bash
# Builds the wInd3x flasher (GPL, freemyipod) from source in a container, and fetches Apple's recovery files.
# Needs podman (or docker: ENGINE=docker) and internet. Touches no iPod.
set -euo pipefail; cd "$(dirname "$0")"; E=${ENGINE:-podman}; mkdir -p src cache
[[ -d src/wInd3x ]] || git clone -q https://github.com/freemyipod/wInd3x.git src/wInd3x
[[ -d src/nano7-untethered ]] || git clone -q https://github.com/olievans123/nano7-untethered.git src/nano7-untethered
git -C src/nano7-untethered checkout -q 5e841bfd9f55ebfcff0c1f5f38467fa0950e1ef8
( cd src/wInd3x; git checkout -qf 3c0f2a6f36424cfa9d6ba5826e9461c45bd551f9
  git apply ../nano7-untethered/untether/patches/wind3x-nano7.patch   # nano 7 support
  git apply ../../flasher-2015.patch                                  # recognise the mid-2015 model after the first step
  mkdir -p cmd/prefetch; cp ../../prefetch.go cmd/prefetch/main.go )
$E run --rm --security-opt label=disable -v "$PWD":/o -e XDG_DATA_HOME=/o/cache registry.fedoraproject.org/fedora:44 sh -ec '
  dnf -qy --setopt=install_weak_deps=False install golang gcc libusb1-devel pkgconf git >/dev/null
  cd /o/src/wInd3x; export GOFLAGS=-buildvcs=false; go build -o /o/wInd3x ./cmd/wInd3x; go run ./cmd/prefetch 2>&1 | grep bytes'
sha256sum wInd3x | cut -d" " -f1 > wInd3x.sha256; ldd wInd3x | grep -q "not found" && echo "Install libusb1 (Fedora) or libusb-1.0-0 (Debian/Ubuntu) before flashing." || true
echo "Flasher ready: $PWD/wInd3x"
