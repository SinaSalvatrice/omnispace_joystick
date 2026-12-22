# CircuitCurios OmniSpace V1 – QMK für RP2040 Zero

**3 analoge Achsen, 3 Taster, 1 endloser mechanischer Encoder ohne Taster.**
Diese Version entspricht der zuletzt tatsächlich angeschlossenen Hardware.
Kein OLED, keine NeoPixel; GP13 ist hier Taste 3, nicht LED-DATA.

## 1. Anschließen

| RP2040 Zero (GPIO, nicht physische Pinnummer) | Funktion |
|---|---|
| GP27 | X-Achse, Schleifer |
| GP28 | Y-Achse, Schleifer |
| GP29 | federzentrierte Drehachse, Schleifer (analog) |
| GP15 | Kopftaster |
| GP10 | Zusatzbutton 1 |
| GP11 | Zusatzbutton 2 |
| GP12 | Encoder A |
| GP13 | Encoder B |
| 3V3 | Versorgung der drei analogen Potentiometer |
| GND | Masse der Potentiometer, Taster und Encoder |

- Potentiometer: ein äußerer Anschluss an GND, der andere an 3V3, Schleifer an ADC. Mit abgezogenem USB die tatsächlichen Anschlüsse durchmessen. Kabelfarben nicht als Pinbelegung interpretieren.
- Taster: je ein Anschluss an GPIO, der andere an GND; QMK verwendet Pull-ups.
- Mechanischer Encoder: A/B an GP9/10, gemeinsamer Pin an GND. Wenn Richtung falsch ist, A/B tauschen. Falls Schritte fehlen oder verdoppelt werden, in keyboard.json Encoder-resolution von 4 auf 2 oder 1 ändern und neu bauen.
- Niemals 5 V an einen ADC oder GPIO anlegen.
- GP28 wird aufgrund des zuletzt identifizierten 10-kOhm-Wipppotentiometers analog betrieben. Falls dort tatsächlich ein binärer Ausgang liegt, ist diese Firmware nicht dafür gedacht.
- Unbenutzte analoge Eingänge können treiben: zum Test alle drei Potentiometer anschließen.

## 2. Bauen und flashen (QMK MSYS / Windows)

Voraussetzung: aktuelles offizielles QMK-Firmware-Repository mit QMK CLI und RP2040-Toolchain (ChibiOS, ARM GCC) installiert, einschließlich Submodule. QMK MSYS eignet sich dafür.

### Automatisch
ZIP entpacken. QMK MSYS öffnen. In den entpackten Ordner wechseln:

    cd "/c/Pfad/zu/OmniSpace_QMK"
    bash build.sh "$HOME/qmk_firmware"

Falls dein QMK-Verzeichnis woanders liegt, gib dessen richtigen Pfad an. Das Skript überschreibt keine bereits existierende abweichende OmniSpace-Installation. Ergebnis nach erfolgreichem Build: firmware/OmniSpace.uf2.

### Manuell
1. Den Ordner keyboards/handwired/omnispace aus der ZIP nach qmk_firmware/keyboards/handwired/omnispace kopieren.
2. QMK MSYS im Ordner qmk_firmware öffnen.
3. Bauen:

       qmk compile -kb handwired/omnispace -km default

4. Erzeugte Datei handwired_omnispace_default.uf2 suchen.
5. Am Zero BOOT halten und USB einstecken (oder BOOT halten, RESET kurz drücken, dann BOOT loslassen).
6. UF2 auf das Laufwerk RPI-RP2 kopieren. Der Zero startet neu.
7. Joystick beim ersten Start für mindestens eine Sekunde ruhig in der Mittelstellung lassen.

**Kein UF2-Binary in dieser ZIP:** Der Quellcode, die Build-Anleitung und das Build-Skript sind vollständig enthalten. Ein vollständiger QMK-Target-Build konnte in der Arbeitsumgebung mangels QMK und ARM-Toolchain nicht durchgeführt werden; kein Hardwaretest.

## 3. Sofort testen

Windows: Win+R → joy.cpl → OmniSpace → Eigenschaften.

| Eingabe | Werkseinstellung |
|---|---|
| GP27 / X | X (Bank 0), Rx (Bank 1) |
| GP28 / Y | Y (Bank 0), Ry (Bank 1) |
| GP29 / Twist | Z (Bank 0), Rz (Bank 1) |
| GP15 | Joystick-Button 1 |
| GP10 | Joystick-Button 2 |
| GP11 | Joystick-Button 3 |
| Encoder rechts | kurzer Joystick-Button 4 |
| Encoder links | kurzer Joystick-Button 5 |

