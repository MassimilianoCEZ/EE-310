#!/usr/bin/env python3
"""
epfl_pos_server.py - stream an Android phone's position and floor to a Nintendo DS.

Runs on the phone in Termux. The phone makes an open Wi-Fi hotspot, the DS
joins it, and this script sends the DS, several times a second over UDP:
  - the phone's location (GPS or network) in Swiss LV95 coordinates, the
    same system as the map tiles, with its accuracy
  - air pressure from the barometer, the altitude worked out from it, and
    the floor you're on (after you tell it once which floor you're on)

Setup, once:
  1. Install Termux and Termux:API, both from F-Droid.
  2. In Termux:   pkg install python termux-api
  3. Android settings > Apps > Termux:API > Permissions: allow Location.
     Also set Termux to "unrestricted" battery use, so Android doesn't stop it.
  4. Settings > Hotspot: Security "None" (open), Band "2.4 GHz". A DS can't
     join WPA2 or 5 GHz networks. Turn off "turn off hotspot automatically".

Run:
  python epfl_pos_server.py              # real sensors
  python epfl_pos_server.py --simulate   # made-up walk, to test without sensors

While it runs, type in Termux:  cal 2   (you're on floor 2 now)
                                fh 4.1  (floors are 4.1 m apart)
                                q       (quit)
The DS can send the same calibration itself ("CAL 2").

Protocol, UDP port 5005 (details in epfl_pos.h):
  DS -> phone, plain text:  HELLO          start/keep receiving (repeat every few s)
                            HELLO JSON     same, but as JSON lines (for testing)
                            CAL <floor>    "I'm on this floor now"
                            FH <metres>    set the floor height
                            BYE            stop
  phone -> DS:              40-byte EposPacket, little-endian
"""

import argparse
import codecs
import json
import math
import os
import select
import shutil
import signal
import socket
import struct
import subprocess
import sys
import threading
import time

PORT = 5005
PACKET = struct.Struct("<4sHHIiiIiIibBH")  # 40 bytes, see epfl_pos.h
F_FIX, F_STALE, F_PRESSURE, F_FLOOR, F_GPS = 1, 2, 4, 8, 16
CLIENT_TIMEOUT = 30   # s without HELLO before a DS is dropped
STALE_AFTER = 20      # s before a location fix counts as old
PRESSURE_TAU = 1.5    # s, smoothing of the barometer

PROCS = []            # child processes to stop on exit
log_lock = threading.Lock()


def log(msg):
    with log_lock:
        sys.stdout.write("\r\033[K" + msg + "\n")
        sys.stdout.flush()


def wgs84_to_lv95(lat, lon):
    """swisstopo approximate formula, good to about 1 m."""
    p = (lat * 3600 - 169028.66) / 10000
    l = (lon * 3600 - 26782.5) / 10000
    e = 2600072.37 + 211455.93 * l - 10938.51 * l * p - 0.36 * l * p * p - 44.54 * l ** 3
    n = (1200147.07 + 308807.95 * p + 3745.25 * l * l + 76.63 * p * p
         - 194.56 * l * l * p + 119.79 * p ** 3)
    return e, n


def pressure_altitude(hpa):
    """Standard-atmosphere altitude in metres. Only differences matter here."""
    return 44330.77 * (1 - (hpa / 1013.25) ** 0.190263)


def altitude_pressure(m):
    return 1013.25 * (1 - m / 44330.77) ** (1 / 0.190263)


