#include "ui.h"
#include "nav_map.h"
#include "route_view.h"

#include <U8g2lib.h>
#include <Wire.h>
#include <math.h>
#include <stdio.h>

#include "config.h"

#include <Preferences.h>
#include <driver/gpio.h>

// Force the ESP32's internal pull-ups on the I2C pins (weak, ~45k). Needed when the OLED module has none.
static void forceI2cPullups() {
  gpio_set_pull_mode((gpio_num_t)OLED_SDA_PIN, GPIO_PULLUP_ONLY);
  gpio_set_pull_mode((gpio_num_t)OLED_SCL_PIN, GPIO_PULLUP_ONLY);
}

// Cheap "0.96 inch SSD1306" modules are often SH1106 or clones with a different init sequence, which
// shows up as a blank or garbled screen. So the driver is chosen at run time (long-press BOOT cycles
// through them and the choice is remembered). The three driver objects exist side by side; constructing
// them does not touch the hardware.
enum DriverKind : uint8_t { DRV_SSD1306 = 0, DRV_SH1106 = 1, DRV_SSD1306_ALT0 = 2, DRV_COUNT = 3 };
static const char *const DRIVER_NAMES[DRV_COUNT] = {"SSD1306", "SH1106", "SSD1306 alt"};

static U8G2_SSD1306_128X64_NONAME_F_HW_I2C g_ssd1306(U8G2_R0, U8X8_PIN_NONE, OLED_SCL_PIN, OLED_SDA_PIN);
static U8G2_SH1106_128X64_NONAME_F_HW_I2C g_sh1106(U8G2_R0, U8X8_PIN_NONE, OLED_SCL_PIN, OLED_SDA_PIN);
static U8G2_SSD1306_128X64_ALT0_F_HW_I2C g_ssd1306Alt(U8G2_R0, U8X8_PIN_NONE, OLED_SCL_PIN, OLED_SDA_PIN);

static U8G2 *g_d = &g_ssd1306;
static DriverKind g_kind = DRV_SSD1306;
static uint8_t g_addr = OLED_I2C_ADDR;
static bool g_oledFound = false;   // did the I2C scan hear an OLED at 0x3C/0x3D?

// All drawing code below says `u8g2`; it always means the currently selected driver.
#define u8g2 (*g_d)

#ifdef OLED_SH1106
static const DriverKind DEFAULT_DRIVER = DRV_SH1106;
#else
static const DriverKind DEFAULT_DRIVER = DRV_SSD1306;
#endif

static DriverKind loadDriverKind() {
  DriverKind kind = DEFAULT_DRIVER;
  Preferences prefs;
  if (prefs.begin("motonav", true)) {
    uint8_t v = prefs.getUChar("drv", 255);
    if (v < DRV_COUNT) kind = (DriverKind)v;
    prefs.end();
  }
  return kind;
}

static void saveDriverKind(DriverKind kind) {
  Preferences prefs;
  if (prefs.begin("motonav", false)) {
    prefs.putUChar("drv", (uint8_t)kind);
    prefs.end();
  }
}

// Layout (128x64): arrow area x 0..47, y 0..47 | text column x 52..127 | status bar y 50..63
static const int ARROW_W = 48;
static const int COL_X = 52;
static const int COL_W = 76;
static const int BAR_Y = 49;

// ---------------------------------------------------------------------------
// Formatting helpers
// ---------------------------------------------------------------------------
static void fmtDistance(char *out, size_t n, uint32_t m) {
  if (m < 100)        snprintf(out, n, "%u m", (unsigned)((m + 2) / 5 * 5));
  else if (m < 1000)  snprintf(out, n, "%u m", (unsigned)((m + 5) / 10 * 10));
  else if (m < 10000) snprintf(out, n, "%.1f km", m / 1000.0f);
  else                snprintf(out, n, "%u km", (unsigned)((m + 500) / 1000));
}

