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
// OLED_MAP_MODE: 0 = never show the map (big turn arrow only)
//                1 = auto: map while the next turn is farther than OLED_MAP_SWITCH_M, big arrow when it is closer
//                2 = always show the map, with the turn named in words (default)
// Without map data from the phone (or with a stale position) the big arrow is shown in every mode.
#ifndef OLED_MAP_MODE
#define OLED_MAP_MODE         2
#endif
#ifndef OLED_MAP_SWITCH_M
#define OLED_MAP_SWITCH_M     150       // mode 1 only; switches back to the map 40 m above this
#endif
#define OLED_MAP_POS_MAX_AGE_MS  4000   // no map if the phone's position update is older than this
