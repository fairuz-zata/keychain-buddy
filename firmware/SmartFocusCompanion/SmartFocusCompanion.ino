#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <esp_task_wdt.h>
#include <esp_sleep.h>
#include <esp_timer.h>
#include <esp_sntp.h>
#include <esp_system.h>
#include <driver/gpio.h>
#include <time.h>
#include <math.h>
#include <FluxGarage_RoboEyes.h>

// PEMETAAN PIN ESP32-C3 SUPER MINI
#define I2C_SCL 5
#define I2C_SDA 6
#define MPU_INT_PIN 3
#define TOUCH_PIN 10
#define BUZZER_PIN 4
#define VBUS_PIN 1

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define MPU_ADDR 0x68
#define GROUND_Y 54
#define LOGF(...) do { if (Serial) Serial.printf(__VA_ARGS__); } while (0)

const bool DEMO_MODE = false;
// true = pantau tegangan USB lewat pembagi tegangan di GPIO1 (3 resistor 10k: 2 seri di atas, 1 di bawah)
const bool VBUS_MON_ENABLED = false;

// true = buzzer pasif (tone), false = buzzer aktif (HIGH/LOW)
const bool BUZZER_PASSIVE = true;
// hanya berlaku jika BUZZER_PASSIVE = false: true = bunyi saat LOW
const bool BUZZER_ACTIVE_LOW = true;

const char* CITY_NAME = "Malang";
const char* WEATHER_LAT = "-7.97";
const char* WEATHER_LON = "112.63";
const unsigned long WEATHER_CACHE_MS = 600000UL;

const float VBUS_DIV = 3.0f;
const float VBUS_CAL = 1.0f;
const float VBUS_LOW_V = 4.50f;
const float VBUS_WIFI_MIN_V = 4.30f;

const int TILT_X_SIGN = 1;
const int TILT_Y_SIGN = 1;
const float SHAKE_THRESH = 0.70f;
const int SHAKE_HITS_NEEDED = 4;
const unsigned long SHAKE_WINDOW_MS = 800;
const float FREEFALL_THRESH = 0.25f;
const int FREEFALL_SAMPLES = 3;
const float TILT_THRESH = 0.35f;
const unsigned long TILT_UPDATE_MS = 120;
const float LIFT_THRESH = 0.30f;
const unsigned long LIFT_MS = 150;
const unsigned long LIFT_COOLDOWN_MS = 3000;

// Profil sensor sentuh
// 0 = normal
// 1 = peka (sentuhan lemah atau berkedip sering tidak terbaca)
// 2 = tahan noise (sering terpicu sendiri atau double tap hantu)
#define TOUCH_PROFILE 0
// 1 = cetak setiap perubahan level pin sentuh ke Serial Monitor (untuk diagnosis)
#define TOUCH_DEBUG 0
#if TOUCH_PROFILE == 1
const unsigned long PRESS_STABLE_MS = 20;
const unsigned long RELEASE_STABLE_MS = 70;
const unsigned long MIN_TAP_MS = 30;
const unsigned long TAP_TIMEOUT = 300;
const unsigned long GAP_BRIDGE_MS = 15;
#elif TOUCH_PROFILE == 2
const unsigned long PRESS_STABLE_MS = 60;
const unsigned long RELEASE_STABLE_MS = 100;
const unsigned long MIN_TAP_MS = 80;
const unsigned long TAP_TIMEOUT = 250;
const unsigned long GAP_BRIDGE_MS = 0;
#else
const unsigned long PRESS_STABLE_MS = 35;
const unsigned long RELEASE_STABLE_MS = 90;
const unsigned long MIN_TAP_MS = 45;
const unsigned long TAP_TIMEOUT = 250;
const unsigned long GAP_BRIDGE_MS = 0;
#endif
const unsigned long HOLD_MS = 600;
const unsigned long CANCEL_HOLD_MS = 2000;
const unsigned long IDLE_INTERVAL = 5000;
const unsigned long EYES_DROWSY_MS = 60000;
const unsigned long EYES_OFF_MS = 180000;
const unsigned long PASSIVE_OFF_MS = 60000;
const uint32_t WDT_TIMEOUT_MS = 20000;
const unsigned long PORTAL_MAX_MS = 300000;
const uint32_t PORTAL_WDT_MS = 45000;
const unsigned long WIFI_CONNECT_MS = 15000;
const unsigned long NTP_WAIT_MS = 10000;
// Naikkan ke WIFI_POWER_11dBm jika sinyal terlalu lemah (hotspot atau portal tidak terlihat)
const wifi_power_t WIFI_TX_POWER = WIFI_POWER_8_5dBm;
const unsigned long RESYNC_MS = 12UL * 3600UL * 1000UL;
const unsigned long GAME_FRAME_MS = 33;

const long GMT_OFFSET_SEC = 7L * 3600L;
const int DST_OFFSET_SEC = 0;
const char* NTP1 = "pool.ntp.org";
const char* NTP2 = "time.google.com";
const char* NTP3 = "time.nist.gov";

const char* MENU_ITEMS[] = {"Digital Clock", "Focus Timer", "Stopwatch", "Weather", "Dino Game", "WiFi Setup", "Statistik"};
const int MENU_COUNT = 7;

const uint16_t NORMAL_DUR[4] = {900, 1500, 2700, 3600};
const uint16_t DEMO_DUR[4] = {45, 60, 90, 120};

enum Mode { MODE_IDLE, MODE_FEEDBACK, MODE_WIFI_PORTAL, MODE_MENU, MODE_CLOCK, MODE_FOCUS, MODE_STOPWATCH, MODE_WEATHER, MODE_GAME, MODE_STATS };
enum Expr { EXPR_IDLE_SLEEP, EXPR_IDLE_LOVE, EXPR_IDLE_SMILE, EXPR_IDLE_SWEAT, EXPR_HOLD_PET, EXPR_WINK, EXPR_SHY_LOVE, EXPR_CRY, EXPR_DIZZY, EXPR_SURPRISE };
enum FocusPhase { FP_SELECT, FP_RUN, FP_DONE };
enum FaceKind { FACE_STAR, FACE_CUTE, FACE_HAPPY, FACE_SAD };

struct Note { uint16_t freq; uint16_t ms; };
struct Obstacle { float x; uint8_t w; uint8_t h; bool active; };
struct WeatherData { bool valid; float temp; int code; int hum; float wind; unsigned long fetchedAt; };
struct Stats { uint32_t ok; uint32_t fail; uint32_t sec; uint32_t dist; uint32_t streak; uint32_t best; };

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
RoboEyes eyes(display);
Preferences prefs;
WiFiManager wm;

Mode mode = MODE_IDLE;
Expr currentExpr = EXPR_IDLE_SMILE;
bool useRoboEyes = true;
unsigned long feedbackUntil = 0;
unsigned long lastIdleChange = 0;
unsigned long lastActivity = 0;
unsigned long lovePulseStart = 0;

Stats stats = {0, 0, 0, 0, 0, 0};
bool nvsOK = false;

const Note BEEP_SHORT[] = {{2200, 60}};
const Note BEEP_JUMP[] = {{1500, 30}};
const Note BEEP_OK[] = {{1800, 60}, {0, 30}, {2400, 80}};
const Note BEEP_LOW[] = {{900, 150}, {0, 80}, {900, 150}};
const Note BEEP_WARN[] = {{900, 200}};
const Note MELODY_OVER[] = {{600, 150}, {0, 30}, {400, 250}};
const Note MELODY_DONE[] = {{2000, 150}, {0, 80}, {2500, 150}, {0, 80}, {3000, 250}, {0, 600}};
const Note* seqNotes = nullptr;
uint8_t seqLen = 0, seqIdx = 0, seqRepeats = 0;
unsigned long seqNextAt = 0;

float vbusVolt = 0;
bool vbusValid = false;
int vbusLowCount = 0;
bool lowShown = false;
unsigned long lowUntil = 0;
unsigned long lastVbus = 0;

volatile bool touchEdge = false;
volatile int64_t touchEdgeUs = 0;
volatile bool mpuInt = false;
volatile bool sampleTick = false;
int64_t touchFirstUs = 0;
bool touchBusy = true;
bool wakeSwallow = false;
bool screenOff = false;
unsigned long lastMpuRead = 0;
bool mpuIntSeen = false;
bool mpuFallbackLogged = false;
esp_timer_handle_t sampleTimer = nullptr;