# ------------------------------------------------------------------ state ---
class State:
    def __init__(self, floor_height):
        self.lock = threading.Lock()
        self.fixes = {}          # provider -> dict
        self.pressure = None     # smoothed hPa
        self.p_time = 0.0
        self.cal = []            # (floor, altitude, time), newest last
        self.floor_h = floor_height
        self.floor = None

    def add_fix(self, provider, obj, now=None):
        if not isinstance(obj, dict) or "latitude" not in obj or "longitude" not in obj:
            return False
        now = now or time.time()
        try:
            age = float(obj.get("elapsedMs") or 0) / 1000
            fix = {"t": now - max(0.0, min(age, 600)),
                   "lat": float(obj["latitude"]), "lon": float(obj["longitude"]),
                   "alt": float(obj.get("altitude") or 0),
                   "acc": float(obj.get("accuracy") or 999),
                   "provider": str(obj.get("provider") or provider)}
        except (TypeError, ValueError):
            return False
        with self.lock:
            self.fixes[provider] = fix
        return True

    def add_pressure(self, hpa, now=None):
        now = now or time.time()
        with self.lock:
            dt = now - self.p_time
            if self.pressure is None or dt > 10 or dt < 0:  # first, after a gap, or clock moved back
                self.pressure = hpa
            else:
                a = 1 - math.exp(-dt / PRESSURE_TAU)
                self.pressure += a * (hpa - self.pressure)
            self.p_time = now

    def calibrate(self, floor):
        with self.lock:
            if self.pressure is None:
                return "can't calibrate: no barometer reading yet"
            now = time.time()
            alt = pressure_altitude(self.pressure)
            self.cal = [c for c in self.cal if c[0] != floor and now - c[2] < 1800]
            self.cal.append((floor, alt, now))
            msg = f"calibrated: you're on floor {floor}"
            if len(self.cal) >= 2:  # two floors measured recently: work out floor height
                (f1, a1, _), (f2, a2, _) = self.cal[-2], self.cal[-1]
                h = (a2 - a1) / (f2 - f1)
                if 2.5 <= h <= 8:
                    self.floor_h = h
                    msg += f", floors measured {h:.2f} m apart"
            self.floor = floor
            return msg

    def set_floor_height(self, h):
        with self.lock:
            self.floor_h = h

    def _floor(self):
        if not self.cal or self.pressure is None:
            return None
        f0, a0, _ = self.cal[-1]
        pos = f0 + (pressure_altitude(self.pressure) - a0) / self.floor_h
        if self.floor is None or abs(pos - self.floor) > 0.65:  # hysteresis
            self.floor = round(pos)
        return max(-128, min(127, self.floor))

    def snapshot(self, now=None):
        now = now or time.time()
        with self.lock:
            s = {"flags": 0, "e": 0.0, "n": 0.0, "lat": None, "lon": None, "acc": 0.0,
                 "gps_alt": 0.0, "age": None, "provider": None, "pressure": None,
                 "baro_alt": None, "floor": None, "floor_h": self.floor_h}
            fresh = [f for f in self.fixes.values() if now - f["t"] < STALE_AFTER]
            fix = min(fresh, key=lambda f: f["acc"]) if fresh else \
                max(self.fixes.values(), key=lambda f: f["t"], default=None)
            if fix:
                s["flags"] |= F_FIX | (0 if fresh else F_STALE)
                if fix["provider"] == "gps":
                    s["flags"] |= F_GPS
                s["e"], s["n"] = wgs84_to_lv95(fix["lat"], fix["lon"])
                s.update(lat=fix["lat"], lon=fix["lon"], acc=fix["acc"], gps_alt=fix["alt"],
                         age=now - fix["t"], provider=fix["provider"])
            if self.pressure is not None and now - self.p_time < 10:
                s["flags"] |= F_PRESSURE
                s["pressure"] = self.pressure
                s["baro_alt"] = pressure_altitude(self.pressure)
                fl = self._floor()
                if fl is not None:
                    s["flags"] |= F_FLOOR
                    s["floor"] = fl
            return s


def pack(s, seq):
    return PACKET.pack(
        b"EPOS", 1, s["flags"], seq & 0xFFFFFFFF,
        round(s["e"] * 100), round(s["n"] * 100),
        min(round(s["acc"] * 100), 0xFFFFFFFF), round(s["gps_alt"] * 100),
        round((s["pressure"] or 0) * 100), round((s["baro_alt"] or 0) * 100),
        s["floor"] if s["floor"] is not None else 0, 0,
        min(round(s["age"] * 10), 65535) if s["age"] is not None else 65535)