static void fmtRemaining(char *out, size_t n, uint32_t m) {
  if (m < 1000)       snprintf(out, n, "%um", (unsigned)m);
  else if (m < 100000) snprintf(out, n, "%.1fkm", m / 1000.0f);
  else                snprintf(out, n, "%ukm", (unsigned)((m + 500) / 1000));
}

static void fmtEta(char *out, size_t n, uint16_t min) {
  if (min >= 60) snprintf(out, n, "%uh%02u", (unsigned)(min / 60), (unsigned)(min % 60));
  else           snprintf(out, n, "%umin", (unsigned)min);
}

// ---------------------------------------------------------------------------
// Drawing helpers
// ---------------------------------------------------------------------------
static void thickLine(int x0, int y0, int x1, int y1) {
  u8g2.drawLine(x0, y0, x1, y1);
  u8g2.drawLine(x0 + 1, y0, x1 + 1, y1);
  u8g2.drawLine(x0, y0 + 1, x1, y1 + 1);
  u8g2.drawLine(x0 + 1, y0 + 1, x1 + 1, y1 + 1);
}

// Arrow head with its tip at (tx, ty), pointing along heading `deg` (0 = up, clockwise).
static void arrowHead(float tx, float ty, float deg) {
  float a = deg * (float)M_PI / 180.0f;
  float dx = sinf(a), dy = -cosf(a);       // direction of travel
  float px = cosf(a), py = sinf(a);        // perpendicular
  float bx = tx - dx * 10, by = ty - dy * 10;
  u8g2.drawTriangle((int)lroundf(tx), (int)lroundf(ty),
                    (int)lroundf(bx + px * 7), (int)lroundf(by + py * 7),
                    (int)lroundf(bx - px * 7), (int)lroundf(by - py * 7));
}

// Classic turn arrow: up the road, then bend by `deg` (negative = left, positive = right).
static void drawTurnArrow(float deg) {
  const float cx = 24, bendY = 30, len = 17;
  float a = deg * (float)M_PI / 180.0f;
  float tx = cx + sinf(a) * len, ty = bendY - cosf(a) * len;
  float shortenX = sinf(a) * 6, shortenY = -cosf(a) * 6;
  thickLine((int)cx, 46, (int)cx, (int)bendY);
  thickLine((int)cx, (int)bendY, (int)lroundf(tx - shortenX), (int)lroundf(ty - shortenY));
  arrowHead(tx, ty, deg);
}

static void drawUTurn(bool right) {
  auto mx = [&](int x) { return right ? x : ARROW_W - x; };
  thickLine(mx(32), 46, mx(32), 16);
  thickLine(mx(32), 16, mx(16), 16);
  thickLine(mx(16), 16, mx(16), 30);
  arrowHead((float)mx(16), 40.0f, 180.0f);
}

static void drawRoundabout(uint8_t exitNo) {
  u8g2.drawCircle(24, 26, 11);
  u8g2.drawCircle(24, 26, 10);
  thickLine(24, 46, 24, 37);
  thickLine(24, 15, 24, 8);
  arrowHead(24, 2, 0);
  if (exitNo > 0) {
    char b[4];
    snprintf(b, sizeof(b), "%u", exitNo);
    u8g2.setFont(u8g2_font_helvB12_tf);
    u8g2.drawStr(24 - u8g2.getStrWidth(b) / 2, 32, b);
  }
}

static void drawFlag(bool mirror) {
  auto mx = [&](int x) { return mirror ? ARROW_W - x : x; };
  thickLine(mx(14), 6, mx(14), 44);
  u8g2.drawTriangle(mx(16), 6, mx(38), 15, mx(16), 24);
}

