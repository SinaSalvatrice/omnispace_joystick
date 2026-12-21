#!/usr/bin/env python3
"""OmniSpace HID test/config tool. Install with: py -m pip install hidapi."""
import argparse
import json
import struct
import time
from pathlib import Path

VID, PID, PAGE, USAGE = 0xCAFE, 0x3A02, 0xFF60, 0x61
AXIS = struct.Struct("<HHHHHBBB")
NAMES = ("X", "Y", "Twist")
FIELDS = ("low", "center", "high", "deadzone", "gain", "invert", "bank0", "bank1")

class Device:
    def __init__(self):
        try:
            import hid
        except ImportError as e:
            raise RuntimeError("Installiere zuerst: py -m pip install hidapi") from e
        devices = [d for d in hid.enumerate(VID, PID)
                   if d.get("usage_page") == PAGE and d.get("usage") == USAGE]
        if len(devices) != 1:
            raise RuntimeError(f"Erwartet genau ein OmniSpace Raw-HID-Gerät, gefunden: {len(devices)}")
        self.dev = hid.device()
        self.dev.open_path(devices[0]["path"])
        self.seq = 0
    def close(self):
        self.dev.close()
    def request(self, cmd, payload=b""):
        if len(payload) > 26:
            raise ValueError("Payload zu lang")
        self.seq = (self.seq + 1) & 255
        data = bytes([0x4F, 0x53, 1, cmd, self.seq, 0]) + payload
        if self.dev.write(b"\x00" + data.ljust(32, b"\x00")) <= 0:
            raise RuntimeError("HID-Schreibfehler")
        response = bytes(self.dev.read(32, 1500))
        if len(response) != 32 or response[:5] != data[:5]:
            raise RuntimeError("Keine passende HID-Antwort")
        if response[5]:
            raise RuntimeError(f"Firmwarefehler {response[5]} bei Befehl {cmd}")
        return response[6:]
    def info(self):
        r = self.request(1)
        return {"device": r[:10].split(b"\0")[0].decode(), "physical_axes": r[10],
                "buttons": r[11], "encoders": r[12], "hid_axes": r[13],
                "adc_max": struct.unpack_from("<H", r, 14)[0],
                "hid_max": struct.unpack_from("<H", r, 16)[0]}
    def live(self):
        r = self.request(2)
        return {"raw": struct.unpack_from("<3H", r), "filtered": struct.unpack_from("<3H", r, 6),
                "scaled": struct.unpack_from("<3h", r, 12), "buttons": r[18],
                "bank": r[19], "cw": struct.unpack_from("<H", r, 20)[0],
                "ccw": struct.unpack_from("<H", r, 22)[0], "starting": r[24], "ready": r[25]}
    def pins(self):
        r = self.request(11)
        gpio_mask = struct.unpack_from("<I", r, 8)[0]
        return {"adc": {26 + i: struct.unpack_from("<H", r, 2 * i)[0] for i in range(4)},
                "gpio_mask": gpio_mask,
                "gpio": {i: bool((gpio_mask >> i) & 1) for i in range(30)},
                "buttons": r[12],
                "cw": struct.unpack_from("<H", r, 13)[0],
                "ccw": struct.unpack_from("<H", r, 15)[0],
                "axis_pins": list(r[17:20]),
                "button_pins": list(r[20:23]),
                "encoder_pins": list(r[23:25])}
    def axis(self, i):
        return dict(zip(FIELDS, AXIS.unpack_from(self.request(3, bytes([i])), 1)))
    def set_axis(self, i, a):
        self.request(4, bytes([i]) + AXIS.pack(*(a[k] for k in FIELDS)))
    def binding(self, i):
        r = self.request(5, bytes([i]))
        return {"type": r[1], "value": r[2]}
    def set_binding(self, i, b):
        self.request(6, bytes([i, b["type"], b["value"]]))
    def config(self):
        return {"protocol": 1, "axes": [self.axis(i) for i in range(3)],
                "bindings": [self.binding(i) for i in range(5)]}