def as_json(s, seq):
    r = lambda v, d: None if v is None else round(v, d)
    return (json.dumps({
        "seq": seq, "fix": bool(s["flags"] & F_FIX), "stale": bool(s["flags"] & F_STALE),
        "provider": s["provider"], "lat": r(s["lat"], 7), "lon": r(s["lon"], 7),
        "e": r(s["e"], 2), "n": r(s["n"], 2), "accuracy_m": r(s["acc"], 1),
        "age_s": r(s["age"], 1), "pressure_hpa": r(s["pressure"], 3),
        "baro_alt_m": r(s["baro_alt"], 2), "floor": s["floor"],
        "floor_height_m": r(s["floor_h"], 2)}) + "\n").encode()


# ---------------------------------------------------------- termux input ---
def start(cmd):
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, bufsize=0)
    PROCS.append(p)
    return p


def stop_proc(p):
    if p.poll() is None:
        p.terminate()
        try:
            p.wait(3)
        except subprocess.TimeoutExpired:
            p.kill()


def json_objects(proc, timeout, stop):
    """JSON objects as a termux-* command prints them (pretty-printed, one after
    another). Yields None after each `timeout` seconds of silence; ends at EOF."""
    dec, text = json.JSONDecoder(), codecs.getincrementaldecoder("utf-8")("replace")
    fd, buf = proc.stdout.fileno(), ""
    while not stop.is_set():
        ready, _, _ = select.select([fd], [], [], timeout)
        if not ready:
            yield None
            continue
        chunk = os.read(fd, 65536)
        if not chunk:
            return
        buf += text.decode(chunk)
        while True:
            i = buf.find("{")
            if i < 0:
                buf = ""
                break
            try:
                obj, end = dec.raw_decode(buf[i:])
            except json.JSONDecodeError:
                buf = buf[i:]
                break  # incomplete: wait for more
            yield obj
            buf = buf[i + end:]


class Location(threading.Thread):
    """Follows one provider with `termux-location -r updates`. If that gives
    nothing, asks again and again with `-r once` instead."""

    def __init__(self, state, provider, stop):
        super().__init__(daemon=True)
        self.state, self.provider, self.stop = state, provider, stop
        self.errors = 0

    def handle(self, obj):
        if self.state.add_fix(self.provider, obj):
            return True
        if isinstance(obj, dict) and obj and self.errors < 3:
            self.errors += 1
            log(f"{self.provider} location: {json.dumps(obj)[:120]}")
        return False

    def stream(self):
        proc = start(["termux-location", "-p", self.provider, "-r", "updates"])
        got, silent = False, 0
        for obj in json_objects(proc, 5, self.stop):
            if obj is None:
                silent += 5
                if not got and silent >= 60:
                    break
                continue
            silent = 0
            got = self.handle(obj) or got
        stop_proc(proc)
        return got

    def run(self):
        while not self.stop.is_set() and self.stream():
            self.stop.wait(2)  # stream ended after working: restart it
        if not self.stop.is_set():
            log(f"{self.provider} location: no continuous updates, asking one at a time")
        while not self.stop.is_set():
            try:
                out = subprocess.run(["termux-location", "-p", self.provider, "-r", "once"],
                                     capture_output=True, timeout=60).stdout
                for obj in json_objects_from_bytes(out):
                    self.handle(obj)
            except subprocess.TimeoutExpired:
                pass
            self.stop.wait(1)


def json_objects_from_bytes(data):
    s = data.decode("utf-8", "replace")
    dec, i = json.JSONDecoder(), s.find("{")
    while i >= 0:
        try:
            obj, end = dec.raw_decode(s[i:])
        except json.JSONDecodeError:
            return
        yield obj
        i = s.find("{", i + end)