static void drawManeuver(uint8_t m, uint8_t exitNo) {
  switch (m) {
    case MN_MAN_STRAIGHT:     drawTurnArrow(0); break;
    case MN_MAN_DEPART:       drawTurnArrow(0); break;
    case MN_MAN_SLIGHT_LEFT:  drawTurnArrow(-35); break;
    case MN_MAN_LEFT:         drawTurnArrow(-90); break;
    case MN_MAN_SHARP_LEFT:   drawTurnArrow(-135); break;
    case MN_MAN_SLIGHT_RIGHT: drawTurnArrow(35); break;
    case MN_MAN_RIGHT:        drawTurnArrow(90); break;
    case MN_MAN_SHARP_RIGHT:  drawTurnArrow(135); break;
    case MN_MAN_KEEP_LEFT:    drawTurnArrow(-20); break;
    case MN_MAN_KEEP_RIGHT:   drawTurnArrow(20); break;
    case MN_MAN_RAMP_LEFT:    drawTurnArrow(-35); break;
    case MN_MAN_RAMP_RIGHT:   drawTurnArrow(35); break;
    case MN_MAN_MERGE:        drawTurnArrow(20); break;
    case MN_MAN_UTURN_LEFT:   drawUTurn(false); break;
    case MN_MAN_UTURN_RIGHT:  drawUTurn(true); break;
    case MN_MAN_ROUNDABOUT:   drawRoundabout(exitNo); break;
    case MN_MAN_ARRIVE:
    case MN_MAN_ARRIVE_RIGHT: drawFlag(false); break;
    case MN_MAN_ARRIVE_LEFT:  drawFlag(true); break;
    case MN_MAN_FERRY:
      u8g2.setFont(u8g2_font_helvB10_tf);
      u8g2.drawStr(2, 30, "FERRY");
      break;
    default:
      thickLine(10, 26, 38, 26);   // no maneuver info yet
      break;
  }
}

// Street name that scrolls horizontally when it does not fit in the column.
static void drawStreet(const char *s, int x, int baseline, int w) {
  u8g2.setFont(u8g2_font_5x8_tf);
  int tw = u8g2.getStrWidth(s);
  u8g2.setClipWindow(x, baseline - 9, x + w, baseline + 2);
  if (tw <= w) {
    u8g2.drawStr(x, baseline, s);
  } else {
    int span = tw + 24;
    int off = (millis() / 55) % span;
    u8g2.drawStr(x - off, baseline, s);
    u8g2.drawStr(x - off + span, baseline, s);
  }
  u8g2.setMaxClipWindow();
}

static void drawCentered(const char *s, int baseline, const uint8_t *font) {
  u8g2.setFont(font);
  u8g2.drawStr((128 - u8g2.getStrWidth(s)) / 2, baseline, s);
}

static void drawStatusBar(const MotoNavCore &c) {
  char sp[12], eta[10], rem[12];
  snprintf(sp, sizeof(sp), "%ukm/h", (unsigned)((c.speed_kmh_x10 + 5) / 10));
  fmtEta(eta, sizeof(eta), c.eta_minutes);
  fmtRemaining(rem, sizeof(rem), c.remaining_dist_m);

  u8g2.drawHLine(0, BAR_Y, 128);
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 61, sp);
  u8g2.drawStr((128 - u8g2.getStrWidth(eta)) / 2, 61, eta);
  u8g2.drawStr(128 - u8g2.getStrWidth(rem), 61, rem);
}

// ---------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------
static void screenWaiting(bool lost) {
  drawCentered("MotoNav", 24, u8g2_font_helvB14_tf);
  drawCentered(lost ? "Phone lost" : "Waiting for phone", 42, u8g2_font_6x10_tf);
  // little animated dots so you can see the firmware is alive
  int n = (millis() / 400) % 4;
  char dots[5] = "    ";
  for (int i = 0; i < n; i++) dots[i] = '.';
  drawCentered(dots, 58, u8g2_font_6x10_tf);
}

static void screenConnected() {
  drawCentered("Connected", 26, u8g2_font_helvB12_tf);
  drawCentered("Start navigation", 44, u8g2_font_6x10_tf);
  drawCentered("on your phone", 56, u8g2_font_6x10_tf);
}