def calibrate(d):
    adc_max = d.info()["adc_max"]
    input("Joystick in Ruheposition lassen und Enter drücken. ")
    time.sleep(.4)
    center_samples = [d.live()["filtered"] for _ in range(20)]
    center = [round(sum(v[i] for v in center_samples)/len(center_samples)) for i in range(3)]
    input("Jetzt Enter drücken, anschließend 12 Sekunden lang alle 3 Achsen bis zu beiden Anschlägen bewegen. ")
    lo, hi = center.copy(), center.copy()
    end = time.monotonic() + 12
    while time.monotonic() < end:
        v = d.live()["raw"]
        lo = [min(x,y) for x,y in zip(lo,v)]
        hi = [max(x,y) for x,y in zip(hi,v)]
        print(f"\rMin {lo}   Mitte {center}   Max {hi}   ", end="", flush=True)
        time.sleep(.025)
    print()
    axes = [d.axis(i) for i in range(3)]
    for i, a in enumerate(axes):
        span = min(center[i]-lo[i], hi[i]-center[i])
        if not (0 <= lo[i] < center[i] < hi[i] <= adc_max) or span < 20:
            raise RuntimeError(f"{NAMES[i]}: Bewegungsweg unzureichend oder ADC-Wert außerhalb Bereich. Nichts gespeichert.")
        a.update(low=lo[i], center=center[i], high=hi[i], deadzone=max(4, min(a["deadzone"],span//10)))
    for i, a in enumerate(axes):
        d.set_axis(i,a)
    d.request(7)
    print("Kalibrierung gespeichert.")

def monitor_pins(d):
    import os
    os.system("")  # Enable ANSI escape sequences on Windows
    base = d.pins()
    base_adc = dict(base["adc"])
    base_gpio = dict(base["gpio"])
    prev_cw, prev_ccw = base["cw"], base["ccw"]
    axis_roles = {base["axis_pins"][0]: "X", base["axis_pins"][1]: "Y", base["axis_pins"][2]: "Drehung"}
    dig_labels = {
        base["button_pins"][0]: "Kopftaster",
        base["button_pins"][1]: "Taste 2",
        base["button_pins"][2]: "Taste 3",
        base["encoder_pins"][0]: "Encoder A",
        base["encoder_pins"][1]: "Encoder B",
    }
    print("\x1b[2J", end="")
    while True:
        s = d.pins()
        lines = ["OmniSpace Live-Pin-Monitor (Strg+C zum Beenden)", "=" * 54, "Analoge ADC-Pins:"]
        active_signals = []
        for pin in (26, 27, 28, 29):
            val = s["adc"][pin]
            delta = val - base_adc[pin]
            bar_len = round(val * 20 / 1023)
            bar = "#" * bar_len + "." * (20 - bar_len)
            role = axis_roles.get(pin, "frei")
            flag = "  <-- SIGNAL" if abs(delta) >= 20 else ""
            if flag:
                active_signals.append(f"GP{pin} ({role}, {delta:+d})")
            lines.append(f"  GP{pin} ({role:<7}): [{bar}] {val:4d} (Delta {delta:+5d}){flag}")
        lines.append("")
        lines.append("Digitale Pins (Taster / Encoder):")
        for pin, label in dig_labels.items():
            high = s["gpio"][pin]
            changed = high != base_gpio[pin]
            state = "HIGH" if high else "LOW "
            flag = "  <-- SIGNAL" if (not high or changed) else ""
            if not high:
                active_signals.append(f"GP{pin} ({label})")
            lines.append(f"  GP{pin:2d} ({label:<10}): {state}{flag}")
        other_changed = [f"GP{p}={'H' if s['gpio'][p] else 'L'}" for p in range(26)
                         if p not in dig_labels and s["gpio"][p] != base_gpio[p]]
        if other_changed:
            lines.append("  Weitere geänderte GPIOs: " + ", ".join(other_changed))
            active_signals.extend(other_changed)
        enc_note = ""
        if s["cw"] != prev_cw or s["ccw"] != prev_ccw:
            enc_note = f"  | Encoder CW:{s['cw']} CCW:{s['ccw']}"
            prev_cw, prev_ccw = s["cw"], s["ccw"]
        lines.append("")
        lines.append("Aktives Signal: " + (", ".join(active_signals) if active_signals else "keins") + enc_note)
        print("\x1b[H" + "\n".join(l + "\x1b[K" for l in lines) + "\x1b[J", end="", flush=True)
        time.sleep(0.05)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)
    for name in ("info","live","pins","calibrate","center","save","defaults","show"):
        sub.add_parser(name)
    p=sub.add_parser("bank"); p.add_argument("value",type=int,choices=(0,1))
    p=sub.add_parser("axis"); p.add_argument("index",type=int,choices=range(3))
    for f in FIELDS: p.add_argument("--"+f,type=int)
    p=sub.add_parser("bind"); p.add_argument("index",type=int,choices=range(5))
    p.add_argument("type",type=int,choices=range(4)); p.add_argument("value",type=lambda s:int(s,0))
    p=sub.add_parser("export"); p.add_argument("file",type=Path)
    p=sub.add_parser("import"); p.add_argument("file",type=Path)
    args=parser.parse_args()
    d=Device()
    try:
        if args.cmd=="info": print(json.dumps(d.info(),indent=2))
        elif args.cmd=="live":
            while True:
                print(json.dumps(d.live())); time.sleep(.15)
        elif args.cmd=="pins": monitor_pins(d)
        elif args.cmd=="calibrate": calibrate(d)
        elif args.cmd=="center": d.request(9); print("Mitte neu gesetzt; save zum Speichern.")
        elif args.cmd=="save": d.request(7); print("Gespeichert.")
        elif args.cmd=="defaults": d.request(10); print("Defaults im RAM; Joystick loslassen. save zum Speichern.")
        elif args.cmd=="bank": d.request(8,bytes([args.value]))
        elif args.cmd=="show": print(json.dumps(d.config(),indent=2))
        elif args.cmd=="axis":
            a=d.axis(args.index)
            a.update({f:getattr(args,f) for f in FIELDS if getattr(args,f) is not None})
            d.set_axis(args.index,a); print(json.dumps(a,indent=2))
        elif args.cmd=="bind": d.set_binding(args.index,{"type":args.type,"value":args.value})
        elif args.cmd=="export": args.file.write_text(json.dumps(d.config(),indent=2),encoding="utf-8")
        elif args.cmd=="import":
            c=json.loads(args.file.read_text(encoding="utf-8"))
            if c["protocol"]!=1 or len(c["axes"])!=3 or len(c["bindings"])!=5:
                raise ValueError("Unpassende Konfigurationsdatei")
            for i,a in enumerate(c["axes"]): d.set_axis(i,a)
            for i,b in enumerate(c["bindings"]): d.set_binding(i,b)
            print("Konfiguration im RAM; save zum Speichern.")
    finally:
        d.close()

if __name__=="__main__":
    try: main()
    except KeyboardInterrupt: pass
    except (RuntimeError, ValueError, OSError, KeyError, struct.error) as e:
        raise SystemExit(str(e))
