# Neon games for the LOLIN S3 Mini Pro

Seventeen tiny games for a board the size of a postage stamp. You can put them on yours from a web page, with nothing to install on your computer.

<img src="promo/neon-games.gif" width="560" alt="A one-inch board with a small screen playing a series of pixel-art games, ending with all 17 games playing at once">

### [Open the installer](https://nrico.github.io/neon-games/)

Works in Chrome or Edge on a computer. Safari, Firefox and phones can't talk to USB boards.

[![The installer page, showing Neon Arcade, Neon Miami and Neon Space side by side](images/installer.png)](https://nrico.github.io/neon-games/)

## The games

**Neon Arcade:** Neon Run, Neon Hop, Neon Stack, Orbit, Sky Drop, Neon Breaker and Neon Pinball. Play with the buttons or by tilting the board. [How to play](games/arcade/README.md)

![Seven Neon Arcade screenshots](images/arcade.png)

**Neon Miami:** Ocean Drive, Dirt Bike, Speedboat, Fan Boat, Jet Ski and Big Catch. Cash is the score. [How to play](games/miami/README.md)

<img src="images/miami.png" width="86%" alt="Six Neon Miami screenshots">

**Neon Space:** Lunar Lander, Star Battle, Moon Buggy and Star Hopper. [How to play](games/space/README.md)

<img src="images/space.png" width="57%" alt="Four Neon Space screenshots">

A board holds one collection at a time. You can switch whenever you like, and best scores stay on the board.

## The board

![The front of the board with its screen, three buttons, reset button, RGB light, pins and USB-C port labelled](images/board.png)

The LOLIN S3 Mini Pro has an ESP32-S3 chip (ESP32-S3FH4R2) with 4 MB of flash and 2 MB of PSRAM, a 128 × 128 screen, a motion sensor, three buttons and an RGB light. It measures 34.3 × 25.4 mm.

- [Manufacturer's page](https://www.wemos.cc/en/latest/s3/s3_mini_pro.html): specs, pins and examples
- [Schematic (PDF)](https://www.wemos.cc/en/latest/_static/files/sch_s3_mini_pro_v1.0.0.pdf) and [dimensions (PDF)](https://www.wemos.cc/en/latest/_static/files/dim_s3_mini_pro_v1.0.0.pdf)

### Where to buy one

> [!NOTE]
> The board is sold with more than one kind of screen, and they look alike. The kind these games were made on is recognized and starts by itself. On any other, the first start shows test cards: press any button on the board while the card has **no red edge**. Only the first kind has been tried on a real board, so if none of the cards looks right, please open an issue.

| Seller | Screen |
|---|---|
| [LOLIN on AliExpress](https://www.aliexpress.com/item/3256807173247391.html), the manufacturer's own "Buy it" link | Ask before ordering |
| [Bits4Bots on Tindie](https://www.tindie.com/products/bits4bots/s3-mini-pro-v100-lolin-wifi-bluetooth-iot/) | Listed as GC9A01 when checked in December 2026 |
| [HiTechChain](https://hitechchain.se/en/startsida/s3-mini-pro-v100-lolin-wifi-bluetooth-iot-board-based-esp32-s3fh4r2-tft-imu), Sweden | Listed as GC9A01 when checked in December 2026 |

These links are for convenience. Nobody here earns anything from them.

## Put a game on your board

Installing replaces whatever is on the board now, including the MicroPython it ships with.

**1. Plug the board into your computer** with a USB-C cable. Use one that carries data, since some only charge.

<img src="images/step1.png" width="560" alt="The board connected to a laptop with a USB-C cable">

**2. [Open the installer](https://nrico.github.io/neon-games/), pick a collection and press Install.**

<img src="images/step2.png" width="560" alt="The installer page with Neon Space selected and the pointer on the Install button">

**3. Choose "USB JTAG/serial debug unit"** in the browser's list and press Connect.

<img src="images/step3.png" width="560" alt="The browser's list of boards with USB JTAG/serial debug unit selected">

**4. Play.** It takes a few seconds, then the board restarts into the game menu. If it shows a test card first, press any button on the board while the card has no red edge. L and R choose a game and OK starts it.

<img src="images/step4.png" width="560" alt="Three boards running Neon Arcade, Neon Miami and Neon Space">

### If something goes wrong

| What you see | What to do |
|---|---|
| The board isn't in the list | Try another USB cable. Then unplug the board, hold **L** while you plug it back in, let go and press Install again. |
| "Another program is using the board" | Close any serial monitor, Arduino window or other tab connected to it. |
| The install stopped partway | Press Try again. An unfinished install can't harm the board. |
| The screen stays dark afterwards | Unplug the board and plug it back in. |
| You picked the wrong test card, or the screen is black or scrambled | The wrong screen was chosen. Hold the **right button** while you plug the board in, then press any button when the card has no red edge. |

### What the installer does

It checks that the board has an ESP32-S3 with 4 MB of flash, then looks at what's already on it and asks before replacing anything it doesn't recognize. It writes the game, has the board verify every part, and leaves the area with best scores and settings alone. Everything happens between your browser and the board. The page sends nothing anywhere.

You can also save [`docs/index.html`](docs/index.html) and open it from your own computer. The games are inside the file, so it works offline.

## Build from source

You need [PlatformIO](https://platformio.org/install/cli). With the board plugged in:

```bash
cd games/space        # or arcade, miami
pio run -t upload
```

The game code doesn't depend on the hardware, so on a Mac `games/miami/host/build.sh` and `games/space/host/build.sh` play the games without a board and save screenshots.

After changing a game, repack the installer page:

```bash
python3 installer/build.py --compile
```

| Folder | What's in it |
|---|---|
| `games/` | The three collections, each a PlatformIO project |
| `installer/` | The installer page's source, and the script that packs the games into it |
| `docs/` | The finished page, served by GitHub Pages |
| `images/` | The pictures in this README, and the script that draws them |
| `promo/` | The animated GIF, a [25-second video with music](promo/neon-games.mp4), and the scripts that record the games and build both |

## License

[MIT](LICENSE). The games and the installer include other people's open-source work, listed in [THIRD-PARTY.md](THIRD-PARTY.md). This is a hobby project and isn't connected with WEMOS or LOLIN.
