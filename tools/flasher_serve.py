#!/usr/bin/env python3
"""Local server for the browser flasher (docs/flasher.html).

Web Serial only works on https:// or http://localhost, so this serves the
flasher on 127.0.0.1 and opens it in the browser. Besides the page it exposes
the release images under firmware/ and the images of local PlatformIO builds
(.pio/build/<env>/) so a fresh build can be flashed from the page.

Only an allow-list is served (docs/, firmware/, four .bin names per build);
the rest of the repository (.env, src/local_config.h, ...) is never readable.

    python tools/flasher_serve.py [--port 8765] [--no-browser]
"""
import argparse
import http.server
import json
import mimetypes
import re
import socketserver
import webbrowser
from pathlib import Path
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parent.parent
STATIC_DIRS = ("docs", "firmware")
BUILD_DIR = ROOT / ".pio" / "build"
# file name -> flash offset (partitions.csv: otadata 0xf000, ota_0 0x20000)
BUILD_PARTS = (
    ("bootloader.bin", 0x0),
    ("partitions.bin", 0x8000),
    ("ota_data_initial.bin", 0xF000),
    ("firmware.bin", 0x20000),
)
REQUIRED = {"bootloader.bin", "partitions.bin", "firmware.bin"}
ENV_RE = re.compile(r"^[A-Za-z0-9_.-]+$")
ALLOWED_HOSTS = {"localhost", "127.0.0.1", "[::1]"}


def local_builds():
    out = []
    if not BUILD_DIR.is_dir():
        return out
    for env_dir in sorted(BUILD_DIR.iterdir()):
        if not env_dir.is_dir() or not ENV_RE.match(env_dir.name):
            continue
        present = {name for name, _ in BUILD_PARTS if (env_dir / name).is_file()}
        if not REQUIRED <= present:
            continue
        fw = env_dir / "firmware.bin"
        out.append({
            "env": env_dir.name,
            "size": fw.stat().st_size,
            "mtime": int(fw.stat().st_mtime),
            "version": "build " + env_dir.name,
            "parts": [{"file": n, "offset": o} for n, o in BUILD_PARTS if n in present],
        })
    out.sort(key=lambda b: b["mtime"], reverse=True)
    return out


class Handler(http.server.BaseHTTPRequestHandler):
    server_version = "AirPrintFlasher/1.0"

    def log_message(self, fmt, *args):  # quieter console
        print("  " + fmt % args)

    def send_bytes(self, code, data, ctype):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(data)

    def not_found(self):
        self.send_bytes(404, b"not found\n", "text/plain; charset=utf-8")

    def send_file(self, path):
        ctype = mimetypes.guess_type(path.name)[0] or "application/octet-stream"
        if path.suffix == ".bin":
            ctype = "application/octet-stream"
        if ctype.startswith("text/") or ctype in ("application/json", "application/javascript"):
            ctype += "; charset=utf-8"
        self.send_bytes(200, path.read_bytes(), ctype)

    def do_HEAD(self):
        self.do_GET()

    def do_GET(self):
        host = (self.headers.get("Host") or "").rsplit(":", 1)[0].lower()
        if host not in ALLOWED_HOSTS:  # DNS rebinding guard
            self.send_bytes(403, b"forbidden host\n", "text/plain; charset=utf-8")
            return
        path = unquote(urlsplit(self.path).path)
        if path in ("/", "/index.html", "/flasher"):
            self.send_response(302)
            self.send_header("Location", "/docs/flasher.html")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if path == "/local/list":
            body = json.dumps(local_builds()).encode()
            self.send_bytes(200, body, "application/json; charset=utf-8")
            return
        m = re.match(r"^/local/([^/]+)/([^/]+)$", path)
        if m:
            env, name = m.groups()
            if ENV_RE.match(env) and name in dict(BUILD_PARTS):
                f = BUILD_DIR / env / name
                if f.is_file():
                    self.send_file(f)
                    return
            self.not_found()
            return
        parts = [p for p in path.split("/") if p]
        if parts and parts[0] in STATIC_DIRS and ".." not in parts:
            f = (ROOT.joinpath(*parts)).resolve()
            base = (ROOT / parts[0]).resolve()
            if f.is_file() and base in f.parents:
                self.send_file(f)
                return
        self.not_found()


class Server(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True
    allow_reuse_address = False


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port", type=int, default=8765)
    ap.add_argument("--no-browser", action="store_true")
    args = ap.parse_args()
    srv = None
    for port in range(args.port, args.port + 20):
        try:
            srv = Server(("127.0.0.1", port), Handler)
            break
        except OSError:
            continue
    if srv is None:
        raise SystemExit("no free port from %d" % args.port)
    url = "http://localhost:%d/docs/flasher.html" % srv.server_address[1]
    print("AirPrint ESP flasher: " + url)
    builds = local_builds()
    print("Local builds: " + (", ".join(b["env"] for b in builds) or "none (pio run -e <env>)"))
    print("Ctrl+C to stop.")
    if not args.no_browser:
        webbrowser.open(url)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        srv.server_close()


if __name__ == "__main__":
    main()