Bank 0 ist nach jedem Reset aktiv. Bank 1 ist per Raw HID oder einer neu belegten Taste aktivierbar; die jeweils unbenutzten drei HID-Achsen stehen auf 0.
6 HID-Ausgabeachsen sind **keine** sechs unabhängigen physischen Freiheitsgrade.
Es handelt sich nicht um 3Dconnexion-Protokoll oder XInput.

## 4. Kalibrieren und konfigurieren

Das enthaltene Python-Tool ist ein unabhängiger USB-HID-Tester und eine Referenz für die spätere OmniPad-App-Anbindung. Python unter Windows:

    py -m pip install hidapi
    py tools/omnispace.py info
    py tools/omnispace.py live

Live beendet man mit Strg+C. Das Tool zeigt rohe ADC-Werte (QMK-Standard 10 Bit: 0–1023), gefilterte Werte, vorzeichenbehaftete skalierte Achsen, Tasterbitmaske und kumulative Encoderzähler an. Der QMK-HID-Berichtsbereich ist −2047 bis +2047. Eine höhere HID-Auflösung erhöht nicht die tatsächliche ADC-Auflösung.

    py tools/omnispace.py calibrate

Folge den Hinweisen: erst loslassen, dann alle Achsen in beide Endpositionen bewegen. Das Tool speichert die gemessenen Min/Mitte/Max-Werte im Flash. Die erste automatische Mittelstellung wird ohne explizites Speichern nur im RAM gehalten; dadurch wird Flash nicht bei jedem Einschalten beschrieben.

Weitere Beispiele:

    py tools/omnispace.py show
    py tools/omnispace.py axis 0 --invert 1 --gain 130 --deadzone 12
    py tools/omnispace.py axis 2 --bank0 5
    py tools/omnispace.py bank 1
    py tools/omnispace.py bind 0 3 0
    py tools/omnispace.py save

Beispiel bind 0 3 0: Kopftaster schaltet die Achsenbank um. Typen: 0=aus, 1=Joystick-Button (Index 0..15), 2=einfacher USB-Tastaturcode (z.B. 0x4B=PageUp), 3=Bank umschalten.
Bind-Index 0/1/2 = Taster, 3/4 = Encoder CW/CCW.
Encoderereignisse werden mit 30 ms Druck und 20 ms Pause aus einer begrenzten Warteschlange abgearbeitet. Schnellere Drehung als etwa 20 Schritte/s kann in der HID-Ausgabe Schritte verlieren; die Raw-HID-Zähler zählen die tatsächlich von QMK detektierten Schritte unabhängig davon.

    py tools/omnispace.py export mein_profil.json
    py tools/omnispace.py import mein_profil.json
    py tools/omnispace.py save

Änderungen werden sofort im RAM wirksam; nur save (oder calibrate) speichert sie dauerhaft. Import ist nicht atomar: bei Fehlern vorher gespeicherte Einstellungen per Neustart wiederherstellen und korrigieren.
Defaults zurücksetzen: defaults, Joystick loslassen, eine Sekunde warten, dann save.

## 5. OmniPad-App

Raw HID ist in der Firmware implementiert. Die separate Datei RAW_HID_PROTOCOL.md beschreibt das konkrete Protokoll und tools/omnispace.py ist eine nutzbare Host-Referenz.
Die vorhandene OmniPad-App wurde nicht geändert und das Protokoll nicht gegen sie getestet: ihre Geräteerkennung und bestehenden Befehle wurden hier nicht untersucht. Die Integration muss daher noch in der App erfolgen. USB VID/PID sind vorläufige private Entwicklungs-IDs (CAFE:3A02), nicht für Vertrieb zugewiesen. Vor Veröffentlichung eigene rechtmäßig zugeteilte IDs verwenden.

## 6. Projektstruktur

- keyboards/handwired/omnispace/keyboard.json — Controller, GPIO, Direktmatrix, Encoder
- config.h / rules.mk — QMK-Features
- keymaps/default/keymap.c — ADC-Filterung, HID, Taster, Encoder, Raw HID, Flash-Einstellungen
- keymaps/default/axis.h — Achsenskala, Deadzone, Gain und Validierung
- tools/omnispace.py — Konfigurations- und Diagnosetool
- tests/ — Host-Tests für Skalierung, Firmwarelogik mit QMK-Stubs
- build.sh — Installation in vorhandenes QMK-Repository und Build

Offizielle Dokumentation:
https://docs.qmk.fm/features/joystick
https://docs.qmk.fm/features/rawhid
https://docs.qmk.fm/features/encoders
https://docs.qmk.fm/drivers/adc
https://docs.qmk.fm/platformdev_rp2040
