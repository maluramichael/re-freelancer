# Dateien, Modelle, Texturen, Texte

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

## Modelle, Materialien, Texturen (Welle 1)

Feldnamen und Aufbau stammen aus Librelancer (MIT), siehe `quellen.md`. "Belegt" heißt: an den Spieldaten gemessen.

| Was | Aufbau | Stand |
|---|---|---|
| Netz (`VMeshData`) | 16 Byte Kopf (Anzahl Gruppen, Indizes, Vertexformat, Vertices), 12 Byte je Gruppe, 16-Bit-Indizes, Vertices nach dem Format | belegt: alle 1852 Modelle laden, kein Dreieck zeigt aus seinem Netz hinaus |
| Basisvertex | Start des `VMeshRef` plus Start der Gruppe | belegt am Jäger `li_fighter`: nur so passen Dreiecke und Normalen zusammen |
| Netzname | CRC-32 über den kleingeschriebenen Namen, Tabelle mit vorzeichenerhaltendem Schieben | belegt: alle Verweise des Jägers finden ihr Netz |
| Dreiecke | von vorn gegen den Uhrzeigersinn, +Y oben, Schiffsnase entlang -Z | belegt am Jäger |
| Gelenke (`Cmpnd/Cons`) | `Fix`, `Rev`, `Pris`, `Sphere`, `Loose` mit Namen, Ursprung, Versatz, 3x3-Drehung zeilenweise | Aufbau belegt, Drehsinn am Bild geprüft; bei `Rev` und `Pris` dahinter Achse (im Raum des Elternteils), kleinster und größter Wert: belegt, die Bewegungen bleiben in diesen Grenzen |
| Bewegungen (`Animation/Script/<Name>`) | wie in `.anm` ([bases.md](bases.md)), je Gelenk ein `Joint map`; Art 1 ist der Weg ab der Ruhelage in Radiant oder Metern, Art 4 die Drehung ab der Ruhelage | belegt an 181 Modellen; Räder springen von +π auf -π |
| Wer sie auslöst | vierter Wert von `docking_sphere`, `open_anim`, `bay_door_anim`, `use_animation` in `[Gun]` und `[InternalFX]`, `animation` in `[Room_Info]` | belegt |
| Material | `Type`, `Dt_name`, `Dc`, `Ec` (the light it gives itself, added to what reaches it, before the texture), `Et_name` (a texture that glows, lit windows for example: added after the light and the first texture; a type with `Et` ignores `Ec`, one with `Bt` ignores `Et`); "Two" im Typ: beidseitig | vermutet für die Beidseitigkeit; `Ec` and `Et`: read from the code ([original.md](../original.md)), `Ec` also measured on the set of the bar of Manhattan (median error of the light 0.09 with it, 0.32 without) |
| Texturen | DDS (DXT1, DXT3, DXT5, unkomprimiert) und TGA (Palette, 16, 24, 32 Bit), keine Lauflängen | belegt: 6847 von 6847 aus allen Texturbibliotheken dekodiert. In Modellen, Figuren und Effekten gelten die Zeilen einer TGA so, wie sie in der Datei liegen, das Kennzeichen für die Richtung im Kopf zählt nicht (`TgaRows::AsStored`): belegt an Gesichtern und Kleidung und an 300 von 334 TGA-Texturen der Raumszenen und an den Kanten der Himmel (Farbsprung zwischen zwei Texturen 12,5 statt 34,4) |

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

## Levels of detail

`MultiLevel` of a part holds `Level0`, `Level1` ... (each its own `VMeshRef`, the finest first) and `Switch2`, one float more than there are levels: where each level starts and ends. The exporter's defaults are 0, 100, 1000 ... 1000000; the real distances are `LODranges` in `shiparch.ini`, `solararch.ini` and the equipment files.