bool stablePressed = false;
bool holdTriggered = false;
bool lastRawLevel = false;
unsigned long rawChangeAt = 0;
unsigned long lastHighAt = 0;
int lastWifiStatus = 0;
bool wifiNoCreds = false;
unsigned long pressTime = 0;
unsigned long lastTapTime = 0;
int tapCount = 0;

bool mpuOK = false;
bool mpuEverOK = false;
int mpuFail = 0;
unsigned long lastMpuRetry = 0;
float ax = 0, ay = 0, az = 1;
int shakeHits = 0;
unsigned long shakeWindowStart = 0;
unsigned long lastShakeHit = 0;
int freefallCount = 0;
unsigned long lastTiltUpdate = 0;
uint8_t lastPos = 255;
unsigned long liftSince = 0;
unsigned long lastLift = 0;

int menuIndex = 0;

FocusPhase fphase = FP_SELECT;
int fIdx = 1;
uint32_t fTotal = 0;
unsigned long fEndMs = 0;
unsigned long fDoneAt = 0;
bool fM1 = false, fM2 = false;
uint32_t fDist = 0;
uint8_t overlayKind = 0;
unsigned long overlayUntil = 0;
char overlaySub[28] = "";
unsigned long lastFocusDraw = 0;

bool swRunning = false;
unsigned long swStartMs = 0;
unsigned long swAccum = 0;
unsigned long swLap = 0;
int swLapCount = 0;
unsigned long lastSwDraw = 0;

bool timeSynced = false;
volatile bool sntpDone = false;
unsigned long lastSyncMs = 0;
unsigned long lastClockDraw = 0;
unsigned long lastStaticRedraw = 0;

WeatherData wx = {false, 0, 0, 0, 0, 0};
bool wxFailed = false;

bool portalRunning = false;
bool portalSaved = false;
unsigned long portalStartMs = 0;

Obstacle obs[3];
float gY = 0, gVy = 0, gScore = 0, gSpeed = 3.0f, gDist = 0;
float spawnDist = 0, nextGap = 90;
bool gOver = false, gNewBest = false, jumpReq = false;
unsigned long gOverAt = 0, lastFrame = 0;
unsigned int hiScore = 0;
uint8_t gFrame = 0;

void wdtFeed() {
  esp_task_wdt_reset();
}

void setWdtTimeout(uint32_t ms) {
  esp_task_wdt_config_t cfg = {
    .timeout_ms = ms,
    .idle_core_mask = 0,
    .trigger_panic = true
  };
  esp_task_wdt_reconfigure(&cfg);
}

void buzzerOff() {
  if (BUZZER_PASSIVE) {
    noTone(BUZZER_PIN);
    digitalWrite(BUZZER_PIN, BUZZER_ACTIVE_LOW ? HIGH : LOW);
  } else {
    digitalWrite(BUZZER_PIN, BUZZER_ACTIVE_LOW ? HIGH : LOW);
  }
}

void buzzerOn(uint16_t freq) {
  if (BUZZER_PASSIVE) {
    tone(BUZZER_PIN, freq);
  } else {
    digitalWrite(BUZZER_PIN, BUZZER_ACTIVE_LOW ? LOW : HIGH);
  }
}

void stopBuzzer() {
  seqNotes = nullptr;
  buzzerOff();
}

void playSeq(const Note* notes, uint8_t len, uint8_t repeats) {
  seqNotes = notes;
  seqLen = len;
  seqIdx = 0;
  seqRepeats = repeats;
  seqNextAt = 0;
}

void updateBuzzer(unsigned long now) {
  if (!seqNotes) return;
  if (seqNextAt != 0 && (long)(now - seqNextAt) < 0) return;
  if (seqIdx >= seqLen) {
    if (--seqRepeats > 0) {
      seqIdx = 0;
    } else {
      stopBuzzer();
      return;
    }
  }
  Note n = seqNotes[seqIdx++];
  if (n.freq > 0) buzzerOn(n.freq);
  else buzzerOff();
  seqNextAt = now + n.ms;
  if (seqNextAt == 0) seqNextAt = 1;
}

void readVbus() {
  if (!VBUS_MON_ENABLED) {
    vbusValid = false;
    return;
  }
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(VBUS_PIN);
  float v = (sum / 16.0f) * VBUS_DIV * VBUS_CAL / 1000.0f;
  if (v < 2.0f || v > 6.5f) {
    vbusValid = false;
    return;
  }
  if (!vbusValid) vbusVolt = v;
  else vbusVolt = vbusVolt * 0.7f + v * 0.3f;
  vbusValid = true;
}

void updateVbus(unsigned long now) {
  if (!VBUS_MON_ENABLED) return;
  if (lastVbus != 0 && now - lastVbus < 2000) return;
  lastVbus = now;
  readVbus();
  if (!vbusValid) return;
  if (vbusVolt < VBUS_LOW_V) vbusLowCount++;
  else vbusLowCount = 0;
  if (vbusLowCount >= 3 && now > 10000 && !lowShown) {
    lowShown = true;
    lowUntil = now + 3000;
    playSeq(BEEP_LOW, 3, 1);
    LOGF("[ADC] tegangan USB %.2f V di bawah %.2f V\n", vbusVolt, VBUS_LOW_V);
  } else if (vbusVolt >= VBUS_LOW_V + 0.10f) {
    lowShown = false;
  }
}

bool wifiAllowed() {
  return !(vbusValid && vbusVolt < VBUS_WIFI_MIN_V);
}

void IRAM_ATTR isrTouch() {
  if (!touchEdge) {
    touchEdgeUs = esp_timer_get_time();
    touchEdge = true;
  }
}

void IRAM_ATTR isrMpu() {
  mpuInt = true;
}

void onSampleTimer(void* arg) {
  sampleTick = true;
}

void setupInterrupts() {
  detachInterrupt(TOUCH_PIN);
  detachInterrupt(MPU_INT_PIN);
  attachInterrupt(TOUCH_PIN, isrTouch, CHANGE);
  attachInterrupt(MPU_INT_PIN, isrMpu, RISING);
}

bool mpuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

uint8_t mpuRead8(uint8_t reg) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom((uint8_t)MPU_ADDR, (uint8_t)1) != 1) return 0;
  return Wire.read();
}

bool mpuBegin() {
  Wire.beginTransmission(MPU_ADDR);
  if (Wire.endTransmission() != 0) return false;
  if (!mpuWrite(0x6B, 0x00)) return false;
  mpuWrite(0x6C, 0x00);
  mpuWrite(0x1C, 0x00);
  mpuWrite(0x1A, 0x03);
  mpuWrite(0x19, 19);
  mpuWrite(0x37, 0x00);
  mpuWrite(0x38, 0x01);
  return true;
}

bool readAccel() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)MPU_ADDR, (uint8_t)6) != 6) return false;
  uint8_t b[6];
  for (int i = 0; i < 6; i++) b[i] = Wire.read();
  int16_t rx = (int16_t)((b[0] << 8) | b[1]);
  int16_t ry = (int16_t)((b[2] << 8) | b[3]);
  int16_t rz = (int16_t)((b[4] << 8) | b[5]);
  if (rx == 0 && ry == 0 && rz == 0) return false;
  ax = (rx / 16384.0f) * TILT_X_SIGN;
  ay = (ry / 16384.0f) * TILT_Y_SIGN;
  az = rz / 16384.0f;
  return true;
}

void recoverMpu() {
  Wire.end();
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(200000);
  Wire.setTimeOut(50);
  mpuOK = mpuBegin();
  if (mpuOK) mpuEverOK = true;
  mpuFail = 0;
  LOGF("[REL] pemulihan I2C: MPU6050 %s\n", mpuOK ? "kembali" : "masih gagal");
}

