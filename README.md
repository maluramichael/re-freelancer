# re-freelancer

[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-freelancer) [![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-freelancer)

An own engine for Freelancer (Digital Anvil / Microsoft, 2003), written in C++, for Windows XP and later and natively for macOS. It reads the data files of your own copy of the game. It contains no code from the original executables and no game data.

**State:** just started. The engine reads the file containers and INI files of the game. There is no window yet and nothing to play.

## Requirements

- To run: your own installation of Freelancer. Windows XP SP3 or later. A macOS build is planned and not tested yet.
- To build: Visual Studio 2022 with "MSVC v141 x86/x64" and "C++ Windows XP Support for VS 2017 (v141)", CMake 3.20 or later.

## Build and run

```
pwsh -File tools/build.ps1 -Game "<game folder>"
.local/bin/freelancer.exe -data "<game folder>"
```

Without `-data` the program looks for the game in its own folder. It currently prints which files it could read.

## Credits and legal

Format knowledge comes from the community, above all from Librelancer (see `THIRD_PARTY.md` and `docs/quellen.md`).

Freelancer is a trademark of its rights holders. This project is not affiliated with or endorsed by Microsoft or Digital Anvil. Licensed under Apache-2.0, see `LICENSE` and `NOTICE`.
