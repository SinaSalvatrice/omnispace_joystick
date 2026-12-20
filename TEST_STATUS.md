# Prüfstatus

Erfolgreich in der Arbeitsumgebung:
- keyboard.json: syntaktisch valides JSON.
- build.sh: Bash-Syntaxprüfung.
- Python-Tool: Syntaxprüfung.
- C-Achsenskalierung: Tests für neutrale Position, Totzone, asymmetrische Endpunkte, Monotonie, Invertierung, Verstärkung und ungültige Kalibrierung.
- Host-C-Test mit simulierten QMK-APIs: Startkalibrierung, Achsenbank, Taster, Encoderimpuls, Raw-HID-Identifikation und Konfigurationsbefehle, simulierte EEPROM-Persistenz.

Nicht durchgeführt: tatsächlicher QMK ARM/RP2040-Target-Build, UF2-Erzeugung, USB-Enumeration am realen Gerät, elektrische Messung und Integration in die vorhandene OmniPad-App. Die Stubs sind ausschließlich Testhilfen und dürfen nicht in QMK kopiert werden.

Tests lokal:
    gcc -std=c11 -Wall -Wextra -Werror tests/test_axis.c -o /tmp/axis && /tmp/axis
    gcc -std=c11 -Wall -Wextra -Werror -I tests/stubs tests/test_firmware_mock.c -o /tmp/mock && /tmp/mock
