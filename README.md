# Halma für GeoWorks 1 – Version 1.0

Das alte Brettspiel um den kürzesten Weg ins gegenüberliegende Haus: auf dem
Sternbrett für 2, 3, 4 oder 6 Spieler, auf dem quadratischen Brett für 2 bis 4.
Jeden Platz kann auch der Computer besetzen, in drei Stärken. Die Figuren hüpfen
federnd von Feld zu Feld, schauen zu, wer gerade zieht, und freuen sich, wenn
sie zu Hause sind. Native 8086-Anwendung für GeoWorks 1.* (Ensemble 1.2 /
GeoWorks 1.28), entstanden aus
[Halma für FreeGEOS](https://github.com/JMGeithain/FreeGEOS-Halma).

![Halma in GeoWorks 1.28](docs/halma.gif)

| Quadrat, 64K-Treiber `BB72_64.GEO` | Stern, VGA 640 x 480 mit 16 Farben |
|---|---|
| ![Quadrat](docs/quadrat-64k.png) | ![VGA](docs/stern-vga.png) |

Fertiges Programm: `HALMA.GEO`. Bedienung und Installation:
[liesmich.txt](liesmich.txt). Änderungen: [CHANGELOG.md](CHANGELOG.md).

## Anders als unter FreeGEOS

- Mit einem Treiber für 64K oder mehr Farben (`BB72_64.GEO`, `VESA64K.GEO` ...)
  zeichnet Halma in echten Farben, sonst mit den 16 GEOS-Farben, gerastert. Es
  erkennt das am Namen des Bildschirms in der `GEOS.INI`, wie GeoMaler und Sandfall.
- Schrift ist Berkeley. Sie endet bei 18 Punkt.
- *Neues Spiel* ist eine Tafel auf dem Brett, die das Programm selbst zeichnet.
- Töne kommen aus dem PC-Lautsprecher.
- Spielstand, Rekorde und Optionen stehen in `GEOWORKS\STATE\HALMA.SAV`.
- Bei den Rekorden zählen nur die eigenen Züge, auch wenn ein anderer angefangen
  hat.

## Regeln

- Ein Schritt auf ein freies Nachbarfeld, oder Sprünge über Figuren (eigene und
  fremde) auf das freie Feld dahinter, so oft es geht. Niemand wird geschlagen.
- Wer im Zielhaus ist, darf darin rücken, es aber nicht verlassen.
- Fertig ist, wessen Zielhaus voll ist. Stehen dort noch fremde Figuren, genügt
  es, wenn mehr als die Hälfte eigene sind.
- Wer von fertigen Figuren endgültig eingesperrt ist, bekommt den nächsten Platz.

## Quelltext

| Datei | Inhalt |
|---|---|
| `app/halma.c` | Konstanten, Texte, Zustand, Eingaben, Spielstand – **hier anfangen** |
| `app/hmregel.c` | Bretter, erlaubte Züge, Computergegner |
| `app/hmlogik.c` | Spielablauf, Bewegung der Figuren |
| `app/hmbild.c`, `app/hmmal.c` | das Brett; Bilder im Speicher zusammensetzen |
| `app/hmtafel.c`, `app/hmneu.c` | Seitentafel, Tafeln, *Neues Spiel* |
| `app/hmton.c` | Klänge |
| `app/geruest.nasm`, `app/geos.h` | Verbindung zu GEOS: Nachrichten, Tick, Kernelaufrufe, Info-Dialog |
| `app/daten.inc`, `app/daten.h` | Farben, Holz, Figur; erzeugt von `tools/make_daten.py` |
| `tools/pack_geo.py` | baut die GEO-Datei: Programm, Menüs, Hilfe, Symbole |
| `tools/geruest.geo` | Oberflächen-Gerüst aus Kugeldrache 1.0 (ohne Code) |

Code und Daten liegen zusammen in einem Segment von höchstens 64 KB, davon sind
nur noch etwa 2 KB frei. Der Stapel liegt woanders. Darum dürfen im C-Teil keine
Zeiger auf lokale Variablen entstehen; alles, wovon eine Adresse gebraucht wird,
ist `static`. Dazu kommen rund 85 KB Speicher für Leinwand, Holz und Figuren, mit
64K Farben 120 KB.

## Bauen und testen

Gebraucht werden `nasm`, `python3` und Open Watcom (`wcc`, `wlink`); das Watcom
aus `~/pcgeos-1-sdk-v2` wird von selbst gefunden.

```sh
sh build.sh            # HALMA.GEO
sh build.sh alles      # dazu Bilddaten und Symbol neu (numpy, pillow)
sh tests/test.sh       # Emulator-Test (unicorn, pillow), dauert lange
sh tools/make_release.sh 1.0   # ZIP für ein Release nach out/
```

## Stand

Geprüft in GeoWorks 1.28: in Basebox mit `BB72_64.GEO` (1080 x 607) und unter
DOSBox 0.74 mit VGA 640 x 480 und EGA 640 x 350. Start aus dem GeoManager, Maus,
Tasten, Menüs, Hilfe, Info, minimieren, verlassen und fortsetzen. Im
Emulator-Test stimmen die erlaubten Züge mit einer zweiten Rechnung überein, und
die Computer spielen 21 ganze Partien auf beiden Brettern, in allen Stärken und
in acht Fenstergrößen, ohne dass Bildreste stehen bleiben. Die Töne sind in
GeoWorks 1 angehört und in Ordnung.

## Lizenz

Apache-Lizenz 2.0, Copyright 2026 Johannes Möller.
