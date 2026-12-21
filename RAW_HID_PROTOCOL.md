# OmniSpace Raw HID v1 — Integrationsvertrag

USB: VID 0xCAFE / PID 0x3A02 (private Test-IDs), Raw Usage Page 0xFF60, Usage 0x61.
32 Bytes Nutzreport in beiden Richtungen. Bei hidapi beim Schreiben eine zusätzliche Report-ID 0 als erstes Byte voranstellen; beim Lesen 32 Bytes erwarten. Synchrones Request/Response-Verfahren; keine spontanen Reports. Immer erst INFO abfragen und Produkt/Protokoll prüfen.

Header:
| Offset | Inhalt |
|---|---|
| 0–1 | ASCII OS = 4F 53 |
| 2 | Protokollversion 1 |
| 3 | Befehl |
| 4 | laufende Sequenznummer (8 Bit, Echo) |
| 5 | Request 0 / Response Status |
| 6–31 | Payload, mit 0 auffüllen |

Status 0=OK, 1=ungültiger Parameter, 2=Initialisierung noch nicht abgeschlossen, 3=unbekannter Befehl. Unpassende Magic/Version/Länge wird ignoriert. Alle Mehrbyte-Werte little endian. Offsets in folgender Tabelle sind relativ zum Payload (ab Byte 6 des Reports).

| Befehl | Request | Response bei Erfolg |
|---|---|---|
| 01 INFO | – | 0..9 Name NUL-aufgefüllt, 10 physische Achsen=3, 11 physische Taster=3, 12 Encoder=1, 13 HID-Achsen=6, 14..15 ADC-Max, 16..17 HID-Max |
| 02 LIVE | – | 0..5 raw 3 × u16, 6..11 gefiltert 3 × u16, 12..17 skaliert 3 × i16, 18 Tasterbitmaske, 19 Bank, 20..21 CW-Zähler u16, 22..23 CCW-Zähler u16, 24 Startkalibrierung läuft, 25 ADC initialisiert |
| 03 GET_AXIS | Index 0..2 | Index + Achskonfiguration (13 Bytes) |
| 04 SET_AXIS | Index + Achskonfiguration | – |
| 05 GET_BIND | Index 0..4 | Index, Typ, Wert |
| 06 SET_BIND | Index, Typ, Wert | – |
| 07 SAVE | – | – |
| 08 SET_BANK | 0 oder 1 | – |
| 09 CENTER | – | – |
| 0A DEFAULTS | – | – |
| 0B PINS | – | 0..7 ADC GP26..29 4 × u16, 8..11 GPIO0..29 Bitmaske u32 (1=HIGH), 12 Tasterbitmaske, 13..14 CW u16, 15..16 CCW u16, 17..19 Achsen-GPIOs (X,Y,Z), 20..22 Taster-GPIOs, 23..24 Encoder-GPIOs |

Achskonfiguration, relativ zum ersten Byte **nach** dem Index:
u16 low, u16 center, u16 high, u16 deadzone (ADC-Einheiten), u16 gain (25–300 Prozent), u8 invert (0/1), u8 target Bank 0, u8 target Bank 1. Targets: 0 X, 1 Y, 2 Z, 3 Rx, 4 Ry, 5 Rz, 255 deaktiviert. low < center < high; ADC-Max und Deadzone-Grenzen beachten. Bei mehreren Achsen auf einem Ziel gewinnt der größte Betrag. Unbenutzte Ausgabeachsen = 0.

Binding-Index 0 GP15, 1 GP12, 2 GP13, 3 CW, 4 CCW. Typ 0 aus (Wert 0); Typ 1 HID-Joystick-Button 0..15; Typ 2 einfacher HID-Tastencode 0x04..0x73 oder 0xE0..0xE7; Typ 3 Bank umschalten (Wert 0). Tastenaktionen bleiben bis zum Loslassen aktiv; Encoderaktionen sind Impulse. Tastermasken-Bit 0/1/2 entspricht den drei GPIOs. Encoderzähler sind modulo 65536; Differenz je Richtung mit Überlauf-Arithmetik bestimmen. Bei schneller Drehung kann die Impulswarteschlange voll werden, Diagnosezähler bleiben davon unabhängig.

Persistenz: SET ändert RAM. SAVE persistiert Konfiguration, nicht aktive Bank. DEFAULTS stellt RAM zurück und startet 500 ms Mittelstellungsinitialisierung. Beim nächsten Gerätestart beginnt Bank 0. Bei uninitialisiertem EEPROM wird nach 500 ms die ruhende Mittelposition gemessen.

App-Empfehlung: INFO für Geräteerkennung, LIVE für 20–50-Hz-Tester, GET/SET_AXIS für Kalibrierung und Belegung, GET/SET_BIND für Button/Encoder, SAVE erst auf expliziten Anwenderwunsch. Für Maus-/CAD-Bewegungen, komplexe Makros und anwendungsspezifische Profile kann OmniPad die Rohwerte interpretieren; diese Firmware stellt keine bestehende proprietäre OmniPad-Protokollkompatibilität und keinen 3Dconnexion-Treiber bereit.
