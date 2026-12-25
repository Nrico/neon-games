#!/usr/bin/env python3
"""Pack the three Neon firmwares, screenshots and flashing code into ../docs/index.html.

  python3 build.py            use the firmware already built in each project
  python3 build.py --compile  run PlatformIO in each project first
"""
import base64, gzip, hashlib, json, pathlib, re, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
ENV = "st7789"
BOOT_APP0 = pathlib.Path.home() / ".platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
b64 = lambda b: base64.b64encode(b).decode()
pack = lambda b: b64(gzip.compress(b, 9, mtime=0))

out, boot = [], None
for c in json.loads((HERE / "collections.json").read_text()):
    proj = (HERE / c.pop("project")).resolve()
    if "--compile" in sys.argv:
        subprocess.run(["pio", "run", "-e", ENV], cwd=proj, check=True)
    b = proj / ".pio/build" / ENV
    app = (b / "firmware.bin").read_bytes()
    built = (b / "firmware.bin").stat().st_mtime
    newer = [f.name for f in [*(proj / "src").iterdir(), proj / "platformio.ini"] if f.stat().st_mtime > built]
    if newer:
        sys.exit(f"{c['name']}: {', '.join(newer)} changed after the firmware was built. Run with --compile.")
    assert app[0] == 0xE9 and app[12] == 9, f"{c['name']}: not an ESP32-S3 app"
    parts = [(0x0, (b / "bootloader.bin").read_bytes()), (0x8000, (b / "partitions.bin").read_bytes()), (0xE000, BOOT_APP0.read_bytes())]
    # Settings and best scores live at 0x9000-0xDFFF. Nothing may be written there.
    assert all(a + len(d) <= 0x9000 or a >= 0xE000 for a, d in parts) and 0xE000 + len(parts[2][1]) <= 0x10000
    if boot is None: boot = parts
    assert boot == parts, f"{c['name']}: boot files differ from the other collections"
    app += b"\xff" * (-len(app) % 4)
    c["app"], c["size"], c["md5"] = pack(app), len(app), hashlib.md5(app).hexdigest()
    c["games"] = [{"name": n, "line": l, "img": "data:image/png;base64," + b64((HERE / f"src/screens/{k}.png").read_bytes())} for k, n, l in c["games"]]
    out.append(c)
    print(f"{c['name']:12} {len(app):7} bytes  md5 {c['md5']}")

font = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", (HERE / "../games/space/src/font5x7.h").read_text())]
data = {"boot": [{"address": a, "data": pack(d)} for a, d in boot], "collections": out,
        "font": font[32 * 5:96 * 5]}
html = (HERE / "src/page.html").read_text()
for tag, text in {"/*CSS*/": (HERE / "src/page.css").read_text(),
                  "/*ESPTOOL*/": (HERE / "vendor/esptool-s3.js").read_text(),
                  "/*DATA*/": "const DATA=" + json.dumps(data).replace("</", "<\\/") + ";",
                  "/*APP*/": (HERE / "src/app.js").read_text()}.items():
    assert html.count(tag) == 1
    html = html.replace(tag, text)
(HERE / "../docs/index.html").write_text(html)
(HERE / "../docs/licenses.txt").write_text((HERE / "vendor/licenses.txt").read_text())
print(f"docs/index.html  {len(html) / 1e6:.2f} MB")
