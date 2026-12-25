// NEON MIAMI firmware for the WEMOS LOLIN S3 Mini Pro: six Miami mini games
// behind a game-select menu. Hardware glue only: display, buttons, RGB LED,
// saved best scores, serial controls. The games live in their own headers.
#include <Arduino.h>
#include <Preferences.h>
#include "screen_choice.h"
#include <TFT_eSPI.h>
#include "menu.h"
#include "drive.h"
#include "dirt.h"
#include "boat.h"
#include "fanboat.h"
#include "jetski.h"
#include "fish.h"

constexpr int PIN_LEFT = 0, PIN_OK = 47, PIN_RIGHT = 48;
constexpr int PIN_RGB = 8, PIN_RGB_PWR = 7;
constexpr int CPU_MHZ = 160;                 // plenty for these; keeps the chip cool
constexpr uint32_t FRAME_US = 16667;         // 60 fps cap
constexpr uint32_t LONG_PRESS_MS = 900, QUIT_HOLD_MS = 1000;

TFT_eSPI tft;
Preferences prefs;
static uint16_t fb[128 * 128];

// ---------------------------------------------------------------- screen
static void startPlain() { tft.init(); tft.setRotation(0); tft.setSwapBytes(true); }
static void screenCommand(uint8_t c, const uint8_t *d, size_t n) { tft.writecommand(c); while (n--) tft.writedata(*d++); }
static void pushFrame() {
  // Both kinds are started unmirrored, so only the window differs (TFT_eSPI keeps its own offsets private)
  uint8_t x = screen::winX, y = screen::winY, col[4] = {0, x, 0, uint8_t(x + 127)}, row[4] = {0, y, 0, uint8_t(y + 127)};
  screenCommand(0x2A, col, 4); screenCommand(0x2B, row, 4); screenCommand(0x2C, nullptr, 0);
  tft.pushColors(fb, 128 * 128, true);
}
gfx::Canvas canvas(fb);
menu::Menu menuUi;
drive::Drive driveGame;
dirt::Dirt dirtGame;
boat::Boat boatGame;
fanboat::FanBoat fanGame;
jetski::JetSki jetGame;
fish::Fish fishGame;
miami::Base *const games[menu::COUNT] = {&driveGame, &dirtGame, &boatGame, &fanGame, &jetGame, &fishGame};
bool inGame = false;

struct Button {
  int pin;
  explicit Button(int p) : pin(p) {}
  bool down = false, raw = false, pressed = false, released = false, longFired = false;
  uint32_t changedAt = 0, downAt = 0, lastTapLen = 9999;
  void poll(uint32_t now) {
    pressed = released = false;
    bool r = digitalRead(pin) == LOW;
    if (r != raw) { raw = r; changedAt = now; }
    if (raw != down && now - changedAt >= 8) {
      down = raw;
      if (down) { pressed = true; downAt = now; longFired = false; }
      else { released = true; lastTapLen = now - downAt; }
    }
  }
  uint32_t held(uint32_t now) const { return down ? now - downAt : 0; }
};
Button btnL(PIN_LEFT), btnOK(PIN_OK), btnR(PIN_RIGHT);

struct Led {
  float r = 0, g = 0, b = 0;
  uint8_t lr = 1, lg = 1, lb = 1;
  uint32_t lastWrite = 0;
  void kick(float R, float G, float B) { r = fmaxf(r, R); g = fmaxf(g, G); b = fmaxf(b, B); }
  void decay(float dt) { float k = expf(-dt * 6); r *= k; g *= k; b *= k; }
  void write(uint32_t now, float br, float bg, float bb) {
    if (now - lastWrite < 20) return;
    lastWrite = now;
    uint8_t R = uint8_t(fminf(255, fmaxf(r, br)) * 0.25f);   // the LED is very bright
    uint8_t G = uint8_t(fminf(255, fmaxf(g, bg)) * 0.25f);
    uint8_t B = uint8_t(fminf(255, fmaxf(b, bb)) * 0.25f);
    if (R == lr && G == lg && B == lb) return;
    lr = R; lg = G; lb = B;
    neopixelWrite(PIN_RGB, R, G, B);
  }
} led;

void setup() {
  setCpuFrequencyMhz(CPU_MHZ);
  Serial.begin(115200);
  pinMode(PIN_LEFT, INPUT_PULLUP);
  pinMode(PIN_OK, INPUT_PULLUP);
  pinMode(PIN_RIGHT, INPUT_PULLUP);
  pinMode(PIN_RGB_PWR, OUTPUT);
  digitalWrite(PIN_RGB_PWR, HIGH);
  neopixelWrite(PIN_RGB, 0, 0, 0);

  bool known = screen::readId() == screen::KNOWN_ID;
  startPlain();   // sets up the SPI bus, whichever screen it is
  screen::begin(known, fb, startPlain, screenCommand, pushFrame);

  prefs.begin("neonmiami", false);
  for (auto *g : games) { g->best = prefs.getUInt(g->prefKey(), 0); g->fx.rng ^= esp_random() | 1; g->reset(); }
  menuUi.sel = prefs.getUChar("last", 0) % menu::COUNT;

  delay(300);
  Serial.println();
  Serial.println("=== NEON MIAMI: OCEAN DRIVE, DIRT BIKE, SPEEDBOAT, FAN BOAT, JET SKI, BIG CATCH ===");
  Serial.printf("cpu %d MHz\n", getCpuFrequencyMhz());
  Serial.println("menu: L/R choose, OK start. In game: hold L+R pause. Results: OK retry, L/R menu.");
  Serial.println("serial: a/d tap L/R, A/D hold L/R (0.5s), w OK, W hold OK (1s), q pause/quit, 1-6 start a game, i info");
}

