# TINY TURBO 4K

A top-down toy-car racer that fits in 4 KB. There are two builds:

- **`tinyturbo_tiny.exe` (4095 bytes):** the full version, with finer texture detail and a voice. Windows' built-in voice says "three, two, one, go!" at the start and "finish" when you cross the line. It uses Crinkler's `/TINYIMPORT`, which a future Windows update could break, and it needs Windows 8 or later.
- **`tinyturbo.exe` (4071 bytes):** the safe fallback. It uses standard imports and drops those two extras: textures are a little smoother, and there is no voice, so the countdown ticks instead. With standard imports the voice would cost about 100 bytes, and only 25 are free.

Both exes are built from the same source. The exe contains no art, sound or data files. The game generates all of it at runtime.

## Controls

| Screen | Key | Action |
|---|---|---|
| Grid (start screen) | Left / Right | Choose track (1–256) |
| Grid | Up / Down | Choose car (1–64) |
| Grid | Enter | Start the race (3-2-1-GO countdown) |
| Grid | Esc | Quit |
| Race | Up / Down | Accelerate / brake and reverse |
| Race | Left / Right | Steer |
| Race | Esc | Back to the grid |
| Finished | Enter | Back to the grid (winning moves you to the next track) |

The game reads the keyboard with `GetAsyncKeyState`, so keys work even when the window doesn't have focus.

## What's in it

- **256 tracks.** Each track number seeds a closed loop built from random harmonics, and about one in four is a figure-8 with a crossing. Road width varies from 20 to 28 px. Tracks cycle through 8 themes: garden, wood table, kitchen tiles, beach, snow (slippery), pool table, lava and carpet. Each theme has its own sine-warped texture, road surface and shaded scenery balls with shadows. The drivable area is a 60 px band around the track, and its fence is drawn as a darker edge.
- **64 cars.** Each design has its own length and width, a closed or open-wheel layout, a cockpit, a stripe, head and tail lights, and colours. The speed, acceleration and grip stats always add up to the same total, so every car trades one against the others.
- **Racing.** You start at the back of a 4-car grid for a 3-lap race. The HUD shows lap, time and position (P1–P4), plus a minimap with car dots. The 3 AI drivers follow their own racing lines, brake for corners and slow down when far ahead. Cars bump each other with soft collisions, bounce off the fence and leave skid marks that stay on the track.
- **Sound.** Audio streams at 32 kHz. The engine pitch follows your speed, tyres screech in slides, bumps and crashes make noise. In the full build the Windows speech engine (SAPI 5) speaks the countdown and says "finish" when you complete the race. If no voice is installed, the game simply stays silent there. The voice trails the on-screen number by about 0.3 s, which is normal speech-engine latency.

## Build

Requirements: Visual Studio 2022 Build Tools (x86 MSVC and the Windows SDK). Crinkler 3.0b is included as `tools\crinkler.exe` (its Win64 build, from github.com/runestubbe/Crinkler), with its license in `tools\crinkler-LICENSE.txt`. The sizes below depend on this exact Crinkler version.

```
build.bat tiny     -> tinyturbo_tiny.exe (4095 bytes): full features with /TINYIMPORT
build.bat          -> tinyturbo.exe (4071 bytes): safe imports, compiled with /DSLIM
                      (no texture detail, no voice: countdown ticks instead)
build.bat test 5   -> build\test.exe: headless autopilot race on track 6 (also dumps countdown audio to WAV)
tools\runtest.ps1 -Track 5   builds and runs that test, prints the lap log and saves PNG screenshots
tools\ablate.py <list.py>    measures each feature's compressed size by removing it from a copy
                             (set ABL_CL=/DSLIM, ABL_LINK=/TINYIMPORT or ABL_MODE=VERYSLOW to match a build)
```

## How it fits in 4 KB

- **Crinkler** replaces the linker. It compresses with context modelling and runs `/COMPMODE:VERYSLOW /TRANSFORM:CALLS /UNALIGNCODE /ORDERTRIES:6000`. `tinyturbo.exe` uses the safe hash import. `tinyturbo_tiny.exe` uses `/TINYIMPORT`, which drops the import hashes to save about 96 bytes, and spends them on texture detail and the voice.
- **Unusual compiler flags.** The build uses `/Os /Oi` without the global optimizer (`/Og`). The generated code is bigger before compression but much more regular, so it compresses better. On the same source, `/O1` gave 5835 bytes against 5218 for this setting. Hand-written assembly was tried and compressed worse than the compiler's code.
- **Integer math.** The car physics uses fixed-point integers, and a 4096-step sine table plus a square-root table replace the trig and sqrt calls. This removed the x87 float compares and float-to-int conversion calls, which are expensive here.
- **One packed distance field.** A single integer per world pixel stores `distance² << 16 | nearest track point`. It drives the road, kerb, dash and start-line drawing, the fence collisions and lap progress.
- **Text and voice through Windows.** GDI fonts draw all the text, and the menu is the race view itself: the grid screen with overlays. The voice is Windows' own speech engine, called through `ISpVoice::Speak` (vtable slot 20), and the exe stores only the words. The voice object is requested by the generic `IUnknown` interface ID, because the speech object hands back the same pointer it gives for `ISpVoice`, and that mostly-zero ID compresses 13 bytes smaller. `ole32` only forwards the COM calls, so they are imported straight from `combase.dll`.
- **Measured cuts.** Every feature kept or cut was chosen by measuring its compressed cost with `tools\ablate.py`.

At runtime the game uses about 215 MB of RAM, mostly the decompressor's hash table. It opens a borderless topmost fullscreen window, and the internal resolution is 480 px wide, with the height following the monitor's aspect ratio.
