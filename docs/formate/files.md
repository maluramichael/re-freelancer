# Files, models, textures, texts

## UTF (proven)

A tree of folders and files. Used by `.utf`, `.cmp`, `.3db`, `.dfm`, `.mat`, `.txm`, `.ale`, `.sph`, `.anm`. Reader: `engine/assets/utf.cpp`.

Header (56 bytes): signature `UTF `, version `0x101`, then offset and size of the node block, one unused field, size of a node entry (44), offset, reserved and used size of the name block, offset of the data block, two unused fields and a timestamp.

Node entry, the first 28 bytes: offset of the next sibling (0 = none), offset of the name, flags (`0x10` folder, `0x80` file), unused, offset of the first child (folder) or of the data (file), reserved size, used size. All offsets are relative to their block. Names are compared without regard to upper and lower case.

## BINI and text INI (proven)

Reader: `engine/assets/ini.cpp`. Both forms give sections with entries and values; order and repeated names are kept.

BINI: signature `BINI`, version 1, offset of the string block. Then sections up to the string block: name (u16, offset in the string block), number of entries (u16). Per entry: name (u16), number of values (u8). Per value: type (u8) and content: 0 bool (1 byte), 1 integer (4 bytes), 2 float (4 bytes), 3 string (4 bytes offset).

Text INI: `;` starts a comment, `[;Name]` switches off a whole section, values are separated by commas.

## The way into the data (proven)

`EXE/Freelancer.ini` names the data folder in the section `[Freelancer]` (`data path`, relative to `EXE`), all data files in `[Data]` (relative to the data folder, with `\` and in any case) and in `[Resources]` six DLLs with names and texts. Reader: `engine/data/install.cpp`.

## Models, materials, textures

Field names and layout come from Librelancer (MIT), see `quellen.md`. "Proven" means: measured on the game data.

| What | Layout | State |
|---|---|---|
| Mesh (`VMeshData`) | 16 bytes header (number of groups, indices, vertex format, vertices), 12 bytes per group, 16-bit indices, vertices as the format says | proven: all 1852 models load, no triangle points out of its mesh |
| Base vertex | start of the `VMeshRef` plus start of the group | proven on the fighter `li_fighter`: only so do triangles and normals fit together |
| Mesh name | CRC-32 over the name in lower case, table with sign-preserving shift | proven: all references of the fighter find their mesh |
| Triangles | counterclockwise from the front, +Y up, nose of the ship along -Z | proven on the fighter |
| Joints (`Cmpnd/Cons`) | `Fix`, `Rev`, `Pris`, `Sphere`, `Loose` with names, origin, offset, 3x3 rotation by rows | layout proven, sense of rotation checked on the picture; for `Rev` and `Pris` after that the axis (in the space of the parent), smallest and largest value: proven, the motions stay within these limits |
| Motions (`Animation/Script/<Name>`) | as in `.anm` ([bases.md](bases.md)), one `Joint map` per joint; kind 1 is the way from the rest position in radians or metres, kind 4 the rotation from the rest position | proven on 181 models; wheels jump from +π to -π |
| What sets them off | fourth value of `docking_sphere`, `open_anim`, `bay_door_anim`, `use_animation` in `[Gun]` and `[InternalFX]`, `animation` in `[Room_Info]` | proven |
| Material | `Type`, `Dt_name`, `Dc`, `Ec` (the light it gives itself, added to what reaches it, before the texture), `Et_name` (a texture that glows, lit windows for example: added after the light and the first texture; a type with `Et` ignores `Ec`, one with `Bt` ignores `Et`); "Two" in the type: both sides | guessed for the two sides; `Ec` and `Et`: read from the code ([original.md](../original.md)), `Ec` also measured on the set of the bar of Manhattan (median error of the light 0.09 with it, 0.32 without) |
| Textures | DDS (DXT1, DXT3, DXT5, uncompressed) and TGA (palette, 16, 24, 32 bit), no run lengths | proven: 6847 of 6847 from all texture libraries decoded. In models, figures and effects the rows of a TGA count as they lie in the file, the flag for the direction in the header does not count (`TgaRows::AsStored`): proven on faces and clothes and on 300 of 334 TGA textures of the room scenes and on the edges of the skies (colour jump between two textures 12,5 instead of 34,4) |

Ships are listed in `DATA/SHIPS/shiparch.ini`: `DA_archetype` is the model, `material_library` the material files.

## Texts, star systems, planets

| What | Layout | State |
|---|---|---|
| Text DLLs | PE file, section `.rsrc`: directory type, name, language. Type 6 string table (blocks of 16 texts, UTF-16), type 23 HTML with XML. Reader: `engine/assets/dll.cpp`, the DLL is never loaded | proven |
| Text number (`ids_name`, `strid_name`) | (place of the DLL << 16) or number in the DLL. Place 0 is `EXE/resources.dll`, the DLLs from `[Resources]` follow from 1 | proven: all 2804 names of the systems and their objects are found |
| `universe.ini` | `[system]` with `nickname`, `file` (relative to the folder of the file), `strid_name` | proven: 53 systems load |
| System file | `[Object]` with `nickname`, `archetype`, `pos`, `rotate` (degrees). Keys and names in any case | proven; order of the rotations (Z, X, Y) from Librelancer, not checked |
| `solararch.ini` | `[Solar]` with `type`, `DA_archetype` (`.cmp`, `.3db`, `.sph`), `material_library` several times | proven |
| Planet (`.sph`) | folder `Sphere`: `Radius`, `M0` to `M5` material names of the six cube faces (+Z, +X, -Z, -X, +Y, -Y), `M6` atmosphere | layout proven; orientation of the faces without a visible seam on the picture, not compared with the original. The atmosphere is not drawn yet |
| Suns | `type = SUN`, effects in the game | not drawn yet, only assumed as a light source at the origin (guessed) |

## Levels of detail

`MultiLevel` of a part holds `Level0`, `Level1` ... (each its own `VMeshRef`, the finest first) and `Switch2`, one float more than there are levels: where each level starts and ends. The exporter's defaults are 0, 100, 1000 ... 1000000; the real distances are `LODranges` in `shiparch.ini`, `solararch.ini` and the equipment files.
