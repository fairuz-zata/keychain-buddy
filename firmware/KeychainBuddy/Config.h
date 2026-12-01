#pragma once
#include <Arduino.h>

constexpr int PIN_SDA = 6;
constexpr int PIN_SCL = 5;
constexpr int PIN_TOUCH = 10;
constexpr int PIN_BUZZER = 4;

constexpr int SCREEN_W = 128;
constexpr int SCREEN_H = 64;
constexpr uint8_t OLED_ADDR = 0x3C;
constexpr uint8_t MPU_ADDR = 0x68;
constexpr bool FLIP_DISPLAY = true;

constexpr unsigned long HOLD_MS = 800;
constexpr unsigned long MULTI_MS = 350;
constexpr unsigned long DEBOUNCE_MS = 30;

constexpr unsigned long MOTION_MS = 50;
constexpr float TILT_DEG = 30.0f;
constexpr float SHAKE_G = 1.5f;
constexpr float FREEFALL_G = 0.3f;
constexpr float FACEDOWN_G = 0.8f;
constexpr unsigned long FACEDOWN_MS = 1000;
constexpr int TILT_X_SIGN = 1;
constexpr int TILT_Y_SIGN = 1;
constexpr int Z_SIGN = 1;

constexpr double WX_LAT = -7.9666;
constexpr double WX_LON = 112.6326;
constexpr unsigned long NET_TIMEOUT_MS = 15000;
constexpr int PORTAL_TIMEOUT_S = 180;
const char PORTAL_SSID[] = "KeychainBuddy";
const char NTP_TZ[] = "WIB-7";

constexpr int G_NONE = 0;
constexpr int G_HOLD = -1;

enum AppState { S_IDLE, S_MENU, S_MODE, S_PORTAL };
enum AppMode { M_CLOCK, M_TIMER, M_STOPWATCH, M_WEATHER, M_DINO, MODE_COUNT };
enum NetState { NET_OFF, NET_CONNECTING, NET_UP, NET_FAIL };
enum Reaction { R_TAP, R_MULTI, R_HOLD, R_SHAKE, R_FALL };

struct Motion {
  float ax, ay, az, mag;
  int tiltX, tiltY;
  bool shake, freefall, faceDown;
};

struct Cactus {
  float x;
  int w, h;
};

struct Note {
  uint16_t f;
  uint16_t ms;
};

void playMelody(const Note* m, int n);
template <size_t LEN>
void play(const Note (&m)[LEN]) { playMelody(m, (int)LEN); }

static const Note MEL_BOOT[] = {{660, 80}, {880, 80}, {1320, 120}};
static const Note MEL_BEEP[] = {{1500, 40}};
static const Note MEL_OK[] = {{1000, 50}, {1500, 70}};
static const Note MEL_TAP[] = {{1800, 40}, {2200, 60}};
static const Note MEL_CONFUSED[] = {{900, 80}, {700, 80}, {900, 80}};
static const Note MEL_PURR[] = {{300, 60}, {0, 40}, {300, 60}, {0, 40}, {300, 60}};
static const Note MEL_ALARM[] = {{2500, 70}, {0, 40}, {2500, 70}, {0, 40}, {2500, 70}};
static const Note MEL_FALL[] = {{1800, 60}, {1400, 60}, {1000, 60}, {600, 80}};
static const Note MEL_DONE[] = {{1500, 150}, {0, 80}, {1500, 150}, {0, 80}, {2000, 300}};
static const Note MEL_JUMP[] = {{1200, 30}};
static const Note MEL_DEAD[] = {{600, 100}, {400, 100}, {250, 200}};
static const Note MEL_WAKE[] = {{800, 60}, {1200, 60}};
