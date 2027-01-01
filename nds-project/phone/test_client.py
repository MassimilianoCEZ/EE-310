#!/usr/bin/env python3
"""
test_client.py - check the phone's stream from a laptop, before trying the DS.

Join the phone's hotspot with the laptop, then:
  python test_client.py               # finds the phone by broadcast
  python test_client.py 10.42.0.1     # or give the phone's address
  python test_client.py --cal 1       # also tell it you're on floor 1
It asks for the same binary packets the DS gets and prints them decoded.
"""
import argparse
import socket
import struct
import time

PACKET = struct.Struct("<4sHHIiiIiIibBH")
FLAGS = {1: "fix", 2: "stale", 4: "pressure", 8: "floor", 16: "gps"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("phone", nargs="?", default="255.255.255.255")
    ap.add_argument("--port", type=int, default=5005)
    ap.add_argument("--cal", type=int, help="send CAL <floor> once")
    ap.add_argument("--count", type=int, default=0, help="stop after this many packets")
    ap.add_argument("--json", action="store_true", help="ask for JSON lines instead")
    a = ap.parse_args()

    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    s.settimeout(0.5)
    dest = (a.phone, a.port)
    hello = b"HELLO JSON" if a.json else b"HELLO"
    s.sendto(hello, dest)
    last_hello, got, cal_sent = time.time(), 0, False
    while not a.count or got < a.count:
        if time.time() - last_hello > 5:
            s.sendto(hello, dest)
            last_hello = time.time()
        try:
            data, addr = s.recvfrom(2048)
        except socket.timeout:
            if not got:
                print(f"waiting for the phone at {a.phone}:{a.port} ...")
            continue
        if dest[0] == "255.255.255.255":
            dest = (addr[0], a.port)
            print(f"found the phone at {addr[0]}")
        got += 1
        if a.cal is not None and not cal_sent:
            s.sendto(f"CAL {a.cal}".encode(), dest)
            cal_sent = True
        if a.json:
            print(data.decode().strip())
            continue
        if len(data) != PACKET.size:
            print(f"odd packet, {len(data)} bytes")
            continue
        (magic, ver, flags, seq, e, n, acc, galt, pres, balt, floor, _, age) = PACKET.unpack(data)
        names = ",".join(v for k, v in FLAGS.items() if flags & k) or "-"
        pos = f"E {e / 100:.2f} N {n / 100:.2f} ±{acc / 100:.0f} m, {age / 10:.1f} s old" \
            if flags & 1 else "no location"
        baro = f"{pres / 100:.2f} hPa, alt {balt / 100:.2f} m" if flags & 4 else "no barometer"
        fl = f"floor {floor}" if flags & 8 else "floor ?"
        print(f"#{seq} [{names}] {pos} | {baro} | {fl}")
    s.sendto(b"BYE", dest)


if __name__ == "__main__":
    main()
