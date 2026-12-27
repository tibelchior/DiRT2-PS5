# DiRT 2 on PS5

Colin McRae: DiRT 2 (PC, v1.1) running natively on a jailbroken PS5, built from
[XITRIX's static recompilation](https://github.com/XITRIX/Dirt-2-Recomp), with
[mihawk-99's PS5 Vulkan stack](https://github.com/mihawk-99/PS5_Vulkan) and DXVK.

**You bring your own game files. Nothing from the game is in this repository.** The build
recompiles your `dirt2_game.exe` on your own computer and packages the result as a PS5 title.

## What you need

- A PS5 with homebrew enabled and a way to launch titles from `/data/homebrew` (tested on
  firmware 11.20 with ShadowMountPlus), and FTP access to the console.
- A computer with **Docker** (macOS, Linux, or Windows with WSL2), about **60 GB** free disk space
  and 16 GB of memory. Apple silicon and x86-64 both work.
- **Colin McRae: DiRT 2**, PC version **1.1** (Steam). Install the game on your computer and copy everything. It is the folder that holds `dirt2_game.exe`. I used a different version, as I had only the original DVD release. So when you run XITRIX's code, if you don't have the Steam 1.1v, you will need to tell AI to ignore the SHA-256 check. Everything else works as expected. The `dirt2_game.exe` in the game folder from the [r/abandonware DiRT download post](https://www.reddit.com/r/abandonware/comments/13ipi6n/dirt_series_download_links/) is the file this port is pinned to (SHA-256 `0e1e3a51…`), and the port was tested with it.
- You should be able to play the game without a disc on your PC - meaning that you have to fix the GFWL problem and disc check before copying to the PS5

## Build

1. Get this repository:

   ```bash
   git clone https://github.com/tibelchior/DiRT2-PS5.git DiRT2-PS5
   cd DiRT2-PS5
   ```

   Or unzip the release's `DiRT2-PS5-v<version>.zip` and `cd` into the folder.

2. Copy your game folder into `gamedata/`, so that `gamedata/Dirt 2/dirt2_game.exe` exists.
3. Optional: put `icon.png` and `wallpaper.png` in `art/` for your own home-screen art, and the
   shader cache files in `cache/` (see the READMEs in those folders).
4. Build:

   ```bash
   ./build.sh
   ```

   The first run downloads and builds the PS5 toolchain (1 to 2 hours), recompiles the game
   (about 5 minutes) and builds the title. Later runs reuse all of that. The result is
   `dist/PPSA99777/`, with your game files already inside it as `Dirt 2/`.

   Steps can also be run alone: `./build.sh toolchain`, `./build.sh lift`, `./build.sh title`.
   Set `NO_GAME=1` to leave the game files out of `dist/`.

## Install on the console

1. Copy `dist/PPSA99777` to `/data/homebrew/PPSA99777` with FTP (about 10 GB).
2. Let ShadowMountPlus rescan, then start **DiRT 2** from the home screen.

Your profile, settings and log are in `/data/homebrew/PPSA99777/data/` (`dirt2.log` is the log).

## Using it

- DualSense: buttons, sticks, triggers and rumble. Menus show PlayStation button icons.
- Creating a profile opens an on-screen keyboard: Cross types, L2 switches capitals,
  Triangle is space, Square deletes, R2 confirms, Circle cancels.
- L3 + R3 (both sticks together), or Options > Graphics > STATISTICS, shows or hides the performance panel: frame
  rate, frame time, CPU and GPU time and their graphs over the last 10 s. CPU is the game's presenting thread; GPU is the part of each frame in which DXVK's GPU queue had work. The row does not
  follow what L3 + R3 does.
- Quitting from the van or the pause menu closes the game cleanly.
- The game outputs at the resolution you pick in the options (1440p works natively).

Optional switch files, empty files or one-line files in the `data/` folder:

| File | Effect |
|---|---|
| `novsync` | turn vertical sync off |
| `fpscap` | frame cap, the number inside the file (for example `30`) |
| `output` | output height: `1080`, `1440` or `2160` |
| `bench` | log extra frame-time detail |
| `nocomcache` | look every Direct3D object up through the locked table, as before (for comparing speed) |
| `sharedcore` | let all threads share all CPUs (by default the frame thread has a core to itself; for comparing speed) |
| `profile` | write a CPU profile to the log; read it with `tools/profile-report.sh dirt2.log` |

## Faster build from a recording (profile-guided optimisation)

After `./build.sh` has run once, the compiler can optimise from a recording of real play.

1. `tools/pgo.sh record` builds a recording title in `dist/pgo-record/`. Copy its `eboot.bin` to
   the console and race for a few minutes. It runs slower than usual, and every 30 seconds
   writes `data/dirt2.profraw` (the log says `pgo: write N done`).
2. Copy `data/dirt2.profraw` back and run `tools/pgo.sh use dirt2.profraw`. It rebuilds
   `dist/` using the recording.

Record again after changing the sources: changed functions are built without the recording.

## Known limits

- Races run at about 50 to 60 fps: the busiest scenes still drop below 60 because the game's main thread
  is the limit, not the GPU.
- Without the shader cache, the first races stutter while shaders compile.
- No system keyboard (the console does not let titles use it); the on-screen keyboard is our own.

## Packaging a release

```bash
tools/package-release.sh 2.0.0
```

writes `dist/DiRT2-PS5-v2.0.0.zip` (the port kit: sources and scripts only) and, when the three
cache files are in `cache/`, `dist/DiRT2-PS5-shader-cache-v2.0.0.zip`.

```bash
tools/package-private.sh 2.0.0
```

zips your built title without the game files, for your own use. **Do not share it:** its
`eboot.bin` holds the game's code recompiled from your `dirt2_game.exe`.

## How it is built

`build.sh` runs a Fedora container: it builds the PS5 toolchain from pinned revisions
(`tools/pins.env`), fetches the upstream recompilation at its pinned commit and applies the PS5
port (`ps5/patches/dirt2`, `ps5/overlay`), recompiles your executable, builds SDL3, OpenAL Soft,
FFmpeg and DXVK (`ps5/patches/dxvk`) for the console and links everything with RADV into a signed title.

See [NOTICE.md](NOTICE.md) for licences and credits.

## Personal Comments
This was coded and tested with a MacBook Pro M4 Pro with 48GB of memory. On slower machines it may take a considerable amount of time to recompile the game code. If you are on a Mac, try the Metal version from XITRIX.
