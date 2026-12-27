#!/usr/bin/env python3
"""Makes demo/index.html: page.html with the firmware's own code in it, compiled to WebAssembly.

    pip install ziglang && python3 demo/build.py
"""
import base64
import pathlib
import subprocess
import sys
import tempfile

here = pathlib.Path(__file__).resolve().parent
src = here.parent / "firmware" / "src"
with tempfile.TemporaryDirectory() as tmp:
    wasm = pathlib.Path(tmp) / "deck.wasm"
    subprocess.run([sys.executable, "-m", "ziglang", "cc", "-target", "wasm32-wasi", "-mexec-model=reactor", "-Oz", "-s",
                    "-Wall", "-Wextra", f"-I{src}", here / "demo.c", src / "deck.c", src / "brands.c", src / "presets.c",
                    src / "screen.c",
                    "-o", wasm], check=True)
    code = base64.b64encode(wasm.read_bytes()).decode()
page = (here / "page.html").read_text(encoding="utf-8")
assert page.count("@WASM@") == 1
(here / "index.html").write_text(page.replace("@WASM@", code), encoding="utf-8")
print(f"demo/index.html: {len(code) * 3 // 4} bytes of firmware")
