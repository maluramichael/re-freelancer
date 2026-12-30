# Game data: edition and layout

The engine needs your own copy of the game. There are no game files in the repo.

## Tested edition

| | |
|---|---|
| Source | own disc image, `SHA256 1d1775947fd077c5ecb107c1dd8b98b980954b7d42b4e8f221f3c6e3478c7f8e` |
| Version | 1.0 (version of the game exe: 1.0.0.0) |
| Language | German: the string tables in `NameResources.dll` and `InfoCards.dll` carry the language ID 1031 |
| Patch | 1.1 is at hand, it is not applied |

According to the table of contents of its cabinet, the 1.1 patch holds only programs (`FLServer.exe`, `Common.dll`, `Server.dll`, `RemoteClient.dll`, `DALib.dll`, `Content.dll`, `setupenu.dll`) and readmes, no data files. For an engine of our own the data of 1.0 and 1.1 are therefore the same. This was measured on the patch archive, not on a patched installation.

## Unpack from the disc

The game files are in `CAB1.CAB` and `CAB2.CAB` (8444 files together). Unpack both with 7-Zip and merge the contents of `Cab1\` and `Cab2\` into the same folder:

```
<game folder>/
  DATA/   all game data
  EXE/    programs, Freelancer.ini, text resources (DLLs)
  DLLS/   Content.dll
```

For development this folder is in `.local/game/` (not checked in). Nothing of it is run.

The fonts (`AGENCYB.TTF`, `AGENCYR.TTF`, `ARIALUNI.TTF`) are on the disc in the folder `FONTS`, not in the cabinets. `Freelancer.ini` names the folder `DATA\fonts\files\` for fonts, which is therefore missing after unpacking. Where the original installer puts the files is not checked.

## Inventory

| Extension | Files | Content |
|---|---|---|
| `.wav` | 1716 | sounds and speech, 1632 with MP3 data (format tag 0x55), 84 PCM |
| `.thn` | 1516 | scene scripts: 1506 Lua 3.2 bytecode, 10 Lua source |
| `.3db` | 1341 | single models (UTF) |
| `.ini` | 1255 | game definitions: 1241 binary (BINI), 14 text |
| `.sur` | 798 | collision data: 781 start with `vers`, 17 do not |
| `.ale` | 596 | effects (UTF) |
| `.cmp` | 511 | compound models (UTF) |
| `.dfm` | 204 | deformable character models (UTF) |
| `.utf` | 109 | among others speech packs with embedded RIFF files |
| `.mat`, `.txm` | 107, 104 | materials and textures (UTF) |
| `.sph` | 86 | planet spheres (UTF) |
| `.anm` | 11 | animations (UTF) |
| `.wmv` | 3 | intro films |

In total 3072 files are UTF containers.