void loop() {
  static uint32_t lastUs = micros(), fpsAt = millis(), statAt = millis();
  static uint32_t frames = 0, fpsFrames = 0, renderUs = 0, pushUs = 0;
  static int fps = 0;
  static bool quitFired = false, chordUsed = false;
  static uint32_t serLUntil = 0, serRUntil = 0, serOkUntil = 0;

  uint32_t nowUs = micros();
  if (nowUs - lastUs < FRAME_US) { delayMicroseconds(200); return; }
  float dt = (nowUs - lastUs) / 1e6f;
  lastUs = nowUs;
  if (dt > 0.05f) dt = 0.05f;
  uint32_t now = millis();

  btnL.poll(now); btnOK.poll(now); btnR.poll(now);
  arcade::Pad pad;
  bool both = btnL.down && btnR.down;
  if (both) chordUsed = true;
  pad.menuTap = (btnL.released || btnR.released) && !chordUsed && (btnL.released ? btnL.lastTapLen : btnR.lastTapLen) < 400;
  bool tapL = btnL.released && !chordUsed && btnL.lastTapLen < 400;
  bool tapR = btnR.released && !chordUsed && btnR.lastTapLen < 400;
  if (!btnL.down && !btnR.down) chordUsed = false;
  pad.ok = btnOK.pressed;
  pad.okDown = btnOK.down;
  if (btnOK.down && !btnOK.longFired && btnOK.held(now) >= LONG_PRESS_MS) { btnOK.longFired = true; pad.okLong = true; }
  if (both && btnL.held(now) > QUIT_HOLD_MS && btnR.held(now) > QUIT_HOLD_MS) { if (!quitFired) pad.quit = true; quitFired = true; }
  if (!both) quitFired = false;
  pad.left = btnL.pressed; pad.right = btnR.pressed;
  pad.leftDown = btnL.down && !both; pad.rightDown = btnR.down && !both;

  int startGame = -1;
  while (Serial.available()) {
    char c = Serial.read();
    switch (c) {
      case 'a': tapL = true; pad.left = true; pad.menuTap = true; serLUntil = now + 150; break;
      case 'd': tapR = true; pad.right = true; pad.menuTap = true; serRUntil = now + 150; break;
      case 'A': serLUntil = now + 500; break;
      case 'D': serRUntil = now + 500; break;
      case 'w': case ' ': pad.ok = true; serOkUntil = now + 120; break;
      case 'W': pad.ok = true; serOkUntil = now + 1000; break;
      case 'q': pad.quit = true; break;
      case 'i': Serial.printf("%s fps=%d cash=%ld state=%d\n", inGame ? games[menuUi.sel]->prefKey() : "menu", fps,
                              games[menuUi.sel]->cash, games[menuUi.sel]->st); break;
      default: if (c >= '1' && c <= '6') startGame = c - '1'; break;
    }
  }
  if (int32_t(serLUntil - now) > 0) pad.leftDown = true;
  if (int32_t(serRUntil - now) > 0) pad.rightDown = true;
  if (int32_t(serOkUntil - now) > 0) pad.okDown = true;

  bool switched = false;
  if (startGame >= 0) { menuUi.sel = startGame; inGame = true; switched = true; games[startGame]->start(); }
  if (!inGame) {
    menuUi.update(dt);
    if (tapL) menuUi.move(-1);
    else if (tapR) menuUi.move(1);
    else if (pad.ok) {
      inGame = true; switched = true;
      prefs.putUChar("last", menuUi.sel);
      games[menuUi.sel]->start();
    }
  }

  miami::Base &g = *games[menuUi.sel];
  arcade::Pad gp = (inGame && !switched) ? pad : arcade::Pad();
  uint32_t before = g.best;
  g.update(dt, gp);
  if (g.best != before) prefs.putUInt(g.prefKey(), g.best);
  if (inGame && g.atTitle()) inGame = false;

  led.decay(dt);
  if (inGame) {
    led.kick(g.kr, g.kg, g.kb);
    led.write(now, g.ar, g.ag, g.ab);
  } else {
    float s = 0.5f + 0.5f * sinf(menuUi.clock * 2);
    led.write(now, 70 * s, 10 * s, 50 * s);
  }
  g.kr = g.kg = g.kb = 0;

  uint32_t t0 = micros();
  g.draw(canvas);
  if (!inGame) {
    char bs[20], bestStr[28];
    miami::money(bs, sizeof bs, long(g.best));
    snprintf(bestStr, sizeof bestStr, "BEST %s", bs);
    menuUi.draw(canvas, bestStr);
  }
  uint32_t t1 = micros();
  pushFrame();
  uint32_t t2 = micros();
  renderUs += t1 - t0; pushUs += t2 - t1;
  ++frames; ++fpsFrames;
  if (now - fpsAt >= 1000) { fps = fpsFrames; fpsFrames = 0; fpsAt = now; }
  if (now - statAt >= 5000) {
    uint32_t n = frames;
    Serial.printf("[stats] fps=%d render=%.1fms push=%.1fms %s temp=%.0fC\n", fps,
                  n ? renderUs / 1000.0f / n : 0, n ? pushUs / 1000.0f / n : 0,
                  inGame ? g.prefKey() : "menu", temperatureRead());
    renderUs = pushUs = 0; frames = 0; statAt = now;
  }
}
