// NEON ARCADE firmware for the WEMOS LOLIN S3 Mini Pro: a game-select menu,
// NEON RUN, NEON HOP, NEON STACK, ORBIT, SKY DROP, NEON BREAKER and NEON PINBALL.
// Hardware glue only: display, buttons, QMI8658 motion, RGB LED, saved
// records, serial controls. The games live in their own headers.
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include "screen_choice.h"
#include <TFT_eSPI.h>
#include "render.h"
#include "hop_render.h"
#include "menu.h"
#include "stack.h"
#include "orbit.h"
#include "drop.h"
#include "breaker.h"
#include "pinball.h"

// ---- board pins (S3 Mini Pro schematic / pins_arduino.h) ----
constexpr int PIN_LEFT = 0, PIN_OK = 47, PIN_RIGHT = 48;
constexpr int PIN_RGB = 8, PIN_RGB_PWR = 7;
constexpr int PIN_SDA = 12, PIN_SCL = 11;
constexpr int DISPLAY_ROTATION = 0;   // change if your screen is mounted differently

constexpr uint32_t FRAME_US = 16667;  // 60 fps cap
constexpr uint32_t LONG_PRESS_MS = 900, DOUBLE_TAP_MS = 230, QUIT_HOLD_MS = 1000;

TFT_eSPI tft;
Preferences prefs;
static uint16_t fb[128 * 128];

// ---------------------------------------------------------------- screen
static void startPlain() { tft.init(); tft.setRotation(DISPLAY_ROTATION); tft.setSwapBytes(true); }
static void screenCommand(uint8_t c, const uint8_t *d, size_t n) { tft.writecommand(c); while (n--) tft.writedata(*d++); }
static void pushFrame() {
  // Both kinds are started unmirrored, so only the window differs (TFT_eSPI keeps its own offsets private)
  uint8_t x = screen::winX, y = screen::winY, col[4] = {0, x, 0, uint8_t(x + 127)}, row[4] = {0, y, 0, uint8_t(y + 127)};
  screenCommand(0x2A, col, 4); screenCommand(0x2B, row, 4); screenCommand(0x2C, nullptr, 0);
  tft.pushColors(fb, 128 * 128, true);
}
gfx::Canvas canvas(fb);
nr::Game game;
nr::Renderer renderer;
hop::Game hopGame;
hop::Renderer hopRenderer;
menu::Menu menuUi;
stack::Stack stackGame;
orbit::Orbit orbitGame;
drop::Drop dropGame;
breaker::Breaker breakerGame;
pinball::Pinball pinballGame;
// The newer games share one interface; their menu items follow RUN and HOP.
arcade::Game *const extra[5] = {&stackGame, &orbitGame, &dropGame, &breakerGame, &pinballGame};
int extraIdx = 0;
enum App { APP_MENU, APP_RUN, APP_HOP, APP_EXTRA } app = APP_MENU;
int bgGame = menu::RUN;   // which attract mode plays behind the menu

// ------------------------------------------------------------------ buttons
struct Button {
  int pin;
  explicit Button(int p) : pin(p) {}
  bool down = false, raw = false, pressed = false, released = false, longFired = false;
  uint32_t changedAt = 0, downAt = 0, lastTapAt = 0, lastTapLen = 9999;
  void poll(uint32_t now) {
    pressed = released = false;
    bool r = digitalRead(pin) == LOW;
    if (r != raw) { raw = r; changedAt = now; }
    if (raw != down && now - changedAt >= 8) {    // 8 ms debounce
      down = raw;
      if (down) { pressed = true; downAt = now; longFired = false; }
      else { released = true; lastTapLen = now - downAt; }
    }
  }
  uint32_t held(uint32_t now) const { return down ? now - downAt : 0; }
};
Button btnL(PIN_LEFT), btnOK(PIN_OK), btnR(PIN_RIGHT);

