# Doom

You need your own `DOOM.WAD`, `DOOM2.WAD`, `TNT.WAD` or `PLUTONIA.WAD`. They are in the game's folder if you bought it on GOG or Steam. One is enough.

## Install

1. Copy `Doom.nanoapp` from [Doom.zip](../prebuilt/Doom.zip) into `Apps` on the iPod.
2. Convert your WADs. The iPod's file functions can't jump around inside a big file, so they are cut into small pieces:

   ```sh
   python3 tools/split_wad.py /path/to/ipod/Data/Doom doom=/path/to/DOOM.WAD doom2=/path/to/DOOM2.WAD
   ```

   The names on the left must be `doom`, `doom2`, `tnt` or `plutonia`. On Linux you can use `to-ipod/Data/Doom` instead and let `copy-to-ipod.sh` copy it.
3. Eject the iPod.

## Play

Hold the iPod **sideways, with the Home button on the right**.

| | |
|---|---|
| Turn | Tilt it like a steering wheel |
| Walk and sidestep | Drag on the left side |
| Shoot, choose in menus | **FIRE** |
| Open doors | **USE** |
| Change weapon | **WEAPN** |
| Menu, map | **MENU**, **MAP** |

On the start screen you can set the turning speed, reverse the tilt, or switch it off.

- The nano has no gyroscope, only a motion sensor that knows which way is down. That's why you turn by tilting.
- **There is no sound.**
- Saving works. Saves are in `Data/Doom/saves`.
- If a game doesn't start, look in `Data/Doom/log.txt`.