static void screenNav(const NavSnapshot &s, uint32_t dist) {
  const MotoNavCore &c = s.core;
  drawManeuver(c.maneuver, c.roundabout_exit);

  char d[16];
  fmtDistance(d, sizeof(d), dist);
  u8g2.setFont(u8g2_font_logisoso16_tf);
  u8g2.drawStr(COL_X, 22, d);

  drawStreet(s.street, COL_X, 38, COL_W);
  drawStatusBar(c);
}

// Short word for the next maneuver (the map screen has no room for the big arrow). At most 9 characters.
static const char *maneuverLabel(uint8_t m, uint8_t exitNo, char *buf, size_t n) {
  switch (m) {
    case MN_MAN_STRAIGHT:
    case MN_MAN_DEPART:       return "STRAIGHT";
    case MN_MAN_SLIGHT_LEFT:  return "SLIGHT L";
    case MN_MAN_LEFT:         return "LEFT";
    case MN_MAN_SHARP_LEFT:   return "SHARP L";
    case MN_MAN_SLIGHT_RIGHT: return "SLIGHT R";
    case MN_MAN_RIGHT:        return "RIGHT";
    case MN_MAN_SHARP_RIGHT:  return "SHARP R";
    case MN_MAN_KEEP_LEFT:    return "KEEP LEFT";
    case MN_MAN_KEEP_RIGHT:   return "KEEP RGHT";
    case MN_MAN_RAMP_LEFT:    return "RAMP L";
    case MN_MAN_RAMP_RIGHT:   return "RAMP R";
    case MN_MAN_MERGE:        return "MERGE";
    case MN_MAN_UTURN_LEFT:
    case MN_MAN_UTURN_RIGHT:  return "U-TURN";
    case MN_MAN_ROUNDABOUT:
      if (exitNo > 0) { snprintf(buf, n, "ROUND %u", (unsigned)exitNo); return buf; }
      return "ROUNDABT";
    case MN_MAN_ARRIVE:
    case MN_MAN_ARRIVE_LEFT:
    case MN_MAN_ARRIVE_RIGHT: return "ARRIVE";
    case MN_MAN_FERRY:        return "FERRY";
    default:                  return "";
  }
}

// Map screen: heading-up route line on the left (64x48), distance and street on the right.
static const int MAP_W = 64, MAP_H = 48;
static const int MAP_COL_X = 68, MAP_COL_W = 59;

static void screenMap(const NavSnapshot &s, uint32_t dist, const motonav::RouteView &v) {
  // route line, drawn 2 px wide
  for (uint16_t i = 0; i < v.nSegs; i++) {
    const motonav::ViewSeg &g = v.segs[i];
    u8g2.drawLine(g.x0, g.y0, g.x1, g.y1);
    u8g2.drawLine(g.x0 + 1, g.y0, g.x1 + 1, g.y1);
  }
  if (v.hasMarker) u8g2.drawCircle(v.mx, v.my, 3);               // where the turn is
  // the rider: a small filled arrow pointing up
  u8g2.drawTriangle(v.meX, v.meY - 5, v.meX - 4, v.meY + 4, v.meX + 4, v.meY + 4);
  u8g2.drawFrame(0, 0, MAP_W, MAP_H);

  char d[16];
  fmtDistance(d, sizeof(d), dist);
  u8g2.setFont(u8g2_font_helvB12_tf);
  u8g2.drawStr(MAP_COL_X, 18, d);

  char lab[12];
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(MAP_COL_X, 31, maneuverLabel(s.core.maneuver, s.core.roundabout_exit, lab, sizeof(lab)));

  drawStreet(s.street, MAP_COL_X, 44, MAP_COL_W);
  drawStatusBar(s.core);
}