void loadStats() {
  nvsOK = prefs.begin("focus", false);
  if (!nvsOK) {
    LOGF("[NVS] gagal membuka, memakai RAM saja\n");
    return;
  }
  stats.ok = prefs.getUInt("ok", 0);
  stats.fail = prefs.getUInt("fail", 0);
  stats.sec = prefs.getUInt("sec", 0);
  stats.dist = prefs.getUInt("dist", 0);
  stats.streak = prefs.getUInt("streak", 0);
  stats.best = prefs.getUInt("best", 0);
  hiScore = prefs.getUInt("hi", 0);
  LOGF("[NVS] dimuat: selesai=%lu gagal=%lu\n", (unsigned long)stats.ok, (unsigned long)stats.fail);
}

void saveStats() {
  if (!nvsOK) return;
  prefs.putUInt("ok", stats.ok);
  prefs.putUInt("fail", stats.fail);
  prefs.putUInt("sec", stats.sec);
  prefs.putUInt("dist", stats.dist);
  prefs.putUInt("streak", stats.streak);
  prefs.putUInt("best", stats.best);
  prefs.putUInt("hi", hiScore);
  LOGF("[NVS] disimpan\n");
}

void present() {
  if ((int32_t)(lowUntil - millis()) > 0) {
    display.fillRect(8, 20, 112, 26, BLACK);
    display.drawRect(8, 20, 112, 26, WHITE);
    display.setTextColor(WHITE);
    display.setTextSize(1);
    display.setCursor(22, 25);
    display.print("Daya USB lemah!");
    char b[24];
    snprintf(b, sizeof(b), "%.2f V (min %.1f)", vbusVolt, VBUS_LOW_V);
    display.setCursor((SCREEN_WIDTH - (int)strlen(b) * 6) / 2, 36);
    display.print(b);
  }
  display.display();
}

void drawCenter(const char* s, int y, int sz) {
  int16_t x1, y1;
  uint16_t w, h;
  display.setTextSize(sz);
  display.setTextColor(WHITE);
  display.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - (int)w) / 2, y);
  display.print(s);
}

void drawCenterText(const String &line1, const String &line2 = "") {
  display.clearDisplay();
  drawCenter(line1.c_str(), 22, 1);
  if (line2.length() > 0) drawCenter(line2.c_str(), 36, 1);
  present();
}

void drawPowerInfo() {
  if (!VBUS_MON_ENABLED || !vbusValid) return;
  char b[10];
  snprintf(b, sizeof(b), "%.1fV", vbusVolt);
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(SCREEN_WIDTH - (int)strlen(b) * 6, 0);
  display.print(b);
}

void drawFire(int cx, int cy) {
  display.fillCircle(cx, cy + 3, 6, WHITE);
  display.fillTriangle(cx - 6, cy + 2, cx + 6, cy + 2, cx + 1, cy - 9, WHITE);
  display.fillTriangle(cx - 6, cy + 1, cx - 5, cy - 4, cx - 2, cy - 1, WHITE);
  display.fillCircle(cx, cy + 5, 2, BLACK);
}

void drawSparkle(int x, int y, int r) {
  int d = (r * 2) / 3;
  display.drawLine(x - r, y, x + r, y, WHITE);
  display.drawLine(x, y - r, x, y + r, WHITE);
  display.drawLine(x - d, y - d, x + d, y + d, WHITE);
  display.drawLine(x - d, y + d, x + d, y - d, WHITE);
}

void drawMouth(int cx, int cy, int r, bool smile) {
  for (int dx = -r; dx <= r; dx++) {
    int dy = (int)sqrtf((float)(r * r - dx * dx));
    display.drawPixel(cx + dx, smile ? cy + dy : cy - dy, WHITE);
  }
}

void drawFace(int cx, int cy, int r, FaceKind kind) {
  display.drawCircle(cx, cy, r, WHITE);
  int e = (r * 2) / 5;
  int ey = cy - r / 5;
  if (kind == FACE_STAR) {
    drawSparkle(cx - e, ey, r / 3 + 1);
    drawSparkle(cx + e, ey, r / 3 + 1);
    drawMouth(cx, cy, r / 2, true);
  } else if (kind == FACE_CUTE) {
    for (int s = -1; s <= 1; s += 2) {
      int ex = cx + s * e;
      display.drawLine(ex - 2, ey + 1, ex, ey - 1, WHITE);
      display.drawLine(ex, ey - 1, ex + 2, ey + 1, WHITE);
      display.fillCircle(cx + s * ((r * 3) / 5 + 1), cy + r / 3, 1, WHITE);
    }
    drawMouth(cx, cy + r / 4, max(2, r / 4), true);
  } else {
    display.fillCircle(cx - e, ey, 1, WHITE);
    display.fillCircle(cx + e, ey, 1, WHITE);
    if (kind == FACE_SAD) drawMouth(cx, cy + (r * 2) / 3, r / 3, false);
    else drawMouth(cx, cy - 1, r / 2, true);
  }
}

void resetEyeBehaviors() {
  eyes.setAutoblinker(false);
  eyes.setIdleMode(false);
  eyes.setHFlicker(false);
  eyes.setVFlicker(false);
  eyes.setSweat(false);
  eyes.setCuriosity(false);
  eyes.setMood(DEFAULT);
  eyes.setPosition(DEFAULT);
  lastPos = 255;
  eyes.open();
}

void drawHeartScaled(int cx, int cy, float s) {
  int r = (int)(12 * s);
  int triW = (int)(40 * s);
  int triH = (int)(22 * s);
  int dx = (int)(16 * s);
  display.fillCircle(cx - dx / 2, cy, r, WHITE);
  display.fillCircle(cx + dx / 2, cy, r, WHITE);
  display.fillTriangle(cx - triW / 2, cy + (int)(4 * s), cx + triW / 2, cy + (int)(4 * s), cx, cy + triH + (int)(4 * s), WHITE);
}

float lovePulseScale(unsigned long now) {
  unsigned long t = (now - lovePulseStart) % 900UL;
  float half = 450.0f;
  float x = (t <= half) ? (t / half) : (1.0f - ((t - half) / half));
  return 0.85f + 0.25f * x;
}

void drawLoveFull(unsigned long now) {
  display.clearDisplay();
  float s = lovePulseScale(now);
  int leftCx = 64 - 18 - 18;
  int rightCx = 64 + 18 + 18;
  int cy = 24;
  drawHeartScaled(leftCx, cy, s);
  drawHeartScaled(rightCx, cy, s);
  display.fillCircle(leftCx - (int)(6 * s), cy - (int)(4 * s), (int)(2 * s), BLACK);
  display.fillCircle(rightCx - (int)(6 * s), cy - (int)(4 * s), (int)(2 * s), BLACK);
  display.display();
}

void applyExpression(Expr e) {
  currentExpr = e;
  useRoboEyes = true;
  resetEyeBehaviors();
  switch (e) {
    case EXPR_IDLE_SLEEP:
      eyes.setMood(TIRED);
      eyes.close();
      break;
    case EXPR_IDLE_LOVE:
      useRoboEyes = false;
      lovePulseStart = millis();
      break;
    case EXPR_IDLE_SMILE:
      eyes.setMood(HAPPY);
      eyes.setAutoblinker(true, 3, 2);
      eyes.setIdleMode(true, 2, 2);
      break;
    case EXPR_IDLE_SWEAT:
      eyes.setSweat(true);
      eyes.setCuriosity(true);
      eyes.setHFlicker(true, 2);
      eyes.setIdleMode(true, 1, 1);
      eyes.setAutoblinker(true, 2, 1);
      break;
    case EXPR_HOLD_PET:
      eyes.setMood(HAPPY);
      eyes.setAutoblinker(true, 1, 0);
      eyes.setVFlicker(true, 1);
      break;
    case EXPR_WINK:
      eyes.setMood(HAPPY);
      eyes.blink(0, 1);
      break;
    case EXPR_SHY_LOVE:
      eyes.setMood(TIRED);
      break;
    case EXPR_CRY:
      eyes.setMood(ANGRY);
      break;
    case EXPR_DIZZY:
      eyes.setMood(TIRED);
      eyes.setSweat(true);
      eyes.setHFlicker(true, 4);
      eyes.setVFlicker(true, 2);
      eyes.setAutoblinker(true, 1, 0);
      break;
    case EXPR_SURPRISE:
      eyes.setMood(DEFAULT);
      eyes.setCuriosity(true);
      eyes.setSweat(true);
      eyes.setPosition(N);
      break;
  }
}

void renderEyes(unsigned long now) {
  if (!useRoboEyes) {
    drawLoveFull(now);
    return;
  }
  eyes.update();
}

