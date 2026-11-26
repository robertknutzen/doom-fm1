#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Serve the web patcher (web/) on this computer: http://localhost:8000. WebMIDI needs https or localhost, so open it
through this rather than as a file.

  tools/serve_web.py [--port 8000]

The page patches web/doomed.fwsc, which a release build writes (./build.sh GENMIDI=... FACE=... SFX=... --release X.Y,
with Freedoom's WAD). It listens on 127.0.0.1 only.
"""
import argparse
import functools
import http.server
import sys
from pathlib import Path

WEB = Path(__file__).resolve().parent.parent / "web"


def main():
    ap = argparse.ArgumentParser(description="serve web/ on localhost")
    ap.add_argument("--port", type=int, default=8000)
    a = ap.parse_args()
    if not (WEB / "doomed.fwsc").exists():
        print("serve_web: no web/doomed.fwsc yet: build a release first (./build.sh ... --release X.Y)", file=sys.stderr)
    class Handler(http.server.SimpleHTTPRequestHandler):
        extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, ".js": "text/javascript",
                          ".mjs": "text/javascript", ".fwsc": "application/octet-stream"}
    handler = functools.partial(Handler, directory=str(WEB))
    with http.server.ThreadingHTTPServer(("127.0.0.1", a.port), handler) as srv:
        print(f"DOOMed WAD patcher: http://localhost:{a.port}/  (Ctrl-C stops)")
        try:
            srv.serve_forever()
        except KeyboardInterrupt:
            pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
