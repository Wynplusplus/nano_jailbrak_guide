# Installing from Linux

Tested on Fedora 44 with a mid-2015 iPod nano. You need `podman` (or Docker), `git`, `curl`, `unzip`, `python3`, `usbutils`, `dosfstools`, `eject` and `udisks2`, about 3 GB of free space, and 18 GB more if you want a backup.

## Prepare (does not touch the iPod)

```sh
git clone https://github.com/Wynplusplus/nano_jailbrak_guide.git
cd nano_jailbrak_guide/linux
./get-firmware.sh        # NanoApps firmware and apps, checked against known checksums
./build-flasher.sh       # builds the wInd3x flasher from source
```

With Docker, use `ENGINE=docker ./build-flasher.sh`.

Everything that will be copied is now in `to-ipod/`. You can add more to it first: [Doom](doom.md) or the [ISO boot menu](iso-boot.md). To include the apps from this guide:

```sh
for z in ../prebuilt/*.zip; do unzip -qo "$z" -d ../to-ipod/Apps; done
```

## Install

Unplug other Apple devices and close anything that is using the iPod.

### Quick way: everything at once, no backup

```sh
sudo ./ipod.sh install
```

It asks you to type `ERASE` before formatting and `FLASH` before writing the firmware. If it stops partway, run the same command again; it continues where it can.

### Careful way: one step at a time

```sh
sudo ./ipod.sh backup        # reads the whole iPod twice and compares (18 GB)
sudo ./ipod.sh check         # tests the button combination, writes nothing
sudo ./ipod.sh format        # ERASES the iPod and makes it FAT32
```

Unplug the iPod, restart it (hold **Home + Sleep/Wake** until the Apple logo) and check that it starts normally, with no music on it. **If it doesn't, stop** and use `restore-backup`. Then:

```sh
sudo ./ipod.sh flash         # installs the jailbreak
./copy-to-ipod.sh            # after it has restarted: copies the apps
```

### The buttons

When the script asks, hold **Home + Sleep/Wake** for about 10 seconds, until the screen goes black **and stays black**, then let go. If you see the Apple logo, you held them too long or too short; try again.

During the flash:
- The iPod disappears as a drive. That's expected.
- Messages such as `libusb: interrupted [code -10]` or one `pipe error` are normal if the percentage keeps rising.
- Don't unplug anything or press any button until it says `FLASHED`.

## Going back

```sh
./get-firmware.sh --stock           # once: downloads Apple's original 1.1.2
sudo ./ipod.sh flash-stock          # puts Apple's software back
sudo ./ipod.sh restore-backup       # puts everything back, if you made a backup
```

I have only tested these two against disk images, not on the iPod.

## Checking the scripts

`./test.sh` runs `ipod.sh` against disk images with a pretend flasher. It needs no iPod. For all of it to pass, run `./get-firmware.sh --stock` first.