void pickNewIdle() {
  int r = random(0, 5);
  if (r == 0) applyExpression(EXPR_IDLE_SLEEP);
  else if (r == 1) applyExpression(EXPR_IDLE_LOVE);
  else if (r == 2) applyExpression(EXPR_IDLE_SMILE);
  else if (r == 3) applyExpression(EXPR_IDLE_SWEAT);
  else {
    applyExpression(EXPR_IDLE_SMILE);
    eyes.setMood(DEFAULT);
    eyes.setAutoblinker(true, 4, 2);
    eyes.setIdleMode(false);
  }
}

void goIdle() {
  stopBuzzer();
  display.invertDisplay(false);
  if (getCpuFrequencyMhz() != 160) setCpuFrequencyMhz(160);
  mode = MODE_IDLE;
  pickNewIdle();
  lastIdleChange = millis();
  lastActivity = millis();
}

void startFeedback(Expr e, unsigned long ms, unsigned long now) {
  mode = MODE_FEEDBACK;
  applyExpression(e);
  feedbackUntil = now + ms;
}

void backToMenu() {
  mode = MODE_MENU;
}

bool hasStoredWifi() {
  wifi_config_t conf;
  memset(&conf, 0, sizeof(conf));
  if (esp_wifi_get_config(WIFI_IF_STA, &conf) != ESP_OK) return true;
  return conf.sta.ssid[0] != 0;
}

const char* wifiFailText() {
  if (wifiNoCreds) return "Belum ada WiFi";
  switch (lastWifiStatus) {
    case WL_NO_SSID_AVAIL: return "SSID tidak ada";
    case WL_CONNECT_FAILED: return "Sandi salah";
    case WL_CONNECTION_LOST: return "Koneksi terputus";
    default: return "Timeout/sinyal lemah";
  }
}

bool wifiOn(unsigned long timeoutMs) {
  if (getCpuFrequencyMhz() < 80) setCpuFrequencyMhz(160);
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_TX_POWER);
  wifiNoCreds = !hasStoredWifi();
  if (wifiNoCreds) {
    LOGF("[WIFI] belum ada kredensial tersimpan, buka Menu > WiFi Setup\n");
    timeoutMs = 3000;
  }
  WiFi.setSleep(false);
  WiFi.begin();
  unsigned long st = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - st < timeoutMs) {
    delay(50);
    wdtFeed();
  }
  lastWifiStatus = (int)WiFi.status();
  if (lastWifiStatus == WL_CONNECTED) {
    LOGF("[WIFI] tersambung ke %s, RSSI %d dBm, %lu ms\n", WiFi.SSID().c_str(), (int)WiFi.RSSI(), millis() - st);
    return true;
  }
  LOGF("[WIFI] gagal, status=%d (%s)\n", lastWifiStatus, wifiFailText());
  return false;
}

void wifiOff() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  LOGF("[PWR] WiFi off\n");
}

void onTimeSync(struct timeval* tv) {
  sntpDone = true;
}

bool ensureTimeSynced(unsigned long timeoutMs) {
  if (WiFi.status() != WL_CONNECTED) return false;
  sntpDone = false;
  sntp_set_time_sync_notification_cb(onTimeSync);
  configTime(GMT_OFFSET_SEC, DST_OFFSET_SEC, NTP1, NTP2, NTP3);
  unsigned long start = millis();
  while (!sntpDone && millis() - start < timeoutMs) {
    delay(50);
    wdtFeed();
  }
  if (sntpDone) {
    timeSynced = true;
    lastSyncMs = millis();
    LOGF("[NTP] sinkron waktu berhasil\n");
    return true;
  }
  LOGF("[NTP] sinkron waktu gagal\n");
  return false;
}

const char* resetText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "POWER ON";
    case ESP_RST_SW: return "SOFT RESET";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "WATCHDOG";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_DEEPSLEEP: return "DEEP SLEEP";
    default: return "LAINNYA";
  }
}

void drawStartupMessage() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setTextWrap(false);
  display.setCursor(16, 26);
  display.print("CeKrIING");
  display.setTextSize(1);
  char rb[28];
  snprintf(rb, sizeof(rb), "reset: %s", resetText());
  display.setCursor((SCREEN_WIDTH - (int)strlen(rb) * 6) / 2, 52);
  display.print(rb);
  display.display();
}

void onPortalSaved() {
  portalSaved = true;
}

void drawWifiPortalScreen() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextWrap(false);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("WiFi Setup");
  display.setCursor(0, 12);
  display.print("1.Sambung HP ke WiFi:");
  display.setCursor(0, 22);
  display.print("  RoboEyes-Setup");
  display.setCursor(0, 34);
  display.print("2.Buka 192.168.4.1");
  display.setCursor(0, 46);
  display.print("Tahan = batal");
  display.display();
}

void startWifiManagerPortal() {
  portalSaved = false;
  mode = MODE_WIFI_PORTAL;
  setCpuFrequencyMhz(160);
  setWdtTimeout(PORTAL_WDT_MS);
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
  delay(100);
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  wm.setSaveConfigCallback(onPortalSaved);
  wm.setConfigPortalTimeout(PORTAL_MAX_MS / 1000);
  wm.setConnectTimeout(15);
  wm.setCaptivePortalEnable(true);
  wm.setCleanConnect(true);
  wm.setConfigPortalBlocking(false);
  portalRunning = true;
  portalStartMs = millis();
  wm.startConfigPortal("RoboEyes-Setup");
  WiFi.setTxPower(WIFI_TX_POWER);
  drawWifiPortalScreen();
  lastStaticRedraw = millis();
  LOGF("[WIFI] portal aktif: RoboEyes-Setup / 192.168.4.1\n");
}

void exitWifiPortalToIdle() {
  wm.stopConfigPortal();
  portalRunning = false;
  setWdtTimeout(WDT_TIMEOUT_MS);
  wifiOff();
  drawCenterText("Setup WiFi batal", "");
  delay(600);
  goIdle();
}

void handleWifiPortal(unsigned long now) {
  if (!portalRunning) return;
  wm.process();
  if (portalSaved) {
    portalRunning = false;
    display.clearDisplay();
    display.setTextColor(WHITE);
    display.setTextSize(1);
    display.setCursor(0, 8);
    display.print("WiFi tersimpan!");
    display.setCursor(0, 24);
    if (WiFi.status() == WL_CONNECTED) {
      display.print("IP: ");
      display.print(WiFi.localIP());
    } else {
      display.print("Menyambung saat boot");
    }
    display.setCursor(0, 44);
    display.print("Restart...");
    display.display();
    LOGF("[WIFI] kredensial tersimpan, restart\n");
    delay(1800);
    ESP.restart();
  }
  if ((long)(now - lastStaticRedraw) >= 1500) {
    lastStaticRedraw = now;
    drawWifiPortalScreen();
  }
  if ((long)(now - portalStartMs) >= (long)PORTAL_MAX_MS) {
    drawCenterText("WiFi Timeout", "Tidak ada yg disimpan");
    delay(1500);
    exitWifiPortalToIdle();
  }
}

void drawMenu() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(0, 0);
  display.print("MENU");
  drawPowerInfo();
  display.drawFastHLine(0, 10, 128, WHITE);
  int top = menuIndex - 2;
  if (top < 0) top = 0;
  if (top > MENU_COUNT - 5) top = MENU_COUNT - 5;
  for (int i = 0; i < 5; i++) {
    int k = top + i;
    int y = 14 + i * 10;
    if (k == menuIndex) {
      display.fillRect(0, y - 1, 128, 10, WHITE);
      display.setTextColor(BLACK);
    } else {
      display.setTextColor(WHITE);
    }
    display.setCursor(5, y);
    display.print(MENU_ITEMS[k]);
  }
  display.setTextColor(WHITE);
  present();
}

void enterMenu() {
  mode = MODE_MENU;
  menuIndex = 0;
  drawMenu();
}