// ------------------------------------------------------------------ QMI8658
struct Qmi8658 {
  uint8_t addr = 0;
  bool write(uint8_t reg, uint8_t v) {
    Wire.beginTransmission(addr); Wire.write(reg); Wire.write(v);
    return Wire.endTransmission() == 0;
  }
  bool read(uint8_t reg, uint8_t *buf, int n) {
    Wire.beginTransmission(addr); Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(int(addr), n) != n) return false;
    for (int i = 0; i < n; ++i) buf[i] = Wire.read();
    return true;
  }
  bool begin() {
    for (uint8_t a : {uint8_t(0x6B), uint8_t(0x6A)}) {
      addr = a;
      uint8_t who = 0;
      if (read(0x00, &who, 1) && who == 0x05) {
        write(0x02, 0x40);   // CTRL1: register auto-increment, little endian
        write(0x03, 0x15);   // CTRL2: accel +-4 g, ~235 Hz
        write(0x04, 0x55);   // CTRL3: gyro +-512 dps, ~235 Hz
        write(0x08, 0x03);   // CTRL7: accelerometer + gyro on
        delay(60);
        return true;
      }
    }
    addr = 0;
    return false;
  }
  // Accel in g, gyro in degrees per second.
  bool sample(float a[3], float g[3]) {
    uint8_t b[12];
    if (!read(0x35, b, 12)) return false;
    for (int i = 0; i < 3; ++i) {
      a[i] = int16_t(b[i * 2] | b[i * 2 + 1] << 8) / 8192.0f;
      g[i] = int16_t(b[6 + i * 2] | b[7 + i * 2] << 8) / 64.0f;
    }
    return true;
  }
} imu;

// ------------------------------------------------------------------ motion
// Tilt steering and flick-to-hop. Which sensor axes mean "right" and "flick"
// depends on how the board is held, so a short guided setup learns them.
struct Motion {
  float a[3] = {0, 0, 1}, g[3] = {0, 0, 0};
  bool calibrated = false;
  int steerAxis = 0, steerGyro = 1, flickAxis = 0;
  float steerSign = 1, flickSign = 1, neutral = 0, filtered = 0;
  bool flickArmed = true, backArmed = true; uint32_t lastFlick = 0, lastBack = 0;

  enum Cal { OFF, LEVEL, RIGHT, RETURN, FLICK, DONE } cal = OFF;
  uint32_t calAt = 0; float lvl[3] = {0, 0, 0}, gyroSum[3] = {0, 0, 0}; int lvlN = 0; bool forceLevel = false;

