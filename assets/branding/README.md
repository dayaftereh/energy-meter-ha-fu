# Energy Meter HA-FU — Branding

Die echten **SVG-Dateien** sind die bearbeitbaren Master-Assets. Sie sind bewusst klein, lokal nutzbar und enthalten weder Webfonts noch externe Bildverweise.

| Datei | Verwendung |
|---|---|
| `energy-meter-icon.svg` | Kompaktes 128×128-Icon, Quelle für Browser-Favicon und Kopfzeile |
| `energy-meter-logo.svg` | Horizontales Logo mit Schriftzug für GitHub / README |
| `energy-meter-bridge.svg` | Alternative Systemdarstellung: Home Assistant/Ethernet → Controller/Gauge → Modbus RTU |
| `energy-meter-icon-256.png` | 256×256-Vorschau, identisch zu HA `brand/icon.png` |
| `energy-meter-logo-preview.png` | README-Vorschau, identisch zu HA `brand/logo.png` |
| `render_brand_png.ps1` | Reproduzierbare PNG-Generierung mit lokalem Chrome |

Die Browserfirmware `firmware/src/main.cpp` enthält das **SVG-Icon direkt eingebettet** als Data-URI: kein weiterer HTTP-Request und keine Belegung eines zusätzlichen W5500-Sockets. Es wird sowohl als Favicon im Browser-Tab als auch im Seitentitel eingesetzt.

Für Home Assistant ab **2026.3** liegt das Branding im Integrationsordner:

```text
custom_components/energy_meter_ha_fu/brand/
  icon.png
  icon@2x.png
  logo.png
```

Dort lädt Home Assistant die Bilder für die lokale Custom Integration selbst, nachdem sie installiert wurde. Für ältere Versionen ist ein externer Eintrag im HA Brands Repository nötig. Es wird **kein** fremdes Home-Assistant-Markenlogo eingebettet, sondern unser eigenes Energy-Meter-Zeichen.

Zum Neu-Rendern auf dem LLO Desktop Agent:

```powershell
powershell -NoProfile -File assets/branding/render_brand_png.ps1
```

Der große Bild-/Konzeptentwurf aus den früheren Designrunden wird nicht als Favicon verwendet: Für kleine Darstellung eignet sich das reduzierte Vektorlogo besser.
