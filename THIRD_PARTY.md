# Third party

## anvil

Fetched at build time, https://github.com/maluramichael/anvil, Apache-2.0.

## Archivo and stb_truetype

Part of anvil, embedded in the launcher. Archivo (https://github.com/Omnibus-Type/Archivo), SIL Open Font License 1.1, text in `NOTICE`. stb_truetype (https://github.com/nothings/stb), public domain.

## SDL2

In the macOS build the library installed by Homebrew, in the Linux download built into the programs, https://www.libsdl.org, zlib license. Not part of this repository.

## FFmpeg

Decodes the films of the game, https://ffmpeg.org, LGPL 2.1 or later. Not part of this repository. In the macOS build the libraries installed by Homebrew (Homebrew's build is GPL 3 or later); without them the films are skipped. The Linux download has an unchanged FFmpeg linked statically, only the demuxer and decoders for those films: `tools/linux/Dockerfile` names the version, its source and how it is configured, so it can be rebuilt with another FFmpeg by `tools/linux_package.py build`.

## dr_mp3

Part of anvil, https://github.com/mackron/dr_libs, public domain or MIT-0. Decodes the sounds and the music of the game.

## Librelancer

The layout of the UTF container, the binary INI format, meshes and materials, the numbering of the resource texts, the sides of a planet, the particle effect files (.ale) with the rules by which their particles move and are drawn, the frame animations of textures and the ID by which voice files name their lines follow what Librelancer reads and draws. The code in `engine/` is written for this project.

MIT License
Copyright (c) Callum McGing, Librelancer Contributors 2013-2026
Portions Copyright (c) Malte Rupprecht 2011-2012

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