void drawClockScreen() {
  struct tm timeinfo;
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("WIB");
  drawPowerInfo();
  if (!getLocalTime(&timeinfo, 200)) {
    drawCenter("Waktu belum sinkron", 28, 1);
    present();
    return;
  }
  char hhmmss[16];
  char dateLine[24];
  strftime(hhmmss, sizeof(hhmmss), "%H:%M:%S", &timeinfo);
  strftime(dateLine, sizeof(dateLine), "%a, %d %b %Y", &timeinfo);
  drawCenter(hhmmss, 18, 2);
  drawCenter(dateLine, 46, 1);
  present();
}

void startClockApp() {
  bool stale = !timeSynced || (millis() - lastSyncMs > RESYNC_MS);
  if (stale) {
    if (!wifiAllowed()) {
      if (!timeSynced) {
        drawCenterText("Daya USB lemah", "Ganti charger");
        delay(1200);
        backToMenu();
        drawMenu();
        return;
      }
    } else {
      drawCenterText("Sync time...", "");
      bool wifiOk = wifiOn(WIFI_CONNECT_MS);
      bool ok = wifiOk && ensureTimeSynced(NTP_WAIT_MS);
      wifiOff();
      if (!ok && !timeSynced) {
        const char* l2 = wifiOk ? "Cek internet" : (wifiNoCreds ? "Menu > WiFi Setup" : wifiFailText());
        drawCenterText(wifiOk ? "Sync waktu gagal" : "WiFi gagal", l2);
        delay(2500);
        backToMenu();
        drawMenu();
        return;
      }
    }
  }
  mode = MODE_CLOCK;
  lastClockDraw = 0;
}

void drawStats() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("STATISTIK SESI");
  drawPowerInfo();
  char b[28];
  snprintf(b, sizeof(b), "Selesai  : %lu", (unsigned long)stats.ok);
  display.setCursor(0, 14);
  display.print(b);
  snprintf(b, sizeof(b), "Gagal    : %lu", (unsigned long)stats.fail);
  display.setCursor(0, 26);
  display.print(b);
  snprintf(b, sizeof(b), "Total    : %lu mnt", (unsigned long)(stats.sec / 60));
  display.setCursor(0, 38);
  display.print(b);
  snprintf(b, sizeof(b), "Gangguan : %lu", (unsigned long)stats.dist);
  display.setCursor(0, 50);
  display.print(b);
  if (!nvsOK) {
    display.setCursor(104, 50);
    display.print("RAM");
  }
  present();
}

uint32_t durSec(int i) {
  return DEMO_MODE ? DEMO_DUR[i] : NORMAL_DUR[i];
}

uint32_t mile1() {
  return DEMO_MODE ? 30 : 900;
}

uint32_t mile2() {
  return DEMO_MODE ? 10 : 300;
}

void startFocus() {
  mode = MODE_FOCUS;
  fphase = FP_SELECT;
  lastFocusDraw = 0;
}

void drawFocusSelect() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("FOCUS TIMER");
  drawPowerInfo();
  display.drawFastHLine(0, 10, 128, WHITE);
  uint32_t s = durSec(fIdx);
  char b[8];
  snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
  drawCenter(b, 18, 3);
  drawCenter("tap=waktu 2x=keluar", 46, 1);
  drawCenter("tahan=mulai", 55, 1);
  present();
}

void drawMarquee(unsigned long now) {
  const int tw = 132;
  const int period = tw + 72;
  int x = -(int)((now * 38UL / 1000UL) % period);
  display.setTextSize(2);
  display.setTextColor(WHITE);
  for (; x < SCREEN_WIDTH; x += period) {
    display.setCursor(x, 1);
    display.print("SEMANGAATTT");
    drawFire(x + tw + 14, 9);
    drawFace(x + tw + 44, 9, 9, FACE_STAR);
  }
}

void drawOverlay() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  if (overlayKind == 1) {
    drawFace(64, 15, 12, FACE_STAR);
    drawCenter("Hebatt, gass lanjut", 34, 1);
  } else if (overlayKind == 2) {
    drawFace(64, 15, 12, FACE_CUTE);
    drawCenter("Ayoo, dikit lagii", 34, 1);
  } else {
    drawFace(64, 15, 12, FACE_SAD);
    drawCenter("Jangan diangkat!", 34, 1);
  }
  drawCenter(overlaySub, 48, 1);
  present();
}

void drawFocusRun(unsigned long now) {
  if (overlayKind && (long)(overlayUntil - now) > 0) {
    drawOverlay();
    return;
  }
  overlayKind = 0;
  long left = (long)(fEndMs - now);
  if (left < 0) left = 0;
  uint32_t sec = (left + 999) / 1000;
  char b[8];
  snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)(sec / 60), (unsigned long)(sec % 60));
  display.clearDisplay();
  drawMarquee(now);
  drawCenter(b, 24, 3);
  float total = fTotal * 1000.0f;
  int w = (int)(116.0f * (total - left) / total);
  if (w < 0) w = 0;
  if (w > 116) w = 116;
  display.drawRect(4, 55, 120, 7, WHITE);
  display.fillRect(6, 57, w, 3, WHITE);
  present();
}

void drawFocusDone(unsigned long now) {
  display.clearDisplay();
  display.invertDisplay((now - fDoneAt < 6000) && ((now / 500) % 2 == 0));
  drawFace(64, 14, 12, FACE_HAPPY);
  drawCenter("SELESAI!", 30, 2);
  char b[28];
  snprintf(b, sizeof(b), "Streak %lu  tap=lanjut", (unsigned long)stats.streak);
  drawCenter(b, 54, 1);
  present();
}

void showOverlay(uint8_t kind, uint32_t ms, uint32_t thr, unsigned long now) {
  overlayKind = kind;
  overlayUntil = now + ms;
  if (kind == 3) snprintf(overlaySub, sizeof(overlaySub), "gangguan tercatat");
  else if (thr >= 60) snprintf(overlaySub, sizeof(overlaySub), "sisa < %lu menit", (unsigned long)(thr / 60));
  else snprintf(overlaySub, sizeof(overlaySub), "sisa < %lu detik", (unsigned long)thr);
}

void startSession(unsigned long now) {
  fTotal = durSec(fIdx);
  fEndMs = now + fTotal * 1000UL;
  fM1 = false;
  fM2 = false;
  fDist = 0;
  overlayKind = 0;
  liftSince = 0;
  lastLift = now;
  fphase = FP_RUN;
  playSeq(BEEP_OK, 3, 1);
  wifiOff();
  setCpuFrequencyMhz(80);
  LOGF("[FSM] FOCUS %lu detik, CPU 80 MHz, WiFi off\n", (unsigned long)fTotal);
}

void completeSession(unsigned long now) {
  stats.ok++;
  stats.sec += fTotal;
  stats.dist += fDist;
  stats.streak++;
  if (stats.streak > stats.best) stats.best = stats.streak;
  saveStats();
  setCpuFrequencyMhz(160);
  overlayKind = 0;
  fphase = FP_DONE;
  fDoneAt = now;
  playSeq(MELODY_DONE, 6, 4);
  LOGF("[FSM] COMPLETE, streak=%lu, gangguan=%lu\n", (unsigned long)stats.streak, (unsigned long)fDist);
}

void cancelSession(unsigned long now) {
  stats.fail++;
  stats.dist += fDist;
  stats.streak = 0;
  saveStats();
  setCpuFrequencyMhz(160);
  LOGF("[FSM] sesi dibatalkan\n");
  startFeedback(EXPR_SHY_LOVE, 3000, now);
}

void updateFocus(unsigned long now) {
  if (fphase == FP_SELECT) {
    if (now - lastFocusDraw >= 250) {
      lastFocusDraw = now;
      drawFocusSelect();
    }
    return;
  }
  if (fphase == FP_RUN) {
    long left = (long)(fEndMs - now);
    if (left <= 0) {
      completeSession(now);
      return;
    }
    uint32_t sec = left / 1000;
    if (fTotal > mile1() && !fM1 && sec <= mile1()) {
      fM1 = true;
      showOverlay(1, 5000, mile1(), now);
      playSeq(BEEP_OK, 3, 1);
      LOGF("[FSM] sisa <= %lu detik: pesan semangat\n", (unsigned long)mile1());
    }
    if (fTotal > mile2() && !fM2 && sec <= mile2()) {
      fM2 = true;
      showOverlay(2, 5000, mile2(), now);
      playSeq(BEEP_OK, 3, 1);
      LOGF("[FSM] sisa <= %lu detik: pesan semangat\n", (unsigned long)mile2());
    }
    if (now - lastFocusDraw >= 50) {
      lastFocusDraw = now;
      drawFocusRun(now);
    }
    return;
  }
  if (now - lastFocusDraw >= 250) {
    lastFocusDraw = now;
    drawFocusDone(now);
  }
}