static void screenMessage(const NavSnapshot &s, const char *title, const char *sub) {
  drawCentered(title, 24, u8g2_font_helvB12_tf);
  drawCentered(sub, 40, u8g2_font_6x10_tf);
  drawStatusBar(s.core);
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------
// Scans the I2C bus, lists every device it hears and returns the OLED address (0x3C or 0x3D), or 0.
// OLED modules pull SDA and SCL up to their supply. With the ESP32's weak internal pull-DOWN enabled,
// a pin that still reads HIGH is really connected to a powered display; a pin that reads LOW is not.
static bool g_sdaHigh = false, g_sclHigh = false;   // boot-time wire check results (shown in the status line)
static char g_huntMsg[96] = "not run";

static void probePin(const char *name, int pin) {
  pinMode(pin, INPUT_PULLDOWN);
  delay(10);
  bool high = digitalRead(pin);
  pinMode(pin, INPUT);   // drop the weak pull-down again, or it fights the I2C pull-ups later
  if (pin == OLED_SDA_PIN) g_sdaHigh = high;
  if (pin == OLED_SCL_PIN) g_sclHigh = high;
  if (high) {
    Serial.printf("[oled] %s GPIO%d: HIGH -> pulled up by the display, this wire looks connected and powered\n", name, pin);
  } else {
    Serial.printf("[oled] %s GPIO%d: LOW -> nothing pulls it up: the wire is not on the display's %s pin, is broken, "
                  "or the display has no power (VCC/GND)\n", name, pin, name);
  }
}

// Tries every pair of common free GPIOs as SDA/SCL and reports where a display answers.
static void huntForDisplay() {
#if CONFIG_IDF_TARGET_ESP32S3
  // ESP32-S3: GPIO26-32 are the in-package flash/PSRAM and 19/20 are USB: never touch them.
  static const uint8_t pins[] = {4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 21};
#else
  static const uint8_t pins[] = {4, 5, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33};
#endif
  Serial.println("[oled] searching other pin pairs for the display (this shows where it is really wired)...");
  bool any = false;
  for (uint8_t sda : pins) {
    for (uint8_t scl : pins) {
      if (sda == scl) continue;
      Wire.end();
      if (!Wire.begin(sda, scl, OLED_I2C_HZ)) continue;
      Wire.setTimeOut(5);   // keep the search quick when nothing answers
      for (uint8_t addr : {(uint8_t)0x3C, (uint8_t)0x3D}) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
          Serial.printf("[oled] FOUND a display at 0x%02X with SDA=GPIO%d and SCL=GPIO%d\n", addr, sda, scl);
          snprintf(g_huntMsg, sizeof(g_huntMsg), "FOUND at 0x%02X with SDA=GPIO%d SCL=GPIO%d", addr, sda, scl);
          any = true;
        }
      }
    }
  }
  Wire.end();
  if (!any) strcpy(g_huntMsg, "nothing answered on any common pin pair");
  if (!any) {
    Serial.println("[oled] no display answered on any common pin pair -> check VCC/GND, replace the jumper wires, "
                   "or the display module may be faulty");
  }
}

static char g_pullMap[120] = "not run";
static char g_scanMsg[80] = "not run";

// Finds which GPIOs are pulled HIGH against the weak internal pull-down. An OLED module pulls exactly its SDA
// and SCL up to VCC, so this shows where those two wires really are. No pin hears a pull-up => the OLED has no
// power (VCC/GND) or its signal wires are not in any of these pins.
static void buildPullMap() {
#if CONFIG_IDF_TARGET_ESP32S3
  static const uint8_t pins[] = {1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 21, 38, 39, 40, 41, 42, 47, 48};
#else
  static const uint8_t pins[] = {4, 5, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33};
#endif
  g_pullMap[0] = 0;
  int n = 0;
  for (uint8_t pin : pins) {
    pinMode(pin, INPUT_PULLDOWN);
    delay(2);
    if (digitalRead(pin)) {
      n++;
      size_t len = strlen(g_pullMap);
      if (len < sizeof(g_pullMap) - 6) snprintf(g_pullMap + len, sizeof(g_pullMap) - len, "%u ", pin);
    }
    pinMode(pin, INPUT);
  }
  if (n == 0) strcpy(g_pullMap, "NONE (no pin hears a pull-up)");
}

