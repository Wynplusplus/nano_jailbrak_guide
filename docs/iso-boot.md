# USB drive and booting ISO files

## As a USB drive

Nothing to install. Plug the iPod in and it shows up as a drive (FAT32, so at most 4 GB per file). The **Files** app on the iPod shows what's on it and opens text files.

## Booting a PC from it

This adds a boot menu that lists the ISO files on the iPod.

```sh
iso-boot/build.sh            # needs podman (or ENGINE=docker); puts EFI/ and ISO/ into to-ipod/
linux/copy-to-ipod.sh        # or copy those two folders to the iPod yourself
```

1. Put `.iso` or `.img` files into the `ISO` folder on the iPod and eject it.
2. Plug it into the PC and wait until the iPod shows that it's connected.
3. Restart the PC, open its boot menu and choose the iPod.

**Limits**
- UEFI computers only, with **Secure Boot off**.
- Each file must be under 4 GB.
- It works for Linux images that support being started from an ISO file. Fedora Workstation 44 reached its desktop in my test. Alpine did not start. The menu also has entries for Ubuntu, Debian and Arch, which I haven't tested.
- **Windows ISOs don't work.**
- I tested this in a virtual PC with a copy of the iPod's drive, **not yet by booting a real PC** from the iPod. Some PCs may not see it in time.