  void sample() { if (game.imuOK) imu.sample(a, g); }
  float tilt() const { return steerSign * a[steerAxis]; }
  void center() {
    if (!game.imuOK || !calibrated) return;
    float sum = 0;
    for (int i = 0; i < 24; ++i) { sample(); sum += tilt(); delay(4); }
    neutral = sum / 24; filtered = 0;
  }
  float steer() {
    float t = (tilt() - neutral) * 2.6f;     // ~23 degrees for full lock
    filtered += (t - filtered) * 0.35f;
    float v = filtered, dz = 0.07f;
    if (fabsf(v) < dz) return 0;
    v = (v > 0 ? v - dz : v + dz) / (1 - dz);
    return nr::clampf(v, -1, 1);
  }
  bool flick(uint32_t now) {
    float v = flickSign * g[flickAxis];
    if (v < 90) flickArmed = true;
    if (flickArmed && v > 230 && now - lastFlick > 280 && now - lastBack > 380) { flickArmed = false; lastFlick = now; return true; }
    return false;
  }
  // The opposite flick (top edge away). Each direction ignores the other for a
  // moment so the return swing of a flick never counts as a flick back.
  bool flickBack(uint32_t now) {
    float v = -flickSign * g[flickAxis];
    if (v < 90) backArmed = true;
    if (backArmed && v > 260 && now - lastBack > 280 && now - lastFlick > 380) { backArmed = false; lastBack = now; return true; }
    return false;
  }
  void load() {
    calibrated = prefs.getBool("cal", false);
    steerAxis = prefs.getUChar("sAx", 0); steerGyro = prefs.getUChar("sGy", 1); flickAxis = prefs.getUChar("fAx", 0);
    steerSign = prefs.getChar("sSg", 1); flickSign = prefs.getChar("fSg", 1);
  }
  void save() {
    size_t n = prefs.putBool("cal", calibrated);
    n += prefs.putUChar("sAx", steerAxis); n += prefs.putUChar("sGy", steerGyro); n += prefs.putUChar("fAx", flickAxis);
    n += prefs.putChar("sSg", steerSign > 0 ? 1 : -1); n += prefs.putChar("fSg", flickSign > 0 ? 1 : -1);
    n += prefs.putBool("tilt", true);
    // read it back so a failed write shows up on serial instead of silently at the next boot
    bool ok = n == 7 && prefs.getBool("cal", false) == calibrated && prefs.getUChar("fAx", 9) == flickAxis;
    Serial.printf("motion setup %s (%u bytes written)\n", ok ? "saved" : "SAVE FAILED", unsigned(n));
  }
  // For when "right" during setup and "right" while playing disagree.
  void flipSteer() {
    steerSign = -steerSign; neutral = -neutral; filtered = 0;
    save();
    Serial.printf("steering flipped: accel axis %d sign %+.0f\n", steerAxis, steerSign);
  }
  void startCal(uint32_t now) {
    cal = LEVEL; calAt = now; lvlN = 0; forceLevel = false;
    Serial.println("motion setup started");
    for (int i = 0; i < 3; ++i) { lvl[i] = 0; gyroSum[i] = 0; }
  }
  // Returns true while the setup screen owns the game.
  // OK confirms (and is never a cancel); a tap on L or R cancels.
  bool updateCal(uint32_t now, bool ok, bool cancel) {
    if (cal == OFF) return false;
    if (cancel && cal != DONE) { cal = OFF; game.calibText = nullptr; Serial.println("motion setup cancelled"); return false; }
    float gmag = fabsf(g[0]) + fabsf(g[1]) + fabsf(g[2]);
    bool slow = now - calAt > 9000;   // stuck on a step: nudge with a hint
    switch (cal) {
      case LEVEL:
        game.calibStep = 0; game.calibText = "HOLD"; game.calibSub = "HOLD STEADY, THEN OK";
        if (ok) forceLevel = true;
        if (now - calAt > 300) {
          // A hand is never perfectly still, so only big movements restart the
          // capture. Pressing OK captures whatever pose the board is in now.
          if (gmag > 70 && !forceLevel) { lvlN = 0; for (auto &v : lvl) v = 0; }
          else { for (int i = 0; i < 3; ++i) lvl[i] += a[i]; ++lvlN; }
        }
        game.calibMeter = nr::clampf(lvlN / 45.0f * 2 - 1, -1, 1);   // fills left to right
        if (lvlN >= (forceLevel ? 12 : 45)) {
          for (auto &v : lvl) v /= lvlN;
          Serial.printf("motion setup: level %.2f %.2f %.2f g\n", lvl[0], lvl[1], lvl[2]);
          cal = RIGHT; calAt = now; forceLevel = false;
        }
        break;
      case RIGHT: {
        game.calibStep = 1; game.calibText = "TILT >"; game.calibSub = slow ? "TILT FURTHER RIGHT" : "ROLL IT TO THE RIGHT";
        int best = 0; float bd = 0;
        for (int i = 0; i < 3; ++i) {
          gyroSum[i] += fabsf(g[i]);
          float d = a[i] - lvl[i];
          if (fabsf(d) > fabsf(bd)) { bd = d; best = i; }
        }
        game.calibMeter = nr::clampf(fabsf(bd) / 0.35f, 0, 1);
        if (fabsf(bd) > 0.35f) {         // about 20 degrees
          steerAxis = best; steerSign = bd > 0 ? 1 : -1;
          steerGyro = 0;
          for (int i = 1; i < 3; ++i) if (gyroSum[i] > gyroSum[steerGyro]) steerGyro = i;
          Serial.printf("motion setup: steer accel axis %d sign %+.0f (gyro %d)\n", steerAxis, steerSign, steerGyro);
          cal = RETURN; calAt = now;
        }
      } break;
      case RETURN: {
        game.calibText = "LEVEL"; game.calibSub = "NOW BACK TO LEVEL";
        float d = steerSign * (a[steerAxis] - lvl[steerAxis]);
        game.calibMeter = nr::clampf(d / 0.45f, 0, 1);
        if ((fabsf(d) < 0.15f && gmag < 90) || (ok && fabsf(d) < 0.3f)) { cal = FLICK; calAt = now; }
      } break;
      case FLICK: {
        game.calibStep = 2; game.calibText = "FLICK!"; game.calibSub = slow ? "QUICK SNAP, TOP TO YOU" : "TIP THE TOP TOWARD YOU";
        int best = -1; float bv = 0;
        for (int i = 0; i < 3; ++i) if (i != steerGyro && fabsf(g[i]) > fabsf(bv)) { bv = g[i]; best = i; }
        game.calibMeter = nr::clampf(fabsf(bv) / 180, 0, 1);
        if (now - calAt > 300 && best >= 0 && fabsf(bv) > 180) {
          flickAxis = best; flickSign = bv > 0 ? 1 : -1;
          calibrated = true; game.tiltOn = true; save();
          neutral = steerSign * lvl[steerAxis];
          cal = DONE; calAt = now;
          Serial.printf("motion setup: steer accel axis %d sign %+.0f, flick gyro axis %d sign %+.0f\n",
                        steerAxis, steerSign, flickAxis, flickSign);
        }
      } break;
      case DONE:
        game.calibStep = 3; game.calibText = "READY!"; game.calibSub = "TILT STEERS, FLICK HOPS";
        game.calibMeter = 0;
        if (now - calAt > 1400) { cal = OFF; game.calibText = nullptr; return false; }
        break;
      default: break;
    }
    return true;
  }
} motion;

