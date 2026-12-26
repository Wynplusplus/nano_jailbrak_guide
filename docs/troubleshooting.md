# Troubleshooting

**Restart the iPod:** hold **Home + Sleep/Wake** until the Apple logo appears. This fixes most freezes and also leaves DFU mode.

| Problem | Try this |
|---|---|
| New apps don't appear | Open Settings and go back Home, or restart. Check that the folder is `Apps/Name.nanoapp/`, not one folder deeper |
| No homebrew icons at all | The firmware step was missed. The apps need both the firmware and the folders |
| The iPod only charges and shows no drive | It was ejected. Unplug it and plug it in again |
| Files are missing after unplugging | It was unplugged too early. Repair the drive (Linux: `sudo fsck.vfat -a /dev/sdX1`, Windows: right-click the drive > Properties > Tools > Check), then copy the files again |
| "TV Shows" doesn't open in Apple's Videos app | Use [My Videos](videos.md) |
| A video is missing in My Videos | Run `make_catalog.py` again |
| Blank screen after closing a video | Press Home and open the app again |
| Flashing on Linux stops partway | Leave the iPod plugged in, don't press anything, and run the same command again. Logs are in `linux/logs/` |
| The iPod doesn't enter DFU mode | Hold both buttons for about 10 seconds until the screen is black and stays black. Plug it straight into the PC |

## Going back to Apple's software

- **Windows or Mac:** restore the iPod with iTunes, Apple Devices or Finder. This erases it.
- **Linux:** see [Going back](linux.md#going-back).

## Stuck on the Apple logo

After using iOS, use the [recovery tool](ios.md#risk) first. It's made to keep your files. Otherwise put the iPod into DFU mode and restore it as above.
