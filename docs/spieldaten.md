# Spieldaten: Fassung und Aufbau

Die Engine braucht eine eigene Kopie des Spiels. Im Repo liegen keine Spieldateien.

## Geprüfte Fassung

| | |
|---|---|
| Quelle | eigenes Disc-Image, `SHA256 1d1775947fd077c5ecb107c1dd8b98b980954b7d42b4e8f221f3c6e3478c7f8e` |
| Version | 1.0 (Versionsangabe der Spiel-Exe: 1.0.0.0) |
| Sprache | Deutsch: die Stringtabellen in `NameResources.dll` und `InfoCards.dll` tragen die Sprachkennung 1031 |
| Patch | 1.1 liegt vor, ist nicht eingespielt |

Der 1.1-Patch enthält nach dem Inhaltsverzeichnis seines Cabinets nur Programme (`FLServer.exe`, `Common.dll`, `Server.dll`, `RemoteClient.dll`, `DALib.dll`, `Content.dll`, `setupenu.dll`) und Readmes, keine Datendateien. Für eine eigene Engine sind die Daten von 1.0 und 1.1 damit gleich. Gemessen ist das am Patch-Archiv, nicht an einer gepatchten Installation.

## Aus der Disc auspacken

Die Spieldateien stecken in `CAB1.CAB` und `CAB2.CAB` (zusammen 8444 Dateien). Beide mit 7-Zip entpacken und den Inhalt von `Cab1\` und `Cab2\` in denselben Ordner zusammenführen:

```
<Spielordner>/
  DATA/   alle Spieldaten
  EXE/    Programme, Freelancer.ini, Textressourcen (DLLs)
  DLLS/   Content.dll
```

Zum Entwickeln liegt dieser Ordner unter `.local/game/` (nicht eingecheckt). Nichts davon wird ausgeführt.

Die Schriften (`AGENCYB.TTF`, `AGENCYR.TTF`, `ARIALUNI.TTF`) liegen auf der Disc im Ordner `FONTS`, nicht in den Cabinets. `Freelancer.ini` nennt für Schriften den Ordner `DATA\fonts\files\`, der deshalb nach dem Auspacken fehlt. Wohin der Original-Installer die Dateien legt, ist nicht geprüft.

## Bestand

| Endung | Dateien | Inhalt |
|---|---|---|
| `.wav` | 1716 | Klänge und Sprache, 1632 mit MP3-Daten (Formatkennung 0x55), 84 PCM |
| `.thn` | 1516 | Szenenskripte: 1506 Lua-3.2-Bytecode, 10 Lua-Quelltext |
| `.3db` | 1341 | Einzelmodelle (UTF) |
| `.ini` | 1255 | Spieldefinitionen: 1241 binär (BINI), 14 Text |
| `.sur` | 798 | Kollisionsdaten: 781 beginnen mit `vers`, 17 nicht |
| `.ale` | 596 | Effekte (UTF) |
| `.cmp` | 511 | zusammengesetzte Modelle (UTF) |
| `.dfm` | 204 | verformbare Figurenmodelle (UTF) |
| `.utf` | 109 | unter anderem Sprachpakete mit eingebetteten RIFF-Dateien |
| `.mat`, `.txm` | 107, 104 | Materialien und Texturen (UTF) |
| `.sph` | 86 | Planetenkugeln (UTF) |
| `.anm` | 11 | Animationen (UTF) |
| `.wmv` | 3 | Vorspannfilme |

Insgesamt sind 3072 Dateien UTF-Container.