static uint8_t detectOledAddress() {
  buildPullMap();
  probePin("SDA", OLED_SDA_PIN);
  probePin("SCL", OLED_SCL_PIN);
  Wire.end();   // start from a clean I2C driver (same sequence the pin search uses)
  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN, OLED_I2C_HZ);
  Wire.setTimeOut(50);
  forceI2cPullups();
  Serial.printf("[oled] scanning I2C bus (SDA=GPIO%d, SCL=GPIO%d)...\n", OLED_SDA_PIN, OLED_SCL_PIN);
  uint8_t found = 0;
  int count = 0;
  g_scanMsg[0] = 0;
  for (uint8_t addr = 0x08; addr < 0x78; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      count++;
      { size_t l = strlen(g_scanMsg); if (l < sizeof(g_scanMsg) - 8) snprintf(g_scanMsg + l, sizeof(g_scanMsg) - l, "0x%02X ", addr); }
      Serial.printf("[oled] I2C device found at 0x%02X\n", addr);
      if (!found && (addr == 0x3C || addr == 0x3D)) found = addr;
    }
  }
  if (count == 0) strcpy(g_scanMsg, "no device answered");
  if (count == 0) {
    Serial.println("[oled] NO I2C DEVICE FOUND -> check wiring: VCC=3V3, GND=GND, SDA=GPIO21, SCL=GPIO22 "
                   "(and that the wires are firmly in the pins)");
    huntForDisplay();
  } else if (!found) {
    Serial.println("[oled] devices found, but none at 0x3C/0x3D -> is this really an SSD1306 OLED?");
    huntForDisplay();
  }
  return found;
}

static void startDriver(DriverKind kind) {
  g_kind = kind;
  g_d = (kind == DRV_SH1106) ? (U8G2 *)&g_sh1106 : (kind == DRV_SSD1306_ALT0) ? (U8G2 *)&g_ssd1306Alt : (U8G2 *)&g_ssd1306;
  u8g2.setI2CAddress(g_addr << 1);
  u8g2.begin();
  u8g2.setBusClock(OLED_I2C_HZ);
  forceI2cPullups();
  u8g2.setContrast(255);
  Serial.printf("[oled] driver: %s, I2C %u Hz, address 0x%02X\n", DRIVER_NAMES[kind], (unsigned)OLED_I2C_HZ, g_addr);

  // Self-test: first every pixel on (proves the display shows anything at all), then a frame with text.
  u8g2.clearBuffer();
  u8g2.drawBox(0, 0, 128, 64);
  u8g2.sendBuffer();
  delay(500);
  u8g2.clearBuffer();
  u8g2.drawFrame(0, 0, 128, 64);
  drawCentered("MotoNav", 30, u8g2_font_helvB14_tf);
  drawCentered(DRIVER_NAMES[kind], 50, u8g2_font_6x10_tf);
  u8g2.sendBuffer();
  delay(800);
}

void uiInit() {
  uint8_t addr = detectOledAddress();
  if (addr) g_addr = addr;   // otherwise keep the configured address
  g_oledFound = addr != 0;
  Serial.printf("[oled] using address 0x%02X\n", g_addr);
  startDriver(loadDriverKind());
  Serial.println("[oled] If the screen is blank or garbled: HOLD the BOOT button for 2 seconds and release "
                 "to try the next display driver (remembered after reboot).");
}

void uiNextDriver() {
  DriverKind next = (DriverKind)((g_kind + 1) % DRV_COUNT);
  saveDriverKind(next);
  Serial.printf("[oled] switching display driver: %s -> %s\n", DRIVER_NAMES[g_kind], DRIVER_NAMES[next]);
  startDriver(next);
}

