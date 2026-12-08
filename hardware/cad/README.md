# AKTUELL: V2 - vier Eckfreistellungen D8

V2 ist die aktuelle Version nach dem ersten physischen Drucktest. Vier durchgehende Bohrungen D8, Mittelpunkte auf den PCB-Ecken (+/-40, +/-30 mm). Alle anderen Abmessungen und Klemmungen unveraendert. In der FreeCAD-Parametertabelle B34 (CornerReliefDiameter) einstellbar. PCB und Stencil bleiben zentriert.

Aktuelle Dateien: Energy_Meter_RP2040_Stencilaufnahme_V2.FCStd, .stl und .step. V1-Dateien ohne V2-Suffix bleiben als Vergleich zum ersten Druck erhalten. Nur das V2-Fertigteil drucken. Kein Druckauftrag fuer V2 gestartet.

---

# Energy Meter RP2040 - Stencilaufnahme

## Dateien
- Energy_Meter_RP2040_Stencilaufnahme.FCStd: parametrisches FreeCAD-Original.
- Energy_Meter_RP2040_Stencilaufnahme.stl: einziges zu druckendes Teil (mm).
- Energy_Meter_RP2040_Stencilaufnahme.step: CAD-Austauschmodell des Druckteils.

## Abmessungen
PCB RC0.6.58: 80 x 60 x 1,6 mm (KiCad Edge.Cuts / Board thickness).
PCB-Tasche 80,4 x 60,4 mm, Tiefe 1,6 mm. Grundboden 3,2 mm.
Stencil 110 x 100 mm. Freie Fuehrung 110,5 x 100,5 mm.
Aussenmass 118,5 x 108,5 x 6,0 mm. Ausdrueckloch 32 mm.
Zwei federnde seitliche Klemmzungen, nominell 0,10 mm Uebermass je Seite.
Stencil liegt auf PCB und Rahmenflaeche buendig auf 4,8 mm Hoehe.
Seitliche Stege und Eckanschlaege 1,2 mm ueber der Auflageflaeche.

## Aendern und drucken
In FreeCAD die Tabelle '01 Parameter - Abmessungen und Passungen' oeffnen.
Hellblaue Werte aendern; graue Werte werden berechnet. Nach Aenderung neu
berechnen und nur '04 FERTIGTEIL - Stencilaufnahme' als STL exportieren.
Ausgeblendete PCB-/Stencil-Huellenmodelle dienen nur als Ansichtshilfen.
Der Stencil ist hier nur die Aussenkontur, nicht die Lotpasten-Aperturen.

Empfehlung: PETG, flach auf dem Druckbett, 0,2 mm Schichthoehe, mindestens
3 Perimeter, 4-5 Boden-/Deckschichten, etwa 25-35 Prozent Infill.
Keine Stuetzstrukturen erforderlich. Druckteil muss eben sein.
Vor Verwendung reales PCB und Stencil vermessen, trocken einpassen und
Aperturen gegen Pads ausrichten. Nennmass und Klemmkraft haengen von
Druckkalibrierung, Material und Fertigungstoleranzen ab. Bei zu strammer
Passung PCB-Spiel erhoehen oder Klemmnase verkleinern. PCB nur im
unbestueckten Zustand verwenden. Stencil und Platine sind nominal
zentrisch; tatsaechliche Aperturposition auf dem Stencil vor Benutzung
pruefen. Kein Druckauftrag gestartet.

Die Geometrie ist mit FreeCAD 1.1 validiert: ein geschlossener Koerper,
STL geschlossen, STEP-Volumen identisch, Parameter-Recompute getestet.
Technische Nachweise und Erzeugungsscript unter _intern.

---

## Hutschienen-Adapterplatte – Energy Meter HA-FU (V4)

Die 3D-gedruckte Adapterplatte befestigt die 80 x 60 mm Energy-Meter-Platine auf einer horizontalen Hutschiene mit zwei **Delock 65961** Hutschienenclips. RJ45 zeigt nach oben, die Modbus-Klemmen nach unten. Die Clips stehen unten nominell 5 mm ueber, damit die Entriegelung mit einem Schraubendreher erreichbar bleibt.

- Aktuelles Modell: [FreeCAD V4](Energy_Meter_HA_FU_DIN_Adapter_V4.FCStd), [STL V4](Energy_Meter_HA_FU_DIN_Adapter_V4.stl), [STEP V4](Energy_Meter_HA_FU_DIN_Adapter_V4.step).
- Grundplatte 80 x 60 x 4 mm, Gesamthoehe 11 mm, Eckradius 5,5 mm; vier lokale D11-Aufnahmen fuer Ruthex M3, Lochraster 69 x 49 mm, Einsatzbohrungen D4 x 5,8 mm.
- Zwei Clips, jeweils zwei M3-Senkkopfschrauben (vier insgesamt), nominaler Clipabstand 42 mm, Schraubenabstand je Clip 12,5 mm. Die vorhandenen Clipbohrungen sollen passend aufgebohrt und mit M3-Gewinde versehen werden; Materialstaerke, Lochposition und Halt am realen Clip pruefen.
- V4: 0,5 mm Fasen an Grundplatte und Domoberkanten, 0,3 mm Einfuehrungsfasen an Einsatzbohrungen und Schraubenunterseiten. V1–V3 sind Entwicklungsstaende, nicht die aktuelle Druckvorlage.
- Druck: PETG, MK4-1, 0,4-mm-Duese, 0,20 mm SPEED, 3 Perimeter, 25 % Gyroid, flach ohne Supports. Druckbarkeits-Gate bestanden; erster V4-Druck am 08.12.2026 gestartet (Job 1242).
- Status: CAD ein gueltiger Volumenkoerper, STL geschlossen. Mechanische Passform, Gewinde, Riegelzugang und elektrische Freiraeume nach Druck am realen Aufbau noch pruefen; keine finale mechanische Freigabe.

Datenblatt: [Delock 65961](https://cdn-reichelt.de/documents/datenblatt/C700/DELOCK65961.pdf). Erzeugungsskripte und Geometriepruefungen unter `_intern`.