class Barometer(threading.Thread):
    def __init__(self, state, stop, delay_ms):
        super().__init__(daemon=True)
        self.state, self.stop, self.delay = state, stop, delay_ms

    def find_sensor(self):
        try:
            out = subprocess.run(["termux-sensor", "-l"], capture_output=True, timeout=30).stdout
            names = next(json_objects_from_bytes(out), {}).get("sensors", [])
        except (subprocess.TimeoutExpired, AttributeError):
            names = []
        for want in ("pressure", "baro"):
            for name in names:
                if want in name.lower():
                    return name
        return None

    def run(self):
        name = self.find_sensor()
        if not name:
            log("no barometer found on this phone: floors won't be estimated")
            return
        log(f"barometer: {name}")
        proc = start(["termux-sensor", "-s", name, "-d", str(self.delay)])
        got = False
        for obj in json_objects(proc, 10, self.stop):
            if obj is None:
                if not got:
                    log("barometer: no readings yet")
                continue
            for val in obj.values():
                try:
                    hpa = float(val["values"][0])
                except (TypeError, KeyError, IndexError, ValueError):
                    continue
                if 300 < hpa < 1100:
                    self.state.add_pressure(hpa)
                    got = True
        stop_proc(proc)


class Simulator(threading.Thread):
    """A made-up walk round the CM building, changing floor every 15 s."""

    def __init__(self, state, stop):
        super().__init__(daemon=True)
        self.state, self.stop = state, stop

    def run(self):
        t0 = time.time()
        while not self.stop.is_set():
            t = time.time() - t0
            a = t / 60 * 2 * math.pi
            gps = int(t / 20) % 2 == 0
            self.state.add_fix("gps" if gps else "network", {
                "latitude": 46.51965 + 0.00025 * math.sin(a),
                "longitude": 6.56590 + 0.00045 * math.cos(a),
                "altitude": 410.0, "accuracy": 6.0 if gps else 25.0, "elapsedMs": 100,
                "provider": "gps" if gps else "network"})
            floor = [0, 1, 2, 1][int(t / 15) % 4]
            drift = t / 3600 * 3  # weather: about 3 m of fake drift per hour
            self.state.add_pressure(altitude_pressure(400 + floor * 4.0 + drift)
                                    + 0.01 * math.sin(t * 7))
            self.stop.wait(0.2)


# ------------------------------------------------------------------ server ---
def local_ips():
    try:
        out = subprocess.run(["ip", "-4", "-o", "addr", "show"], capture_output=True,
                             timeout=5, text=True).stdout
    except (OSError, subprocess.TimeoutExpired):
        return []
    ips = []
    for line in out.splitlines():
        parts = line.split()
        if "inet" in parts:
            ip = parts[parts.index("inet") + 1].split("/")[0]
            if not ip.startswith("127."):
                ips.append(f"{ip} ({parts[1]})")
    return ips


