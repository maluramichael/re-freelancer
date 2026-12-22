# The original program

How the original does something is looked up in a private Ghidra repository, `re-freelancer-ghidra`, which holds the original programs and is not public. Its README has the commands. The engine takes facts from it (formats, rules, numbers), never code.

## What is in it

- 27 programs: `freelancer.exe` and every DLL with game code. `common.dll`, `content.dll`, `server.dll`, `remoteclient.dll`, `dalib.dll` and `flserver.exe` are from patch 1.1, the rest from the 1.0 disc (the patch does not change them).
- 51399 functions, 14340 of them with a name, mostly from exports and class information.
- `freelancer.exe` is not copy protected and analyses like the DLLs.

## Findings

| What | Where | Status |
|---|---|---|
| Name CRC of meshes and materials: lower-case, sign-extending table (`name_crc` in the engine) | `dacom.dll` `0x065b60f0` `NameCrc32`, export `DACOM_CRC::GetCRC32` | read from the code |
| Game id of a nickname (voice line nodes) | `common.dll` `0x0630d1f0` `CFLIDMaker::CreateStaticID`, export `CreateID` | read from the code |
| Savegame cipher (`FLS1`), the same call encrypts and decrypts | `server.dll` `0x06d48b60` `FlsCipher` | read from the code |
| Character file: load, create, save | `server.dll` `0x06d4a5d0`, `0x06d4b790`, `0x06d4ccd0` | assumption, from callers |

The formats behind these are described in [formate.md](formate.md).