unsigned long swElapsed(unsigned long now) {
  return swAccum + (swRunning ? (now - swStartMs) : 0);
}

void drawStopwatch(unsigned long now) {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("STOPWATCH");
  drawPowerInfo();
  display.setCursor(60, 0);
  display.print(swRunning ? "RUN" : "STOP");
  unsigned long ms = swElapsed(now);
  char b[16];
  snprintf(b, sizeof(b), "%02lu:%02lu.%02lu", (ms / 60000UL) % 100, (ms / 1000UL) % 60, (ms / 10UL) % 100);
  drawCenter(b, 18, 2);
  if (swLapCount > 0) {
    char lb[28];
    snprintf(lb, sizeof(lb), "LAP %d %02lu:%02lu.%02lu", swLapCount, (swLap / 60000UL) % 100, (swLap / 1000UL) % 60, (swLap / 10UL) % 100);
    display.setCursor(0, 42);
    display.print(lb);
  }
  display.setCursor(0, 56);
  display.print(swRunning ? "tap=lap hold=stop" : "tap=reset hold=start");
  present();
}

void startStopwatch() {
  mode = MODE_STOPWATCH;
  swRunning = false;
  swAccum = 0;
  swLap = 0;
  swLapCount = 0;
  lastSwDraw = 0;
  drawStopwatch(millis());
}

float jsonNum(const String &s, const char* key, float def) {
  String k = String("\"") + key + "\":";
  int i = s.indexOf(k);
  if (i < 0) return def;
  return s.substring(i + k.length()).toFloat();
}

bool fetchWeather() {
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + WEATHER_LAT + "&longitude=" + WEATHER_LON + "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m&timezone=Asia%2FJakarta";
  http.setConnectTimeout(8000);
  http.setTimeout(8000);
  if (!http.begin(client, url)) return false;
  wdtFeed();
  int code = http.GET();
  wdtFeed();
  if (code != 200) {
    http.end();
    return false;
  }
  String body = http.getString();
  http.end();
  int c = body.indexOf("\"current\":{");
  if (c < 0) return false;
  String cur = body.substring(c);
  wx.temp = jsonNum(cur, "temperature_2m", 0);
  wx.hum = (int)jsonNum(cur, "relative_humidity_2m", 0);
  wx.code = (int)jsonNum(cur, "weather_code", 0);
  wx.wind = jsonNum(cur, "wind_speed_10m", 0);
  wx.valid = true;
  wx.fetchedAt = millis();
  return true;
}

const char* wxText(int c) {
  if (c == 0) return "Cerah";
  if (c == 1) return "Cerah berawan";
  if (c == 2) return "Berawan sebagian";
  if (c == 3) return "Mendung";
  if (c == 45 || c == 48) return "Berkabut";
  if (c >= 51 && c <= 57) return "Gerimis";
  if (c >= 61 && c <= 67) return "Hujan";
  if (c >= 71 && c <= 77) return "Salju";
  if (c >= 80 && c <= 82) return "Hujan lebat";
  if (c >= 85 && c <= 86) return "Hujan salju";
  if (c >= 95) return "Badai petir";
  return "Berawan";
}

void drawWeatherScreen() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print(CITY_NAME);
  drawPowerInfo();
  display.drawFastHLine(0, 10, 128, WHITE);

  if (!wx.valid) {
    drawCenter(wxFailed ? "Gagal memuat cuaca" : "Data kosong", 28, 1);
    present();
    return;
  }

  char tempBuf[16];
  snprintf(tempBuf, sizeof(tempBuf), "%.1f C", wx.temp);
  drawCenter(tempBuf, 15, 2);
  drawCenter(wxText(wx.code), 36, 1);

  char detailBuf[32];
  snprintf(detailBuf, sizeof(detailBuf), "RH:%d%%  Angin:%.1fkm/h", wx.hum, wx.wind);
  drawCenter(detailBuf, 52, 1);
  present();
}

void startWeatherApp() {
  bool stale = !wx.valid || (millis() - wx.fetchedAt > WEATHER_CACHE_MS);
  if (stale) {
    drawCenterText("Cek cuaca...", CITY_NAME);
    if (wifiOn(WIFI_CONNECT_MS)) {
      wxFailed = !fetchWeather();
      wifiOff();
    } else {
      wifiOff();
      wxFailed = true;
    }
  }
  mode = MODE_WEATHER;
  drawWeatherScreen();
}

void resetGame() {
  gY = 0;
  gVy = 0;
  gScore = 0;
  gSpeed = 3.0f;
  gDist = 0;
  spawnDist = 0;
  nextGap = 90;
  gOver = false;
  gNewBest = false;
  jumpReq = false;
  for (int i = 0; i < 3; i++) obs[i].active = false;
}

void startGame() {
  mode = MODE_GAME;
  resetGame();
  lastFrame = millis();
}

void updateAndDrawGame(unsigned long now) {
  if (now - lastFrame < GAME_FRAME_MS) return;
  lastFrame = now;
  gFrame++;

  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);

  if (!gOver) {
    if (jumpReq && gY == 0) {
      gVy = 6.8f;
      playSeq(BEEP_JUMP, 1, 1);
    }
    jumpReq = false;

    gY += gVy;
    if (gY > 0) {
      gVy -= 0.65f;
    } else {
      gY = 0;
      gVy = 0;
    }

    gScore += 0.25f;
    gDist += gSpeed;
    spawnDist += gSpeed;
    if (gSpeed < 7.5f) gSpeed += 0.0015f;

    if (spawnDist >= nextGap) {
      spawnDist = 0;
      nextGap = random(65, 125);
      for (int i = 0; i < 3; i++) {
        if (!obs[i].active) {
          obs[i].active = true;
          obs[i].x = SCREEN_WIDTH;
          obs[i].w = random(6, 12);
          obs[i].h = random(10, 18);
          break;
        }
      }
    }

    int dinoX = 14;
    int dinoW = 10;
    int dinoH = 14;
    int dinoTop = GROUND_Y - dinoH - (int)gY;

    for (int i = 0; i < 3; i++) {
      if (!obs[i].active) continue;
      obs[i].x -= gSpeed;
      if (obs[i].x + obs[i].w < 0) {
        obs[i].active = false;
        continue;
      }
      int ox = (int)obs[i].x;
      int oy = GROUND_Y - obs[i].h;
      if (dinoX + dinoW - 2 > ox && dinoX + 2 < ox + obs[i].w && dinoTop + dinoH > oy) {
        gOver = true;
        gOverAt = now;
        if ((unsigned int)gScore > hiScore) {
          hiScore = (unsigned int)gScore;
          gNewBest = true;
          saveStats();
        }
        playSeq(MELODY_OVER, 3, 1);
      }
    }
  }

  display.drawFastHLine(0, GROUND_Y, SCREEN_WIDTH, WHITE);
  char sb[24];
  snprintf(sb, sizeof(sb), "HI:%04u  %04u", hiScore, (unsigned int)gScore);
  display.setCursor(44, 0);
  display.print(sb);

  int dy = GROUND_Y - 14 - (int)gY;
  display.fillRect(14, dy, 10, 12, WHITE);
  display.fillRect(18, dy - 3, 8, 5, WHITE);
  display.drawPixel(23, dy - 2, BLACK);
  if (gY > 0 || (gFrame / 3) % 2 == 0) {
    display.drawFastVLine(16, dy + 12, 2, WHITE);
    display.drawFastVLine(21, dy + 12, 2, WHITE);
  } else {
    display.drawFastVLine(15, dy + 12, 2, WHITE);
    display.drawFastVLine(22, dy + 12, 2, WHITE);
  }

  for (int i = 0; i < 3; i++) {
    if (obs[i].active) {
      display.fillRect((int)obs[i].x, GROUND_Y - obs[i].h, obs[i].w, obs[i].h, WHITE);
    }
  }

  if (gOver) {
    display.fillRect(10, 14, 108, 34, BLACK);
    display.drawRect(10, 14, 108, 34, WHITE);
    drawCenter("GAME OVER", 18, 1);
    drawCenter(gNewBest ? "NEW BEST!" : "tap = main lagi", 29, 1);
    drawCenter("tahan = menu", 39, 1);
  }

  present();
}

