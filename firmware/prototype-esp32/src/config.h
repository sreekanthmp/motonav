#pragma once

// ---- Wiring ----------------------------------------------------------------
// ESP32 DevKit V1 (default): OLED VCC -> 3V3, GND -> GND, SDA -> GPIO21, SCL -> GPIO22
// ESP32-S3 Super Mini (env esp32s3_supermini): SDA -> GPIO12, SCL -> GPIO13 (edge pins beside 3V3 and GND)
// Overridable from platformio.ini with -DOLED_SDA_PIN=... -DOLED_SCL_PIN=...
#ifndef OLED_SDA_PIN
#define OLED_SDA_PIN   21
#endif
#ifndef OLED_SCL_PIN
#define OLED_SCL_PIN   22
#endif
// Most 0.96" SSD1306 modules are 0x3C. If the screen stays blank, try 0x3D.
#define OLED_I2C_ADDR  0x3C

// I2C speed for the display. 100 kHz is the safe value for jumper wires and weak pull-ups.
// Raise to 400000 later for smoother redraws once everything works.
#ifndef OLED_I2C_HZ
#define OLED_I2C_HZ    100000
#endif

// BOOT button on the DevKit (GPIO0, active low). A LONG press (>= LONG_PRESS_MS) cycles the display driver.
//  - not connected to a phone: cycles the built-in demo screens
//  - connected: sends a button event to the phone
#define BUTTON_PIN     0

// ---- Behaviour --------------------------------------------------------------
#define UI_FRAME_MS        66      // ~15 fps
#define LONG_PRESS_MS      1500    // hold BOOT this long (then release) to switch the display driver
#define NAV_STALE_MS       5000    // no NavCore for this long => "Phone lost"
#define NAV_INTERP_MAX_MS  3000    // never extrapolate distance longer than this

// ---- Route line on the OLED ----
// Far from the next turn the screen shows a heading-up map of the route ahead; closer than OLED_MAP_SWITCH_M
// it switches to the big turn arrow. It switches back to the map above OLED_MAP_SWITCH_M + 40 m.
// Set OLED_MAP_SWITCH_M to 0 to turn the map off, or to 100000 to always show the map.
#ifndef OLED_MAP_SWITCH_M
#define OLED_MAP_SWITCH_M     150
#endif
#define OLED_MAP_POS_MAX_AGE_MS  4000   // no map if the phone's position update is older than this
