"""Draws the still parts of the GIF and the video from plates.html, using Google Chrome."""
import pathlib, re, subprocess, tempfile
import numpy as np
from PIL import Image
HERE = pathlib.Path(__file__).resolve().parent
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"

def plate(query):
    font = re.findall(r"0x[0-9A-Fa-f]{2}", (HERE / "../games/space/src/font5x7.h").read_text())[32 * 5:96 * 5]
    page = HERE / f".plate-{abs(hash(query))}.html"
    page.write_text((HERE / "plates.html").read_text().replace("// The still", f"const GLYPHS=[{','.join(font)}];\n// The still", 1))
    try:
        with tempfile.TemporaryDirectory() as t:
            subprocess.run([CHROME, "--headless", "--disable-gpu", "--hide-scrollbars", "--no-first-run", "--allow-file-access-from-files", "--default-background-color=00000000",
                            f"--user-data-dir={t}", "--window-size=1080,1080", "--force-device-scale-factor=1", f"--screenshot={t}/o.png", page.as_uri() + query], check=True, capture_output=True)
            return np.array(Image.open(f"{t}/o.png").convert("RGBA"))
    finally:
        page.unlink()