def command(state, text):
    """Handle a command typed in Termux or sent by the DS. Returns a message."""
    parts = text.strip().split()
    if not parts:
        return None
    cmd = parts[0].upper()
    try:
        if cmd == "CAL" and len(parts) == 2:
            return state.calibrate(int(parts[1]))
        if cmd == "FH" and len(parts) == 2:
            h = float(parts[1])
            if not 2 <= h <= 10:
                return "floor height should be 2 to 10 m"
            state.set_floor_height(h)
            return f"floor height set to {h} m"
    except ValueError:
        pass
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", type=int, default=PORT)
    ap.add_argument("--rate", type=float, default=5, help="packets per second (default 5)")
    ap.add_argument("--providers", default="gps,network",
                    help="location providers to use (default gps,network)")
    ap.add_argument("--floor-height", type=float, default=4.0,
                    help="metres between floors until two calibrations measure it (default 4)")
    ap.add_argument("--baro-delay", type=int, default=200, help="ms between barometer readings")
    ap.add_argument("--simulate", action="store_true", help="made-up data instead of sensors")
    a = ap.parse_args()

    def interrupted(*_):  # closing Termux or kill: still release the sensors
        raise KeyboardInterrupt
    for sig in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(sig, interrupted)

    state = State(a.floor_height)
    stop = threading.Event()
    if a.simulate:
        Simulator(state, stop).start()
        print("Simulating a walk round CM, changing floor every 15 s")
    else:
        missing = [c for c in ("termux-location", "termux-sensor") if not shutil.which(c)]
        if missing:
            sys.exit("Needs Termux:API.  In Termux run:  pkg install termux-api\n"
                     "and install the Termux:API app from F-Droid. "
                     "(Use --simulate to test without it.)")
        if shutil.which("termux-wake-lock"):
            subprocess.run(["termux-wake-lock"])
        for prov in a.providers.split(","):
            Location(state, prov.strip(), stop).start()
        Barometer(state, stop, a.baro_delay).start()

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind(("0.0.0.0", a.port))
    sock.settimeout(0.05)
    ips = local_ips()
    print(f"Listening on UDP port {a.port}" + (f", phone address {', '.join(ips)}" if ips else ""))
    print("The DS finds the phone by itself: it's the hotspot's gateway.")
    print("Type 'cal <floor>' when you know which floor you're on, 'q' to quit.")

    typed = []
    if sys.stdin.isatty():
        def read_stdin():
            for line in sys.stdin:
                typed.append(line)
        threading.Thread(target=read_stdin, daemon=True).start()

    clients = {}  # (ip, port) -> {"seen": t, "json": bool}
    seq, sent = 0, 0
    next_send = next_status = time.time()
    try:
        while True:
            try:
                data, addr = sock.recvfrom(512)
            except socket.timeout:
                data = None
            now = time.time()
            if data:
                text = data.decode("ascii", "replace").strip()
                word = text.split()[0].upper() if text.split() else ""
                if word == "HELLO":
                    if addr not in clients:
                        log(f"DS connected from {addr[0]}:{addr[1]}")
                    clients[addr] = {"seen": now, "json": "JSON" in text.upper()}
                    seq += 1
                    s = state.snapshot(now)
                    try:
                        sock.sendto(as_json(s, seq) if clients[addr]["json"] else pack(s, seq), addr)
                    except OSError:
                        pass
                elif word == "BYE":
                    if clients.pop(addr, None):
                        log(f"DS {addr[0]} left")
                else:
                    msg = command(state, text)
                    if msg:
                        log(f"from {addr[0]}: {msg}")
                    if addr in clients:
                        clients[addr]["seen"] = now
            while typed:
                line = typed.pop(0).strip()
                if line.lower() in ("q", "quit", "exit"):
                    raise KeyboardInterrupt
                msg = command(state, line)
                log(msg or "commands: cal <floor>, fh <metres>, q")
            if now >= next_send:
                next_send = max(next_send + 1 / a.rate, now)
                for addr, c in list(clients.items()):
                    if now - c["seen"] > CLIENT_TIMEOUT:
                        del clients[addr]
                        log(f"DS {addr[0]} timed out")
                        continue
                    seq += 1
                    s = state.snapshot(now)
                    try:
                        sock.sendto(as_json(s, seq) if c["json"] else pack(s, seq), addr)
                        sent += 1
                    except OSError:
                        pass
            if now >= next_status:
                next_status = now + 1
                s = state.snapshot(now)
                where = (f"{s['provider']} ±{s['acc']:.0f} m, {s['age']:.0f} s old"
                         if s["flags"] & F_FIX else "no location yet")
                baro = f"{s['pressure']:.2f} hPa" if s["pressure"] is not None else "no barometer"
                fl = f"floor {s['floor']}" if s["floor"] is not None else "floor ? (type cal <floor>)"
                with log_lock:
                    sys.stdout.write(f"\r\033[K{len(clients)} DS | {where} | {baro} | {fl} | {sent} sent")
                    sys.stdout.flush()
    except KeyboardInterrupt:
        print("\nStopping")
    finally:
        stop.set()
        for p in PROCS:
            stop_proc(p)
        if not a.simulate:
            if shutil.which("termux-sensor"):
                subprocess.run(["termux-sensor", "-c"], capture_output=True, timeout=10)
            if shutil.which("termux-wake-unlock"):
                subprocess.run(["termux-wake-unlock"])


if __name__ == "__main__":
    main()
