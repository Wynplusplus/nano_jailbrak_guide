# iPod nano 7 jailbreak guide

How to jailbreak an iPod nano (7th generation) and get:

| | What it does | Tested on a real iPod |
|---|---|---|
| **[Homebrew apps](https://github.com/nfzerox/NanoApps)** | NanoApps: 40+ apps and games on the normal Home screen | Yes |
| **[Doom](docs/doom.md)** | Doom, Doom II, TNT and Plutonia with tilt steering | Yes |
| **[My Videos](docs/videos.md)** | Films and TV shows, sorted into seasons, in Apple's own player | Yes |
| **[Themes](docs/themes.md)** | 12 colours, 5 wallpapers, light or dark, in one tap | Not yet, emulator only |
| **[iPhone OS / iOS](docs/ios.md)** | Boots iPhone OS 3 (or 2, 4, 5, 6) next to the normal system | Yes, iPhone OS 3 |
| **[USB drive and ISO boot](docs/iso-boot.md)** | Files on the iPod, and booting a PC from ISO images on it | Drive: yes. Booting: virtual PC only |

![My Videos](images/my-videos.png)

"Tested" means on one mid-2015 iPod nano, flashed from Fedora Linux.

## Before you start

- **This erases the iPod** if it is in Mac format, which it is if it was set up on a Mac. Doom, My Videos and Themes were only tested on FAT32 (Windows format).
- **There is a risk.** You are replacing the system software. It can go wrong, and nobody can promise you a working iPod.
- **Only the 7th generation works:** the tall one with a 2.5-inch touchscreen and a Lightning port, model A1446.
- Charge it first, and plug it straight into the computer, not into a hub.
- Copy off anything you want to keep.

## Step 1: Install the jailbreak

### On Windows or a Mac (easiest)

This is the official NanoApps method. I used the Linux one below, so check the [NanoApps page](https://github.com/nfzerox/NanoApps#download-and-install-nanoapps) if something looks different.

1. **Get the iPod into FAT32.** Restoring it with iTunes or Apple Devices on **Windows** does this. On a Mac, NanoApps itself also works with the Mac format, but the apps in this guide are untested there.
2. **Download the firmware for your model:** [2012](https://github.com/nfzerox/NanoApps/releases/latest/download/NanoApps-2012-Model.ipsw) or [mid-2015](https://github.com/nfzerox/NanoApps/releases/latest/download/NanoApps-2015-Model.ipsw). See [which model do I have?](#which-model-do-i-have)
3. Select the iPod in iTunes, Apple Devices or Finder. Hold **Shift** (Windows) or **Option** (Mac), click **Check for Update**, and choose the file.
4. Download [NanoApps-disk.zip](https://github.com/nfzerox/NanoApps/releases/latest/download/NanoApps-disk.zip), unzip it, and copy its four folders (`Apps`, `Data`, `iOS`, `Library`) to the top level of the iPod's drive.
5. **Eject** the iPod. The new icons appear on the Home screen. If not, open Settings and go back Home, or restart the iPod.

### On Linux

Follow **[docs/linux.md](docs/linux.md)**. It uses the scripts in [`linux/`](linux), which check every download and ask before erasing or writing anything.

## Step 2: Add the apps from this guide

1. Download what you want from [`prebuilt/`](prebuilt): [Doom](prebuilt/Doom.zip), [My Videos](prebuilt/My-Videos.zip), [Themes](prebuilt/Themes.zip).
2. Unzip, and copy the `.nanoapp` folder into `Apps` on the iPod.
3. Do the extra step the app needs:
   - **Doom** needs [your own game files](docs/doom.md).
   - **My Videos** needs [a list of your videos](docs/videos.md).
   - **Themes** needs nothing.
4. **Eject** the iPod, wait until its screen says it can be unplugged, and unplug it.

> **Always eject.** Unplugging too early damaged the drive's file system once while I was making this. The files had to be copied again.

## Which model do I have?

| | 2012 | Mid-2015 |
|---|---|---|
| Original Apple software | 1.0.x | 1.1.2 |
| Colours sold | slate, silver, blue, green, yellow, pink, purple, red | space grey, silver, gold, pink, blue, red |

Settings > General > About shows the software version. **Don't trust the first line of a flashing log:** both models call themselves "2012" in DFU mode, and only the next step tells them apart. In the NanoApps release used here (24 December 2026) the firmware inside both downloads is the same file, byte for byte.

## Something went wrong?

See **[docs/troubleshooting.md](docs/troubleshooting.md)**, including how to go back to Apple's software.

## Building the apps yourself

```sh
apps/build.sh      # needs podman (or ENGINE=docker); writes prebuilt/*.zip
```

The apps are written for NanoApps commit `31946cd` on iPod software 1.1.2 (39A10023). They call system functions at fixed addresses, so they will not work on other versions. If an app won't open with a newer NanoApps, use [this NanoApps release](https://github.com/nfzerox/NanoApps/releases/tag/build-31946cd88c9f54d0fd9f0f5517c1e78a2f99138e). How they work inside is in [docs/how-it-works.md](docs/how-it-works.md).

## What is not in here

No Apple software, no Doom game files, no iOS images and no videos. The scripts and links fetch what is free to download from its own source. The rest you need to own.

## Credits

- [NanoApps](https://github.com/nfzerox/NanoApps) and [iOS on iPod nano](https://github.com/nfzerox/iOSOniPodNano) by nfzerox and contributors (MIT): the jailbreak, the app SDK and iOS. The way My Videos talks to the media player comes from its Cover Flow extension.
- [wInd3x](https://github.com/freemyipod/wInd3x) by freemyipod (GPL): the exploit and flasher used on Linux.
- [nano7-untethered](https://github.com/olievans123/nano7-untethered) by olievans123: the nano 7 patch for wInd3x and the media library signature code.
- [doomgeneric](https://github.com/ozkl/doomgeneric) by ozkl, based on Chocolate Doom and id Software's source (GPL-2.0).
- Icons: Font Awesome Free (CC BY 4.0). Text: Noto Sans (OFL 1.1).

Doom (`apps/doom`) is under the [GPL-2.0](apps/doom/LICENSE).

Not affiliated with Apple or id Software.
