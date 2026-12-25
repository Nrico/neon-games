# Installer page

`build.py` packs the three games' firmware, the screenshots and the flashing code into one file, `../docs/index.html`.

- `python3 build.py --compile` builds the games first. Without it, the script uses the existing builds and stops if any source is newer than its firmware.
- Names, descriptions and project folders are in `collections.json`; screenshots (128 × 128) are in `src/screens`.
- Before releasing a changed game, add the previous build's size and MD5 to that collection's `older` list, so the page recognizes it on boards.
- Nothing is ever written to 0x9000-0xDFFF, where the games keep best scores and settings.