void uiRender(const NavSnapshot &s) {
  uint32_t now = millis();
  u8g2.clearBuffer();

  bool haveData = s.coreRxMs != 0;
  bool stale = haveData && !s.demo && (now - s.coreRxMs > NAV_STALE_MS);

  if (s.demo) {
    screenNav(s, s.core.dist_to_maneuver_m);
  } else if (!s.connected) {
    screenWaiting(haveData);                 // had data before => we lost the phone
  } else if (!haveData) {
    screenConnected();
  } else if (stale) {
    screenWaiting(true);
  } else {
    switch (s.core.mode) {
      case MN_MODE_NAV: {
        // Count the distance down between 1 Hz packets so the number moves smoothly.
        uint32_t dt = now - s.coreRxMs;
        if (dt > NAV_INTERP_MAX_MS) dt = NAV_INTERP_MAX_MS;
        float mps = (s.core.speed_kmh_x10 / 10.0f) / 3.6f;
        float d = (float)s.core.dist_to_maneuver_m - mps * (dt / 1000.0f);
        if (d < 0) d = 0;

        // OLED_MAP_MODE 2: always the map. Mode 1: map while the turn is far, big arrow when it is close (40 m gap).
        static bool showMap = false;
        if (OLED_MAP_MODE == 2) showMap = true;
        else if (d <= OLED_MAP_SWITCH_M) showMap = false;
        else if (d >= OLED_MAP_SWITCH_M + 40) showMap = true;

        static motonav::RouteView view;
        bool haveView = false;
        if (OLED_MAP_MODE != 0 && showMap) {
          static NavMapSnapshot snap;
          static uint32_t snapAt = 0;
          if (now - snapAt >= 200) {            // copying the snapshot takes a lock: a few times a second is plenty
            snapAt = now;
            navMapGet(&snap);
          }
          if (snap.hasRoute && snap.hasPos && snap.pos.route_id == snap.route.routeId &&
              now - snap.posRxMs <= OLED_MAP_POS_MAX_AGE_MS) {
            float range = d * 1.5f;
            if (range < 150.0f) range = 150.0f;
            if (range > 700.0f) range = 700.0f;
            haveView = motonav::buildRouteView(snap.route, snap.pos.lat_e6, snap.pos.lon_e6, d, range,
                                               MAP_W, MAP_H, &view);
          }
        }
        if (haveView) screenMap(s, (uint32_t)d, view);
        else          screenNav(s, (uint32_t)d);
        break;
      }
      case MN_MODE_REROUTING: screenMessage(s, "Rerouting", "please wait..."); break;
      case MN_MODE_OFF_ROUTE: screenMessage(s, "Off route", "recalculating"); break;
      case MN_MODE_ARRIVED:   screenMessage(s, "Arrived", "you are here"); break;
      default:                screenConnected(); break;
    }
  }

  u8g2.sendBuffer();
}

// Repeated from loop(): with native USB the serial monitor often connects after the boot messages are gone.
// Also re-scans the bus live, so wiring fixes can be checked without re-flashing.
void uiReportStatus() {
  uint8_t live = 0;
  for (uint8_t a : {(uint8_t)0x3C, (uint8_t)0x3D}) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) live = a;
  }
  Serial.printf("[oled] boot scan answered: %s | pins that hear a pull-up: %s\n", g_scanMsg, g_pullMap);
  Serial.printf("[oled] SDA GPIO%d %s | SCL GPIO%d %s (boot check) | pin search: %s | LIVE scan: %s | driver %s\n",
                OLED_SDA_PIN, g_sdaHigh ? "pulled-up" : "NOT pulled-up",
                OLED_SCL_PIN, g_sclHigh ? "pulled-up" : "NOT pulled-up",
                g_huntMsg,
                live ? "display answers" : "no answer",
                DRIVER_NAMES[g_kind]);
  if (live && !g_oledFound) {
    g_oledFound = true;
    g_addr = live;
    Serial.printf("[oled] display appeared at 0x%02X -> tap RST to start it\n", live);
  }
}
