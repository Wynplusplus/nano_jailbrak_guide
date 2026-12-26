# iPhone OS / iOS on the nano

This is the [iOS on iPod nano](https://github.com/nfzerox/iOSOniPodNano) project. NanoApps already includes its launcher, the **iOS** app. Only the system files are missing.

## Install

1. Download from the [releases page](https://github.com/nfzerox/iOSOniPodNano/releases/latest):
   - `xnu_ios.bin`
   - one system, for example `iOS_3.zip` (iPhone OS 3, the one the project recommends)
2. Unzip it. Copy `xnu_ios.bin` and `iOS 3.img` into the `iOS` folder on the iPod. The image is 4.3 GB, so this takes a few minutes.
3. Eject the iPod.

Take both files from the **same release**, and use a current NanoApps.

## Use

- Open the **iOS** app, choose the version and tap **Boot**. It can take a few minutes.
- To go back, hold **Home + Sleep/Wake** until the iPod restarts.
- Leave **Auto Boot** off until you have gone back and forth at least once.
- Leave **CPU Overclock** at 342 MHz. Higher speeds crash on some iPods.

iPhone OS 2 and 3 run best. iOS 4 to 6 run more apps but are slow with 64 MB of memory.

## Risk

The first release left some 2012 iPods stuck on the Apple logo. The project says this is fixed since 1.0.1. If it happens, its recovery tool is made to repair the iPod without erasing your files (I haven't needed it):

```sh
git clone https://github.com/nfzerox/iOSOniPodNano.git && cd iOSOniPodNano && ./start unbrick
```
