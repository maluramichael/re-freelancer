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
| Hardpoints (`Hardpoints` in CMP und 3DB) | nicht gelesen | 3 |
| Längere Beschreibungen (XML) | als Text gelesen, Auszeichnung nicht ausgewertet | 3 |
| SUR | nur an der Kennung unterschieden | 4 |
| THN (Lua 3.2) | nur an der Kennung unterschieden | 5 |
| ALE | Container gelesen | 6 |
| Spielstand `.fl` | nicht untersucht | 5 |

## Modelle, Materialien, Texturen (Welle 1)

Feldnamen und Aufbau stammen aus Librelancer (MIT), siehe `quellen.md`. "Belegt" heißt: an den Spieldaten gemessen.

| Was | Aufbau | Stand |
|---|---|---|
| Netz (`VMeshData`) | 16 Byte Kopf (Anzahl Gruppen, Indizes, Vertexformat, Vertices), 12 Byte je Gruppe, 16-Bit-Indizes, Vertices nach dem Format | belegt: alle 1852 Modelle laden, kein Dreieck zeigt aus seinem Netz hinaus |
| Basisvertex | Start des `VMeshRef` plus Start der Gruppe | belegt am Jäger `li_fighter`: nur so passen Dreiecke und Normalen zusammen |
| Netzname | CRC-32 über den kleingeschriebenen Namen, Tabelle mit vorzeichenerhaltendem Schieben | belegt: alle Verweise des Jägers finden ihr Netz |
| Dreiecke | von vorn gegen den Uhrzeigersinn, +Y oben, Schiffsnase entlang -Z | belegt am Jäger |
| Gelenke (`Cmpnd/Cons`) | `Fix`, `Rev`, `Pris`, `Sphere`, `Loose` mit Namen, Ursprung, Versatz, 3x3-Drehung zeilenweise | Aufbau belegt, Drehsinn nur am Bild geprüft (vermutet) |
| Material | `Type`, `Dt_name`, `Dc`; "Two" im Typ: beidseitig | vermutet für die Beidseitigkeit |
| Texturen | DDS (DXT1, DXT3, DXT5, unkomprimiert) und TGA (Palette, 16, 24, 32 Bit), keine Lauflängen | belegt: 6847 von 6847 aus allen Texturbibliotheken dekodiert. Ausrichtung nur am Bild geprüft |

Schiffe stehen in `DATA/SHIPS/shiparch.ini`: `DA_archetype` ist das Modell, `material_library` die Materialdateien.

## Texte, Sternsysteme, Planeten (Welle 2)

| Was | Aufbau | Stand |
|---|---|---|
| Text-DLLs | PE-Datei, Abschnitt `.rsrc`: Verzeichnis Typ, Name, Sprache. Typ 6 Stringtabelle (Blöcke zu 16 Texten, UTF-16), Typ 23 HTML mit XML. Leser: `engine/assets/dll.cpp`, die DLL wird nie geladen | belegt |
| Textnummer (`ids_name`, `strid_name`) | (Stelle der DLL << 16) oder Nummer in der DLL. Stelle 0 ist `EXE/resources.dll`, die DLLs aus `[Resources]` folgen ab 1 | belegt: alle 2804 Namen der Systeme und ihrer Objekte werden gefunden |
| `universe.ini` | `[system]` mit `nickname`, `file` (relativ zum Ordner der Datei), `strid_name` | belegt: 53 Systeme laden |
| Systemdatei | `[Object]` mit `nickname`, `archetype`, `pos`, `rotate` (Grad). Schlüssel und Namen in beliebiger Schreibweise | belegt; Reihenfolge der Drehungen (Z, X, Y) aus Librelancer, nicht geprüft |
| `solararch.ini` | `[Solar]` mit `type`, `DA_archetype` (`.cmp`, `.3db`, `.sph`), mehrfach `material_library` | belegt |
| Planet (`.sph`) | Ordner `Sphere`: `Radius`, `M0` bis `M5` Materialnamen der sechs Würfelseiten (+Z, +X, -Z, -X, +Y, -Y), `M6` Atmosphäre | Aufbau belegt; Ausrichtung der Seiten am Bild ohne sichtbare Naht, nicht mit dem Original verglichen. Atmosphäre wird noch nicht gezeichnet |
| Sonnen | `type = SUN`, im Spiel Effekte | noch nicht gezeichnet, nur als Lichtquelle im Ursprung angenommen (vermutet) |

