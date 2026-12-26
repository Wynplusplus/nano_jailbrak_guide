# My Videos

Lists your films and TV shows, splits shows into seasons, and starts them in Apple's own player. I made it because the built-in Videos app wouldn't open **TV Shows** with 39 episodes on my iPod.

![My Videos](../images/my-videos.png)

It plays only what is in the iPod's media library. Files that you just copy onto the drive don't show up.

## 1. Put videos on the iPod

Sync them with iTunes, Apple Devices or Finder as usual. In iTunes, set each episode's media kind to *TV Show* and fill in show, season and episode.

The iPod plays H.264 video with AAC sound. These settings played well and are small enough for its 240 x 432 screen:

```sh
ffmpeg -i input.mkv -map 0:v:0 -map 0:a:0 -vf "scale=640:-2,setsar=1" \
  -c:v libx264 -profile:v high -level 3.0 -crf 21.5 -maxrate 1200k -bufsize 2400k -pix_fmt yuv420p \
  -c:a aac -b:a 112k -ac 2 -ar 48000 -movflags +faststart output.mp4
```

Subtitles have to be burned into the picture. For a text subtitle file, add `subtitles=file.srt,` at the start of the `-vf` value.

## 2. Install the app and its list

1. Copy `My Videos.nanoapp` from [My-Videos.zip](../prebuilt/My-Videos.zip) into `Apps` on the iPod.
2. With the iPod plugged in as a drive, run:

   ```sh
   python3 tools/make_catalog.py /path/to/ipod        # on Windows for example: py tools\make_catalog.py E:\
   ```

3. Eject. **Run it again whenever you sync**, because the list doesn't update itself.

**To split one long season into parts,** write a small file and add `--seasons seasons.json`:

```json
{"Example Show": [["The Beginning", 1, 13], ["The Middle Part", 14, 24], ["The Finale", 25, 39]]}
```

## Using it

- Tap a title to play it. To go back a page, tap the arrow or swipe right.
- **Continue** on the first page reopens the last thing you played.
- A dot marks what you have opened before.
- "Could not play" with a number: 3 means that the video is no longer in the library, so make the list again. For anything else, look in `Data/Videos/log.txt`.

## Linux without iTunes (experimental)

`tools/build_library.py` writes the iPod's media library itself. It's how the videos got onto my iPod, but the script here is a more general version. It gives the same result for my library, and several seasons are only tested on a PC.

**It replaces the whole library.** Music and videos that aren't in your list disappear from it.

You need:
1. **A template:** the folder `iPod_Control/iTunes/iTunes Library.itlp` from this iPod, from when iTunes had synced **at least one video** to it. Copy it to your PC before you erase the iPod.
2. **The signature library,** built from nano7-untethered. After `linux/build-flasher.sh` its source is in `linux/src`:

   ```sh
   gcc -O2 -shared -fPIC -o libhashab.so linux/src/nano7-untethered/music-sync/hashab/*.c
   ```
3. **The iPod's USB serial:** `lsusb -v -d 05ac:1267 2>/dev/null | grep iSerial` (16 characters)
4. **A list of videos** as JSON. The format is at the top of the script.

```sh
python3 tools/build_library.py /path/to/ipod SERIAL media.json "/path/to/iTunes Library.itlp" ./libhashab.so
python3 tools/make_catalog.py /path/to/ipod
```

Then eject and wait. If the iPod doesn't like the result, plug it in and delete `iPod_Control/iTunes`.