// ------------------------------------------------------------------ RGB LED
struct Led {
  float r = 0, g = 0, b = 0;
  uint8_t lr = 1, lg = 1, lb = 1;
  uint32_t lastWrite = 0;
  void kick(float R, float G, float B) { r = fmaxf(r, R); g = fmaxf(g, G); b = fmaxf(b, B); }
  void decay(float dt) { float k = expf(-dt * 6); r *= k; g *= k; b *= k; }
  void updateHop(const hop::Game &hg, float dt, uint32_t now) {
    decay(dt);
    if (hg.events & hop::EV_DIE) kick(255, 30, 60);
    if (hg.events & hop::EV_COIN) kick(200, 160, 0);
    if (hg.events & hop::EV_MILESTONE) kick(255, 0, 200);
    if (hg.events & hop::EV_HOP) kick(0, 70, 40);
    if (hg.events & hop::EV_BUMP) kick(80, 0, 80);
    float br = 0, bg = 30, bb = 15;
    bool warn = false;
    for (int r = int(hg.py) - 1; r <= int(hg.py) + 2; ++r) { const hop::Lane &L = hg.laneC(r); if (L.row == r && L.trainWarn()) warn = true; }
    if (warn && (int(hg.clock * 8) & 1)) { br = 200; bg = 0; bb = 0; }
    if (hg.state == hop::RESULTS || hg.state == hop::DYING) { float s = 0.5f + 0.5f * sinf(hg.clock * 5); br = 120 * s; bg = 0; bb = 40 * s; }
    write(now, br, bg, bb);
  }
  void write(uint32_t now, float br, float bg, float bb) {
    if (now - lastWrite < 30) return;
    lastWrite = now;
    uint8_t R = uint8_t(fminf(255, fmaxf(r, br)) * 0.25f);
    uint8_t G = uint8_t(fminf(255, fmaxf(g, bg)) * 0.25f);
    uint8_t B = uint8_t(fminf(255, fmaxf(b, bb)) * 0.25f);
    if (R == lr && G == lg && B == lb) return;
    lr = R; lg = G; lb = B;
    neopixelWrite(PIN_RGB, R, G, B);
  }
  void update(const nr::Game &gm, uint32_t ev, float dt, uint32_t now) {
    decay(dt);
    using namespace nr;
    if (ev & EV_HIT) kick(255, 0, 20);
    if (ev & EV_DEAD) kick(255, 40, 120);
    if (ev & EV_TRICK) kick(255, 0, 200);
    if (ev & EV_ORB) kick(160, 120, 0);
    if (ev & (EV_PAD | EV_DASH)) kick(0, 200, 255);
    if (ev & EV_NEAR) kick(0, 255, 150);
    if (ev & EV_GEM) kick(0, 255, 255);
    if (ev & EV_MAGNET) kick(255, 0, 255);
    if (ev & EV_CHECK) kick(255, 200, 0);
    if (ev & (EV_TICK | EV_GO)) kick(200, 200, 200);
    float br = 0, bg = 0, bb = 0;   // ambient colour under the flashes
    switch (gm.state) {
      case TITLE: { float s = 0.5f + 0.5f * sinf(gm.clock * 2); br = 40 * s; bb = 70 * s; } break;
      case PLAY:
        if (gm.boosting) { br = 30; bg = 160; bb = 255; }
        else if (gm.timeLeft < 10) { br = (int(gm.clock * 4) & 1) ? 160 : 20; }
        else { bg = gm.energy * 0.25f; bb = gm.energy * 0.5f; }
        break;
      case RESULTS: case CRASH: { float s = 0.5f + 0.5f * sinf(gm.clock * 5); br = 120 * s; } break;
      default: bb = 25; break;
    }
    write(now, br, bg, bb);   // the LED is very bright; write() scales it down
  }
} led;

