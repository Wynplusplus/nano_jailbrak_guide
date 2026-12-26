# How the apps work

For people who want to change them. All addresses are for iPod software 1.1.2 (39A10023) only.

**Base.** The apps use the NanoApps SDK's direct-draw surface: a 240 x 432 framebuffer and a function called about 60 times a second. None of them needs the big widget library, which leaves the memory to the video player and Doom.

**Doom** is doomgeneric with a small C library of its own (`apps/doom/src`). WADs are read in 32 KB pieces through a small cache, because the system's file calls have no seek in the SDK. It runs on its own 96 KB stack, since the system's is too small.

**My Videos** (`apps/my-videos/player.c`) does what Apple's film list does when you tap a title:

1. Create a private view of the media library and filter it: `0x202` without `0x200084` for films, `0x20` for TV.
2. Find the video by its library ID. TV episodes are looked up inside their album, where they are in episode order.
3. Hand it to the media player: queue, post-play, then set the "from the video lists" flag.
4. Open Apple's Now Playing screen, which switches to the video player by itself.

Opening a screen while drawing isn't allowed. So the work is done from a one-shot system timer whose message goes to the system's global controller. The app hooks that controller's message function for a moment and puts it back afterwards.

**Themes** combines three existing settings:

| Setting | Where |
|---|---|
| Colour | set now through the SDK, and saved in `/Library/devcolor`, which NanoApps applies at every start |
| Wallpaper | the system setting `General.Wallpaper`: 0 plain, 1 rays, 2 mesh, 3 circles, 4 neutral |
| Light or dark | `/Data/Settings/theme`, read by the NanoApps SDK |

**My Videos list format** (`/Data/Videos/library.txt`, plain ASCII):

```
F|<library ID, 16 hex digits>|<title>|<year>
S|<show>
N|<season number>|<season name>
E|<library ID>|<episode number>|<title>
```
