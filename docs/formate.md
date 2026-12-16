# Datenformate

Alle Werte sind little-endian. "Belegt" heißt: unser Leser liest damit alle Dateien der Spieldaten (`tests/test_data.cpp`). Herkunft des Aufbaus: [quellen.md](quellen.md).

## UTF (belegt)

Baum aus Ordnern und Dateien. Benutzt von `.utf`, `.cmp`, `.3db`, `.dfm`, `.mat`, `.txm`, `.ale`, `.sph`, `.anm`. Leser: `engine/assets/utf.cpp`.

Kopf (56 Byte): Kennung `UTF `, Version `0x101`, dann Offset und Größe des Knotenblocks, ein ungenutztes Feld, Größe eines Knoteneintrags (44), Offset, reservierte und benutzte Größe des Namensblocks, Offset des Datenblocks, zwei ungenutzte Felder und ein Zeitstempel.

Knoteneintrag, die ersten 28 Byte: Offset des nächsten Geschwisters (0 = keins), Offset des Namens, Flags (`0x10` Ordner, `0x80` Datei), ungenutzt, Offset des ersten Kinds (Ordner) bzw. der Daten (Datei), reservierte Größe, benutzte Größe. Alle Offsets sind relativ zum jeweiligen Block. Namen werden ohne Beachtung der Groß- und Kleinschreibung verglichen.

## BINI und Text-INI (belegt)

Leser: `engine/assets/ini.cpp`. Beide Formen ergeben Abschnitte mit Einträgen und Werten; Reihenfolge und doppelte Namen bleiben erhalten.

BINI: Kennung `BINI`, Version 1, Offset des Stringblocks. Danach bis zum Stringblock Abschnitte: Name (u16, Offset im Stringblock), Anzahl Einträge (u16). Je Eintrag: Name (u16), Anzahl Werte (u8). Je Wert: Typ (u8) und Inhalt: 0 Bool (1 Byte), 1 Ganzzahl (4 Byte), 2 Gleitkomma (4 Byte), 3 String (4 Byte Offset).

Text-INI: `;` leitet einen Kommentar ein, `[;Name]` schaltet einen ganzen Abschnitt ab, Werte sind durch Kommas getrennt.

## Einstieg in die Daten (belegt)

`EXE/Freelancer.ini` nennt im Abschnitt `[Freelancer]` den Datenordner (`data path`, relativ zu `EXE`), in `[Data]` alle Datendateien (relativ zum Datenordner, mit `\` und beliebiger Schreibweise) und in `[Resources]` sechs DLLs mit Namen und Texten. Leser: `engine/data/install.cpp`.

## Noch nicht gelesen

| Format | Stand | Welle |
|---|---|---|
| VMeshData, VMeshRef, Materialien, Texturen | Container gelesen, Inhalt nicht | 1 |
| Stringtabellen und HTML-Ressourcen der DLLs | nicht gelesen | 1 |
| CMP-Zusammenbau (Cmpnd, Gelenke, Hardpoints) | nicht gelesen | 1 |
| SUR | nur an der Kennung unterschieden | 3 |
| THN (Lua 3.2) | nur an der Kennung unterschieden | 4 |
| ALE | Container gelesen | 5 |
| Spielstand `.fl` | nicht untersucht | 4 |