// ------------------------------------------------------------------ setup
void saveSettings() { prefs.putBool("tilt", game.tiltOn); }

void setup() {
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

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  game.imuOK = imu.begin();

  prefs.begin("neonrun", false);
  game.best = prefs.getUInt("best", 0);
  hopGame.best = prefs.getUInt("hopBest", 0);
  for (auto *g : extra) g->best = prefs.getUInt(g->prefKey(), 0);
  renderer.showTitle = false;
  motion.load();
  game.tiltOn = game.imuOK && motion.calibrated && prefs.getBool("tilt", true);
  game.rng ^= esp_random();
  hopGame.rng ^= esp_random() | 1;
  if (game.imuOK && !motion.calibrated) motion.startCal(millis());   // first boot: teach it the grip

  delay(300);  // give the USB CDC port a moment so the banner is visible
  Serial.println();
  Serial.println("=== NEON ARCADE: RUN, HOP, STACK, ORBIT, SKY DROP, BREAKER, PINBALL ===");
  Serial.printf("display %dx%d  IMU %s  run best %u  hop best %u  tilt %s\n", tft.width(), tft.height(),
                game.imuOK ? (imu.addr == 0x6B ? "QMI8658@0x6B" : "QMI8658@0x6A") : "not found",
                unsigned(game.best), unsigned(hopGame.best), game.tiltOn ? "on" : "off");
  Serial.printf("motion %s (steer axis %d%+d, flick axis %d%+d)\n", motion.calibrated ? "calibrated" : "needs setup",
                motion.steerAxis, int(motion.steerSign), motion.flickAxis, int(motion.flickSign));
  Serial.println("menu: L/R choose, OK start, hold L+R motion setup");
  Serial.println("run: L/R steer, L+R boost, OK hop / roll, double-tap L/R dash, hold OK pause");
  Serial.println("hop: OK forward, L/R sideways, L+R back, hold OK pause (tilt: flick fwd/back, tilt sideways)");
  Serial.println("serial: a/d left/right, s back (hop), b boost, w OK, p pause, r menu, k motion setup, v flip steering, i info");
}