void redrawStatic(unsigned long now) {
  if (now - lastStaticRedraw < 1000) return;
  lastStaticRedraw = now;
  if (mode == MODE_MENU) drawMenu();
  else if (mode == MODE_STATS) drawStats();
  else if (mode == MODE_WEATHER) drawWeatherScreen();
}

void onSingleTap(unsigned long now) {
  lastActivity = now;
  if (mode == MODE_IDLE) {
    playSeq(BEEP_SHORT, 1, 1);
    enterMenu();
  } else if (mode == MODE_MENU) {
    playSeq(BEEP_SHORT, 1, 1);
    menuIndex = (menuIndex + 1) % MENU_COUNT;
    drawMenu();
  } else if (mode == MODE_FOCUS) {
    if (fphase == FP_SELECT) {
      playSeq(BEEP_SHORT, 1, 1);
      fIdx = (fIdx + 1) % 4;
      drawFocusSelect();
    } else if (fphase == FP_DONE) {
      display.invertDisplay(false);
      stopBuzzer();
      backToMenu();
      drawMenu();
    }
  } else if (mode == MODE_STOPWATCH) {
    playSeq(BEEP_SHORT, 1, 1);
    if (swRunning) {
      swLap = swElapsed(now);
      swLapCount++;
    } else {
      swAccum = 0;
      swLap = 0;
      swLapCount = 0;
    }
    drawStopwatch(now);
  } else if (mode == MODE_GAME) {
    if (gOver && now - gOverAt > 500) resetGame();
  }
}

void onDoubleTap(unsigned long now) {
  lastActivity = now;
  if (mode == MODE_WIFI_PORTAL) return;
  if (mode == MODE_GAME) {
    if (gOver && now - gOverAt > 500) {
      playSeq(BEEP_SHORT, 1, 1);
      backToMenu();
      drawMenu();
    }
    return;
  }
  if (mode == MODE_IDLE) {
    playSeq(BEEP_OK, 3, 1);
    startFeedback(EXPR_WINK, 2000, now);
  } else if (mode == MODE_MENU) {
    playSeq(BEEP_OK, 3, 1);
    if (menuIndex == 0) startClockApp();
    else if (menuIndex == 1) startFocus();
    else if (menuIndex == 2) startStopwatch();
    else if (menuIndex == 3) startWeatherApp();
    else if (menuIndex == 4) startGame();
    else if (menuIndex == 5) startWifiManagerPortal();
    else if (menuIndex == 6) { mode = MODE_STATS; drawStats(); }
  } else if (mode != MODE_FOCUS || fphase != FP_RUN) {
    playSeq(BEEP_SHORT, 1, 1);
    goIdle();
  }
}

void onHold(unsigned long now) {
  lastActivity = now;
  if (mode == MODE_WIFI_PORTAL) {
    if ((long)(now - portalStartMs) > 2000) exitWifiPortalToIdle();
    return;
  }
  if (mode == MODE_GAME) {
    if (gOver && now - gOverAt > 500) {
      playSeq(BEEP_SHORT, 1, 1);
      backToMenu();
      drawMenu();
    }
    return;
  }
  if (mode == MODE_IDLE) {
    playSeq(BEEP_OK, 3, 1);
    startFeedback(EXPR_HOLD_PET, 3000, now);
  } else if (mode == MODE_MENU) {
    playSeq(BEEP_SHORT, 1, 1);
    goIdle();
  } else if (mode == MODE_FOCUS) {
    if (fphase == FP_SELECT) {
      startSession(now);
    } else if (fphase == FP_RUN) {
      playSeq(BEEP_WARN, 1, 1);
      cancelSession(now);
    } else {
      display.invertDisplay(false);
      stopBuzzer();
      goIdle();
    }
  } else if (mode == MODE_STOPWATCH) {
    playSeq(BEEP_OK, 3, 1);
    if (swRunning) {
      swAccum += (now - swStartMs);
      swRunning = false;
    } else {
      swStartMs = now;
      swRunning = true;
    }
    drawStopwatch(now);
  } else {
    playSeq(BEEP_SHORT, 1, 1);
    backToMenu();
    drawMenu();
  }
}

void screenSaverOn() {
  display.ssd1306_command(SSD1306_DISPLAYOFF);
  screenOff = true;
  setCpuFrequencyMhz(80);
  LOGF("[PWR] layar mati (hemat daya), CPU 80 MHz\n");
}

void wakeScreen() {
  display.ssd1306_command(SSD1306_DISPLAYON);
  screenOff = false;
  setCpuFrequencyMhz(160);
  lastActivity = millis();
  lastStaticRedraw = 0;
  LOGF("[PWR] layar menyala, CPU 160 MHz\n");
}

bool isPassive() {
  if (mode == MODE_IDLE || mode == MODE_MENU || mode == MODE_CLOCK || mode == MODE_STATS || mode == MODE_WEATHER) return true;
  if (mode == MODE_FOCUS && fphase != FP_RUN) return true;
  if (mode == MODE_STOPWATCH && !swRunning) return true;
  return false;
}

void processTouch(unsigned long now) {
  if (touchEdge) {
    touchEdge = false;
    if (!touchBusy) touchFirstUs = touchEdgeUs;
    touchBusy = true;
  }
  if (!touchBusy && !stablePressed && tapCount == 0) return;

  bool rawPin = (digitalRead(TOUCH_PIN) == HIGH);
#if TOUCH_DEBUG
  static bool dbgPin = false;
  static unsigned long dbgAt = 0;
  if (rawPin != dbgPin) {
    LOGF("[TOUCH] pin %s, level sebelumnya bertahan %lu ms\n", rawPin ? "HIGH" : "LOW", now - dbgAt);
    dbgPin = rawPin;
    dbgAt = now;
  }
#endif
  if (rawPin) lastHighAt = now;
  bool raw = rawPin || (GAP_BRIDGE_MS > 0 && lastRawLevel && (now - lastHighAt) < GAP_BRIDGE_MS);
  if (raw != lastRawLevel) {
    lastRawLevel = raw;
    rawChangeAt = now;
  }
  unsigned long stableFor = now - rawChangeAt;

  if (!stablePressed && raw && stableFor >= PRESS_STABLE_MS) {
    stablePressed = true;
    pressTime = now - stableFor;
    holdTriggered = false;
    lastActivity = now;
    LOGF("[IRQ] sentuhan, %lld us sejak tepi pertama\n", (long long)(esp_timer_get_time() - touchFirstUs));
    if (screenOff) {
      wakeScreen();
      wakeSwallow = true;
    }
    if (mode == MODE_GAME && !gOver && !wakeSwallow) jumpReq = true;
  } else if (stablePressed && !raw && stableFor >= RELEASE_STABLE_MS) {
    stablePressed = false;
    lastActivity = now;
    unsigned long releasedAt = now - stableFor;
    unsigned long dur = releasedAt - pressTime;
    bool playing = (mode == MODE_GAME && !gOver);
    if (wakeSwallow) {
      wakeSwallow = false;
    } else if (!holdTriggered && !playing && dur >= MIN_TAP_MS) {
      tapCount++;
      lastTapTime = releasedAt;
    }
  }

  unsigned long holdNeeded = (mode == MODE_FOCUS && fphase == FP_RUN) ? CANCEL_HOLD_MS : HOLD_MS;
  if (stablePressed && !holdTriggered && !wakeSwallow && (now - pressTime >= holdNeeded)) {
    holdTriggered = true;
    tapCount = 0;
    onHold(now);
  }

  if (tapCount > 0 && !stablePressed && (now - lastTapTime >= TAP_TIMEOUT)) {
    int c = tapCount;
    tapCount = 0;
    if (c == 1) onSingleTap(now);
    else if (c == 2) onDoubleTap(now);
  }

  if (!stablePressed && !raw && tapCount == 0 && stableFor >= RELEASE_STABLE_MS) touchBusy = false;
}

