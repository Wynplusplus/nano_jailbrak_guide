#!/usr/bin/env bash
# Builds the USB boot menu (GRUB) and puts it into ../to-ipod. Needs podman (or ENGINE=docker).
set -euo pipefail; cd "$(dirname "$0")"; mkdir -p ../to-ipod/{EFI/BOOT,ISO}
${ENGINE:-podman} run --rm --security-opt label=disable -v "$(cd .. && pwd)":/w registry.fedoraproject.org/fedora:44 sh -ec '
  dnf -qy --setopt=install_weak_deps=False install grub2-efi-x64-modules grub2-tools grub2-tools-extra >/dev/null; cd /w/iso-boot; sh /w/iso-boot/inside.sh'
