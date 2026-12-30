# Linux build

The engine, the game, the launcher and the tests build natively on Linux with gcc or clang and SDL2, without Wine. As of 2026-12-30. There is no setup: a release carries an archive (from the next release on), or you build it yourself.

## Download

`re-freelancer-linux-x86_64.tar.gz` holds `freelancer`, `re-freelancer-launcher`, the licences and a `README.txt` with the steps.

1. Unpack it to a folder you may write to: settings, saved games and the log are kept beside the programs.
2. Start `./re-freelancer-launcher`, choose the folder of your copy of the game (with `EXE` and `DATA`) and press Play. That folder can lie anywhere, for example where Steam's Proton, Lutris or Wine installed it. It is only read. The launcher also takes a game folder it lies in without asking.
3. In Steam, also on a Steam Deck in desktop mode: Games, "Add a Non-Steam Game to My Library", "Browse", choose `re-freelancer-launcher`. Do not force a compatibility tool for it.

Needed from the system: glibc 2.28 or newer (Debian 10, Ubuntu 20.04, Fedora 29, SteamOS 3), FreeType (`libfreetype.so.6`), fontconfig (`libfontconfig.so.1`), X11 or Wayland and OpenGL 3.3. SDL2 is built in, and so are the decoders of FFmpeg for the films, no FFmpeg package is needed.

`tools/linux_package.py build --version <x.y.z>` builds the archive in the container of `tools/linux/Dockerfile` (AlmaLinux 8, needs Docker), `tools/linux_package.py try` starts both programs in a fresh container of another distribution. The job `linux` of `.github/workflows/build.yml` does the same and attaches the archive to a release.

## Build and start

Requirements: CMake 3.20 or later, a C++17 compiler, git, and the development files of SDL2, FreeType and fontconfig. FFmpeg 5.1 or later with `pkg-config` adds the films, without it the game skips them. The list the CI uses on Ubuntu 24.04:

```
sudo apt-get install -y cmake clang libsdl2-dev libgl1-mesa-dev libfreetype-dev libfontconfig1-dev libpng-dev
```

```
sh tools/build-linux.sh              # builds into .local/bin-linux
sh tools/build-linux.sh -t           # and runs all tests
sh tools/build-linux.sh -t launcher  # only the cases with this in their name
cp .local/bin-linux/freelancer .local/bin-linux/re-freelancer-launcher "<game folder>/"
"<game folder>/re-freelancer-launcher"
```

The launcher takes the game it lies beside, writes `freelancer.ini` next to itself and Play starts `freelancer` from the same folder. The game folder is your own installation with `EXE` and `DATA` (capitals do not matter, the engine finds the files either way). `freelancer` also runs without the launcher.

"Browse" opens the folder dialog of `zenity` or `kdialog`; without either, type the folder.

## What differs from Windows

The platform parts are those of macOS ([macos.md](macos.md)) with two exceptions: text comes from the fonts of the system through fontconfig and FreeType, and the picture is drawn with OpenGL 3.3.

## OpenGL renderer

`render/gl_renderer.cpp` draws the same `Scene` as the others. `app/display.cpp` takes it if there is a graphics card with OpenGL 3.3; `-renderer gdi` or `renderer=gdi` in `freelancer.ini` forces software. Without a card the game prints `drawing in software` and the reason. That includes Mesa's llvmpipe, which draws on the processor and is slower than our own software renderer.

- **Same arithmetic as in software:** the shaders (`render/gl_shader.h`) repeat the steps of `soft_renderer.cpp` as the Metal ones do. Textures are whole numbers (`GL_R32UI`), the shader blends the four texels itself. What a draw tells the card is the same for Metal and OpenGL (`render/card_frame.h`).
- **Blending** is the card's: OpenGL 3.3 cannot read the target pixel in the shader. A mixed pixel may be one level off.
- **Difference** (`tests/test_opengl.cpp`, the cases are those of Metal in `tests/card_cases.cpp`): none for flat triangles and textures one to one. Scenes from the game data, share of the pixels:

| Card | At all | By more than one level | By more than 12 |
|---|---|---|---|
| Radeon Vega, Mesa 26.3 | up to 1.3 % | up to 0.009 % | up to 0.007 % |
| llvmpipe (only in tests) | up to 38 % | up to 0.05 % | up to 0.008 % |
| Apple M5 Max (only in tests) | up to 0.06 % | up to 0.010 % | up to 0.008 % |

- **Window:** every frame goes into a framebuffer object and from there into the window. If the card cannot draw, a window without OpenGL takes its place, for the pictures of the software renderer.

Frame times on a PC with a Radeon Vega (in the processor, 12 threads), 2026-12-30, middle one of several frames, including the way back into memory (`data_opengl_frame_times` prints them):

| Picture | Menu, OpenGL | Menu, software | Flight, OpenGL | Flight, software |
|---|---|---|---|---|
| 1280x720 | 1.2 ms | 7.5 ms | 1.4 ms | 14 ms |
| 1920x1080 | 2.8 ms | 15 ms | 3.9 ms | 32 ms |
| 3840x2160 | 7.0 ms | 54 ms | 10 ms | 139 ms |

With all that the game does for a frame, the flight at 1280x720 takes 1.8 ms: real time needs less than 16.7 ms at 60 pictures a second.

## Tested

On Arch Linux (x86_64, gcc 16.2, sdl2-compat 2.32, FFmpeg 9.1) over SSH, with a virtual screen and without sound: all 404 test cases pass with game data (2026-12-30), the launcher finds the game beside it, and Play starts the game with the chosen settings and switches. The CI (`.github/workflows/platforms.yml`) builds with clang on Ubuntu 24.04 and runs the launcher tests that need no game data.

The archive (2026-12-30, built on arm64 under Docker): the tests without game data pass in the build container, both programs start on Debian 12 and Fedora 41 on a virtual screen, the game draws its menu with game data, and the three films decode with the built-in FFmpeg.

Not tried: a Steam Deck, a visible window on a real desktop (X11 or Wayland), sound and films by ear and eye, the folder dialog, a gamepad, other distributions.