// ------------------------------------------------------------------ loop
void loop() {
  static uint32_t lastUs = micros(), fpsAt = millis(), statAt = millis();
  static uint32_t frames = 0, fpsFrames = 0, renderUs = 0, pushUs = 0;
  static int fps = 0;
  static float serialSteer = 0; static bool serialBoost = false; static uint32_t serialUntil = 0;
  static bool quitFired = false, chordUsed = false;
  bool serialOk = false;
  static uint32_t serialOkUntil = 0;   // serial 'w' also reads as OK held briefly (pinball launch)
  static uint32_t savedBest = game.best, savedHopBest = hopGame.best;
  static int sidePending = 0; static uint32_t sideAt = 0; static bool tiltSideArmed = true;
  int serialHop = 0;

  uint32_t nowUs = micros();
  if (nowUs - lastUs < FRAME_US) { delayMicroseconds(200); return; }
  float dt = (nowUs - lastUs) / 1e6f;
  lastUs = nowUs;
  if (dt > 0.05f) dt = 0.05f;
  uint32_t now = millis();

  // ---- input ----
  btnL.poll(now); btnOK.poll(now); btnR.poll(now);
  nr::Input in;
  bool both = btnL.down && btnR.down;
  in.boost = both;
  in.steer = both ? 0 : float(btnR.down) - float(btnL.down);
  in.ok = btnOK.pressed;
  // menu taps fire on release so an L+R chord never counts as a tap
  if (both) chordUsed = true;
  in.left = btnL.released && !chordUsed && btnL.lastTapLen < 400;
  in.right = btnR.released && !chordUsed && btnR.lastTapLen < 400;
  if (!btnL.down && !btnR.down) chordUsed = false;
  if (btnOK.down && !btnOK.longFired && btnOK.held(now) >= LONG_PRESS_MS) { btnOK.longFired = true; in.okLong = true; }
  if (both && btnL.held(now) > QUIT_HOLD_MS && btnR.held(now) > QUIT_HOLD_MS) { if (!quitFired) in.quit = true; quitFired = true; }
  if (!both) quitFired = false;
  // double tap: a short tap followed quickly by another press of the same side
  for (Button *b : {&btnL, &btnR}) {
    if (b->pressed) {
      Button &o = b == &btnL ? btnR : btnL;
      if (!o.down && now - b->lastTapAt < DOUBLE_TAP_MS && b->lastTapLen < 180) in.dash = b == &btnL ? -1 : 1;
      b->lastTapAt = now;
    }
  }

  while (Serial.available()) {
    char c = Serial.read();
    switch (c) {
      case 'a': serialSteer = -1; serialUntil = now + 200; serialHop = hop::LEFT; in.left = app == APP_MENU; break;
      case 'd': serialSteer = 1; serialUntil = now + 200; serialHop = hop::RIGHT; in.right = app == APP_MENU; break;
      case 's': serialHop = hop::DOWN; break;
      case 'b': serialBoost = true; serialUntil = now + 200; break;
      case 'w': case ' ': in.ok = true; serialOk = true; serialHop = hop::UP; serialOkUntil = now + 400; break;
      case 'p': in.okLong = true; if (game.state == nr::PAUSED || hopGame.state == hop::PAUSED) in.ok = true; break;
      case 'r': game.state = nr::TITLE; game.stateT = 0; game.resetWorld(); hopGame.state = hop::TITLE; hopGame.reset(); app = APP_MENU; break;  // extra games return via their own results/pause
      case 'k': if (app == APP_MENU && game.imuOK) motion.startCal(now); break;
      case 'v': if (motion.calibrated) { motion.flipSteer(); menuUi.toast("STEER FLIPPED"); } break;
      case 'Z': game.best = 0; savedBest = 0; prefs.putUInt("best", 0); Serial.println("best score cleared"); break;
      case 'i':
        if (app == APP_EXTRA) Serial.printf("%s game running, best %u, fps=%d\n", extra[extraIdx]->prefKey(), unsigned(extra[extraIdx]->best), fps);
        else if (app == APP_HOP) Serial.printf("hop state=%d row=%d coins=%d chase=%.1f fps=%d\n", hopGame.state, hopGame.row, hopGame.coins, hopGame.chaseRow, fps);
        else Serial.printf("app=%d run state=%d score=%u speed=%.0f time=%.1f fps=%d\n", app, game.state,
                           unsigned(game.score), game.speed, game.timeLeft, fps);
        break;
      default: break;
    }
  }
  if (int32_t(now - serialUntil) > 0) { serialSteer = 0; serialBoost = false; }
  if (serialSteer != 0) in.steer = serialSteer;
  in.boost = in.boost || serialBoost;

  // ---- motion + menu ----
  motion.sample();
  bool switched = false;
  if (app == APP_MENU) {
    if (motion.updateCal(now, btnOK.pressed || serialOk, in.left || in.right)) {
      in = nr::Input();             // the setup screen owns the controls
    } else {
      menuUi.update(dt);
      if (in.quit && game.imuOK) motion.startCal(now);
      else if (in.left) menuUi.move(-1);
      else if (in.right) menuUi.move(1);
      else if (menuUi.sel == menu::TILT) {
        // TILT card: tap OK toggles tilt (on release), hold OK flips steering
        if (game.imuOK && !motion.calibrated && in.ok) motion.startCal(now);
        else if (motion.calibrated && in.okLong) { motion.flipSteer(); menuUi.toast("STEER FLIPPED"); led.kick(255, 0, 255); }
        else if (motion.calibrated && btnOK.released && btnOK.lastTapLen < LONG_PRESS_MS) {
          game.tiltOn = !game.tiltOn; saveSettings(); led.kick(120, 120, 255);
        }
      }
      else if (in.ok) {
        if (menuUi.sel == menu::RUN) { app = APP_RUN; switched = true; }        // run's title sees OK and starts
        else if (menuUi.sel == menu::HOP) { app = APP_HOP; switched = true; hopGame.start(); }
        else { app = APP_EXTRA; extraIdx = menuUi.sel - menu::STACK; switched = true; extra[extraIdx]->start(); }
      }
      if (menuUi.sel != menu::TILT) bgGame = menuUi.sel;
    }
  }
  bool motionOn = game.tiltOn && motion.calibrated;

  // ---- NEON RUN ----
  if (app == APP_RUN || (app == APP_MENU && bgGame == menu::RUN)) {
    nr::Input rin = app == APP_RUN ? in : nr::Input();
    if (app == APP_RUN && motionOn) {
      if (!both) rin.steer = nr::clampf(rin.steer + motion.steer(), -1, 1);
      if (game.state == nr::PLAY && motion.flick(now)) rin.ok = true;
      if (game.state == nr::COUNTDOWN && game.stateT < 0.05f) motion.center();
    }
    game.update(dt, rin);
    if (app == APP_RUN && game.state == nr::TITLE && !switched) app = APP_MENU;
    if (game.best != savedBest) { savedBest = game.best; prefs.putUInt("best", game.best); }
    if (app == APP_RUN) led.update(game, game.events, dt, now);
  }

  // ---- NEON HOP ----
  if (app == APP_HOP || (app == APP_MENU && bgGame == menu::HOP)) {
    hop::Dir dir = hop::NONE;
    if (app == APP_HOP && !switched) {
      if (btnOK.pressed) dir = hop::UP;
      // L or R alone hops sideways after a 45 ms grace; both together hop back.
      if (btnL.pressed || btnR.pressed) {
        if (both) { dir = hop::DOWN; sidePending = 0; }
        else { sidePending = btnL.pressed ? hop::LEFT : hop::RIGHT; sideAt = now; }
      }
      if (sidePending && now - sideAt >= 45) { dir = hop::Dir(sidePending); sidePending = 0; }
      if (serialHop) dir = hop::Dir(serialHop);
      if (motionOn) {
        if (motion.flick(now)) dir = hop::UP;
        else if (motion.flickBack(now)) dir = hop::DOWN;
        float s = motion.steer();
        if (fabsf(s) < 0.25f) tiltSideArmed = true;
        if (tiltSideArmed && fabsf(s) > 0.6f) { dir = s > 0 ? hop::RIGHT : hop::LEFT; tiltSideArmed = false; }
      }
    }
    bool live = app == APP_HOP && !switched;
    hopGame.update(dt, dir, live && in.okLong, live && in.ok, live && in.quit, live && (in.left || in.right));
    if (app == APP_HOP && hopGame.state == hop::TITLE) app = APP_MENU;
    if (hopGame.best != savedHopBest) { savedHopBest = hopGame.best; prefs.putUInt("hopBest", hopGame.best); }
    if (app == APP_HOP) led.updateHop(hopGame, dt, now);
  }
  // ---- STACK / ORBIT / SKY DROP ----
  if (app == APP_EXTRA || (app == APP_MENU && bgGame >= menu::STACK)) {
    int idx = app == APP_EXTRA ? extraIdx : bgGame - menu::STACK;
    arcade::Game &eg = *extra[idx];
    arcade::Pad pad;
    if (app == APP_EXTRA && !switched) {
      pad.ok = btnOK.pressed || serialOk; pad.okLong = in.okLong; pad.okDown = btnOK.down || int32_t(serialOkUntil - now) > 0;
      pad.left = btnL.pressed; pad.right = btnR.pressed;
      pad.leftDown = btnL.down; pad.rightDown = btnR.down;   // both held is a real input (pinball traps)
      pad.menuTap = in.left || in.right; pad.quit = in.quit;
      pad.tilt = nr::clampf((motionOn ? motion.steer() : 0) + serialSteer, -1, 1);
      if (motionOn) { pad.flick = motion.flick(now); pad.flickBack = motion.flickBack(now); }
    }
    uint32_t before = eg.best;
    eg.update(dt, pad);
    if (eg.best != before) prefs.putUInt(eg.prefKey(), eg.best);
    if (app == APP_EXTRA) {
      if (eg.atTitle()) app = APP_MENU;
      led.decay(dt);
      led.kick(eg.kr, eg.kg, eg.kb); eg.kr = eg.kg = eg.kb = 0;
      led.write(now, eg.ar, eg.ag, eg.ab);
    } else { eg.kr = eg.kg = eg.kb = 0; }
  }
  if (app == APP_MENU) {
    led.decay(dt);
    float s = 0.5f + 0.5f * sinf(menuUi.clock * 2);
    led.write(now, 40 * s, menuUi.sel == menu::HOP ? 60 * s : 0, 70 * s);
  }

  // ---- render + present ----
  uint32_t t0 = micros();
  if (app == APP_RUN) renderer.draw(canvas, game);
  else if (app == APP_HOP) hopRenderer.draw(canvas, hopGame);
  else if (app == APP_EXTRA) extra[extraIdx]->draw(canvas);
  else if (game.calibText) renderer.draw(canvas, game);          // motion setup screen
  else {
    if (bgGame == menu::HOP) hopRenderer.draw(canvas, hopGame);
    else if (bgGame >= menu::STACK) extra[bgGame - menu::STACK]->draw(canvas);
    else renderer.draw(canvas, game);
    char bestStr[24];
    switch (menuUi.sel) {
      case menu::RUN: snprintf(bestStr, sizeof bestStr, "BEST %06u", unsigned(game.best)); break;
      case menu::HOP: snprintf(bestStr, sizeof bestStr, "BEST %u", unsigned(hopGame.best)); break;
      case menu::ORBIT: snprintf(bestStr, sizeof bestStr, "BEST %u.%02us", unsigned(orbitGame.best / 100), unsigned(orbitGame.best % 100)); break;
      default: snprintf(bestStr, sizeof bestStr, "BEST %u", unsigned(menuUi.sel < menu::TILT ? extra[menuUi.sel - menu::STACK]->best : 0)); break;
    }
    menuUi.draw(canvas, bestStr, game.tiltOn, game.imuOK, motion.calibrated);
  }
  uint32_t t1 = micros();
  pushFrame();
  uint32_t t2 = micros();
  renderUs += t1 - t0; pushUs += t2 - t1;
  ++frames; ++fpsFrames;
  if (now - fpsAt >= 1000) { fps = fpsFrames; fpsFrames = 0; fpsAt = now; }
  if (now - statAt >= 5000) {
    uint32_t n = frames;
    Serial.printf("[stats] fps=%d render=%.1fms push=%.1fms app=%s heap=%u\n", fps,
                  n ? renderUs / 1000.0f / n : 0, n ? pushUs / 1000.0f / n : 0,
                  app == APP_MENU ? "menu" : (app == APP_RUN ? "run" : (app == APP_HOP ? "hop" : extra[extraIdx]->prefKey())), unsigned(ESP.getFreeHeap()));
    renderUs = pushUs = 0; frames = 0; statAt = now;
  }
}