void processMpu(unsigned long now) {
  if (!mpuOK) {
    if (mpuEverOK && (now - lastMpuRetry >= 5000)) {
      lastMpuRetry = now;
      recoverMpu();
    }
    return;
  }

  bool due = false;
  if (mpuInt) {
    mpuInt = false;
    due = true;
    if (!mpuIntSeen) {
      mpuIntSeen = true;
      LOGF("[IRQ] MPU6050 INT (data-ready) aktif di GPIO%d\n", MPU_INT_PIN);
    }
  }
  if (sampleTick) {
    sampleTick = false;
    if (!due && (now - lastMpuRead >= 40)) {
      due = true;
      if (!mpuIntSeen && !mpuFallbackLogged && now > 3000) {
        mpuFallbackLogged = true;
        LOGF("[MPU] INT belum terdeteksi, sampling lewat timer 50 Hz\n");
      }
    }
  }
  if (!due) return;
  lastMpuRead = now;

  if (!readAccel()) {
    if (++mpuFail >= 10) {
      mpuOK = false;
      LOGF("[MPU] gagal baca beruntun\n");
    }
    return;
  }
  mpuFail = 0;

  float mag = sqrtf(ax * ax + ay * ay + az * az);

  if (screenOff && fabsf(mag - 1.0f) > 0.20f) wakeScreen();

  if (mode == MODE_FOCUS && fphase == FP_RUN) {
    if (fabsf(mag - 1.0f) > LIFT_THRESH || fabsf(ax) > 0.45f || fabsf(ay) > 0.45f) {
      if (liftSince == 0) liftSince = now;
      else if ((now - liftSince >= LIFT_MS) && (now - lastLift >= LIFT_COOLDOWN_MS)) {
        lastLift = now;
        fDist++;
        showOverlay(3, 3000, 0, now);
        playSeq(BEEP_WARN, 1, 1);
        LOGF("[MPU] gangguan terdeteksi! total=%lu\n", (unsigned long)fDist);
      }
    } else {
      liftSince = 0;
    }
    return;
  }

  if (mag < FREEFALL_THRESH) {
    if (++freefallCount >= FREEFALL_SAMPLES && mode == MODE_IDLE) {
      freefallCount = 0;
      lastActivity = now;
      playSeq(BEEP_WARN, 1, 1);
      startFeedback(EXPR_SURPRISE, 2500, now);
      return;
    }
  } else {
    freefallCount = 0;
  }

  if (fabsf(mag - 1.0f) > SHAKE_THRESH) {
    if (now - lastShakeHit > 80) {
      lastShakeHit = now;
      if (shakeHits == 0 || (now - shakeWindowStart > SHAKE_WINDOW_MS)) {
        shakeWindowStart = now;
        shakeHits = 1;
      } else {
        shakeHits++;
        if (shakeHits >= SHAKE_HITS_NEEDED && mode == MODE_IDLE) {
          shakeHits = 0;
          lastActivity = now;
          playSeq(MELODY_OVER, 3, 1);
          startFeedback(EXPR_DIZZY, 3500, now);
          return;
        }
      }
    }
  }

  if (mode == MODE_IDLE && useRoboEyes && (now - lastTiltUpdate >= TILT_UPDATE_MS)) {
    lastTiltUpdate = now;
    uint8_t pos = DEFAULT;
    if (ay < -TILT_THRESH) pos = (ax < -TILT_THRESH) ? NW : (ax > TILT_THRESH ? NE : N);
    else if (ay > TILT_THRESH) pos = (ax < -TILT_THRESH) ? SW : (ax > TILT_THRESH ? SE : S);
    else if (ax < -TILT_THRESH) pos = W;
    else if (ax > TILT_THRESH) pos = E;

    if (pos != lastPos) {
      lastPos = pos;
      eyes.setPosition(pos);
      if (pos != DEFAULT) lastActivity = now;
    }
  }
}

void setup() {
  Serial.begin(115200);
  LOGF("[BOOT] reset=%s\n", resetText());
  pinMode(TOUCH_PIN, INPUT_PULLDOWN);
  pinMode(MPU_INT_PIN, INPUT_PULLDOWN);
  pinMode(BUZZER_PIN, OUTPUT);
  buzzerOff();
  analogReadResolution(12);
  analogSetPinAttenuation(VBUS_PIN, ADC_11db);
  randomSeed(micros());

  esp_task_wdt_config_t wdt_config = {
    .timeout_ms = WDT_TIMEOUT_MS,
    .idle_core_mask = 0,
    .trigger_panic = true
  };
  if (esp_task_wdt_init(&wdt_config) != ESP_OK) {
    esp_task_wdt_reconfigure(&wdt_config);
  }
  esp_err_t wdtAddErr = esp_task_wdt_add(NULL);
  if (wdtAddErr != ESP_OK && wdtAddErr != ESP_ERR_INVALID_ARG) {
    LOGF("[WDT] gagal menambah task: %d\n", (int)wdtAddErr);
  }

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(200000);
  Wire.setTimeOut(50);

  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) LOGF("[I2C] perangkat di 0x%02X\n", a);
  }

  while (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C) && !display.begin(SSD1306_SWITCHCAPVCC, 0x3D)) {
    LOGF("[OLED] tidak terdeteksi, cek VCC/GND/SCL(GPIO5)/SDA(GPIO6)\n");
    buzzerOn(700);
    delay(250);
    buzzerOff();
    for (int i = 0; i < 20; i++) {
      delay(100);
      wdtFeed();
    }
  }

  drawStartupMessage();
  buzzerOn(2200);
  delay(120);
  buzzerOff();
  loadStats();

  mpuOK = mpuBegin();
  if (mpuOK) mpuEverOK = true;
  LOGF("[MPU] init: %s\n", mpuOK ? "OK" : "GAGAL");

  const esp_timer_create_args_t timerArgs = {
    .callback = &onSampleTimer,
    .arg = nullptr,
    .dispatch_method = ESP_TIMER_TASK,
    .name = "mpu_sample"
  };
  esp_timer_create(&timerArgs, &sampleTimer);
  esp_timer_start_periodic(sampleTimer, 20000);

  setupInterrupts();

  eyes.begin(SCREEN_WIDTH, SCREEN_HEIGHT, 60);
  eyes.setDisplayColors(0, 1);

  readVbus();
  if (vbusValid) LOGF("[ADC] tegangan USB %.2f V\n", vbusVolt);

  delay(5000);
  wdtFeed();
  wifiOff();
  goIdle();
}

void loop() {
  wdtFeed();
  unsigned long now = millis();

  updateBuzzer(now);
  updateVbus(now);
  processTouch(now);
  processMpu(now);
  now = millis();  // segarkan, karena processTouch bisa memblokir (portal WiFi, sync waktu)

  if (!screenOff && isPassive()) {
    long limit = (mode == MODE_IDLE) ? (long)EYES_OFF_MS : (long)PASSIVE_OFF_MS;
    if ((long)(now - lastActivity) > limit) screenSaverOn();
  }
  if (screenOff) {
    delay(5);
    return;
  }

  switch (mode) {
    case MODE_IDLE:
      if (now - lastActivity >= EYES_DROWSY_MS) {
        if (currentExpr != EXPR_IDLE_SLEEP) applyExpression(EXPR_IDLE_SLEEP);
      } else if (now - lastIdleChange >= IDLE_INTERVAL) {
        lastIdleChange = now;
        pickNewIdle();
      }
      renderEyes(now);
      break;

    case MODE_FEEDBACK:
      if ((long)(now - feedbackUntil) >= 0) {
        goIdle();
      } else {
        renderEyes(now);
      }
      break;

    case MODE_WIFI_PORTAL:
      handleWifiPortal(now);
      break;

    case MODE_MENU:
    case MODE_STATS:
    case MODE_WEATHER:
      redrawStatic(now);
      break;

    case MODE_CLOCK:
      if (now - lastClockDraw >= 500) {
        lastClockDraw = now;
        drawClockScreen();
      }
      break;

    case MODE_FOCUS:
      updateFocus(now);
      break;

    case MODE_STOPWATCH:
      if (swRunning && (now - lastSwDraw >= 50)) {
        lastSwDraw = now;
        drawStopwatch(now);
      }
      break;

    case MODE_GAME:
      updateAndDrawGame(now);
      break;
  }
}