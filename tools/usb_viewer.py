#!/usr/bin/env python3
"""Show the detector's web page on this computer over the USB cable, no Wi-Fi needed.

Reads the "@drones {json}" lines the firmware sends on the native USB port and serves the
board's own page (taken from src/web_page.h) with that data on http://localhost:8080.
Other serial lines are printed here, like `pio device monitor`.

Usage: python3 tools/usb_viewer.py [--port /dev/ttyACM0] [--http 8080]
Needs pyserial (PlatformIO's Python has it: ~/.platformio/penv/bin/python).
"""
import argparse
import re
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import serial
from serial.tools import list_ports

PAGE_SRC = Path(__file__).resolve().parent.parent / "src" / "web_page.h"
ESPRESSIF_VID = 0x303A
STALE_S = 5  # no table line for this long: tell the page the link is lost

latest = {"json": None, "at": 0.0}


def load_page() -> bytes:
    m = re.search(r'R"HTML\((.*)\)HTML"', PAGE_SRC.read_text(encoding="utf-8"), re.S)
    if not m:
        sys.exit(f"Web page not found in {PAGE_SRC}")
    return m.group(1).encode("utf-8")


def find_port() -> str:
    for p in list_ports.comports():
        if p.vid == ESPRESSIF_VID:
            return p.device
    sys.exit("No ESP32-S3 on native USB found, pass --port")


def read_serial(port: str) -> None:
    while True:
        try:
            s = serial.Serial()
            s.port, s.baudrate, s.timeout = port, 115200, 1
            s.dtr = s.rts = False  # limits resets; Linux may still reset the board once on open
            s.open()
            print(f"[viewer] connected to {port}", flush=True)
            while True:  # not `for raw in s`: that stops at the first read timeout
                raw = s.readline()
                if not raw:
                    continue
                line = raw.decode("utf-8", "replace").rstrip("\r\n")
                if line.startswith("@drones "):
                    latest["json"] = line[8:].encode("utf-8")
                    latest["at"] = time.time()
                elif line:
                    print(line, flush=True)
        except (serial.SerialException, OSError) as e:
            print(f"[viewer] {port}: {e}, retrying", flush=True)
            time.sleep(2)


def make_handler(page: bytes):
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            if self.path == "/":
                self.reply(200, "text/html; charset=utf-8", page)
            elif self.path.startswith("/api/drones"):
                if latest["json"] and time.time() - latest["at"] < STALE_S:
                    self.reply(200, "application/json", latest["json"])
                else:
                    self.reply(503, "application/json", b'{"error":"no data from board"}')
            else:
                self.reply(404, "text/plain", b"not found")

        def reply(self, code, ctype, body):
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *args):
            pass

    return Handler


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port", help="serial port, default: first Espressif native USB port")
    ap.add_argument("--http", type=int, default=8080, help="local web port (default 8080)")
    args = ap.parse_args()

    port = args.port or find_port()
    threading.Thread(target=read_serial, args=(port,), daemon=True).start()
    server = ThreadingHTTPServer(("127.0.0.1", args.http), make_handler(load_page()))
    print(f"[viewer] open http://localhost:{args.http}/  (Ctrl+C to stop)", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
