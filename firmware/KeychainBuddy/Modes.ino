static const char* const DAYS[] = {"Min", "Sen", "Sel", "Rab", "Kam", "Jum", "Sab"};
static const char* const MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des"};

void drawTitle(const char* t) {
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print(t);
  display.drawFastHLine(0, 9, SCREEN_W, SSD1306_WHITE);
}

void drawCentered(const char* s, int y, int size) {
  int16_t x1, y1;
  uint16_t w, h;
  display.setTextSize(size);
  display.getTextBounds(s, 0, y, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_W - (int)w) / 2, y);
  display.print(s);
}

void drawHint(const char* s) {
  display.setTextSize(1);
  display.setCursor(0, 56);
  display.print(s);
}

void drawMenu() {
  display.clearDisplay();
  drawTitle("MENU");
  display.setTextSize(1);
  for (int i = 0; i < MODE_COUNT; i++) {
    int y = 12 + i * 10;
    bool sel = i == menuIndex;
    if (sel) display.fillRect(0, y - 1, SCREEN_W, 10, SSD1306_WHITE);
    display.setTextColor(sel ? SSD1306_BLACK : SSD1306_WHITE);
    display.setCursor(4, y);
    display.print(MODE_NAMES[i]);
  }
  display.setTextColor(SSD1306_WHITE);
  display.display();
}

static bool timeValid() {
  return time(nullptr) > 1700000000;
}

static void clockLoop(int g) {
  static unsigned long last = 0;
  if (g == G_HOLD) {
    exitMode();
    return;
  }
  if (g == 1) netConnect();
  netUpdate();
  if (netState == NET_UP && timeValid() && millis() - netSince > 5000) netOff();
  if (!tick(last, 250)) return;

  display.clearDisplay();
  drawTitle("DIGITAL CLOCK");
  char b[24];
  if (timeValid()) {
    time_t n = time(nullptr);
    struct tm t;
    localtime_r(&n, &t);
    snprintf(b, sizeof b, "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
    drawCentered(b, 18, 2);
    snprintf(b, sizeof b, "%s, %02d %s %d", DAYS[t.tm_wday], t.tm_mday, MONTHS[t.tm_mon], t.tm_year + 1900);
    drawCentered(b, 40, 1);
  } else if (netState == NET_FAIL) {
    drawCentered(netNoCreds ? "WiFi belum diatur" : "Gagal tersambung", 22, 1);
    drawCentered("Ketuk 4x saat idle", 34, 1);
  } else {
    drawCentered("Sinkronisasi waktu...", 28, 1);
  }
  drawHint("1x: sinkron ulang");
  display.display();
}

static const int TIMER_MIN[] = {5, 15, 25, 45};
static int timerIdx = 2;
static bool timerRun = false, timerDone = false;
static unsigned long timerEnd = 0, timerLeft = 25UL * 60000UL;

static void timerReset() {
  timerRun = false;
  timerDone = false;
  timerLeft = TIMER_MIN[timerIdx] * 60000UL;
}

static void timerLoop(int g) {
  static unsigned long last = 0;
  unsigned long now = millis();
  if (g == G_HOLD) {
    timerReset();
    exitMode();
    return;
  }
  if (g == 1) {
    if (timerDone) timerReset();
    else if (timerRun) {
      timerLeft = timerEnd - now;
      timerRun = false;
    } else {
      timerEnd = now + timerLeft;
      timerRun = true;
    }
    play(MEL_BEEP);
  } else if (g == 2 && !timerRun && !timerDone) {
    timerIdx = (timerIdx + 1) % 4;
    timerReset();
    play(MEL_BEEP);
  }
  if (timerRun && (long)(timerEnd - now) <= 0) {
    timerRun = false;
    timerDone = true;
    timerLeft = 0;
    play(MEL_DONE);
  }
  if (!tick(last, 100)) return;

  unsigned long left = timerRun ? timerEnd - now : timerLeft;
  unsigned long total = TIMER_MIN[timerIdx] * 60000UL;
  int s = (left + 999) / 1000;
  char b[16];
  snprintf(b, sizeof b, "%02d:%02d", s / 60, s % 60);
  display.clearDisplay();
  drawTitle("FOCUS TIMER");
  if (timerDone && (now / 400) % 2) drawCentered("SELESAI", 20, 2);
  else if (!timerDone) drawCentered(b, 16, 3);
  display.drawRect(0, 44, SCREEN_W, 8, SSD1306_WHITE);
  display.fillRect(0, 44, (int)(SCREEN_W * left / total), 8, SSD1306_WHITE);
  drawHint(timerRun ? "1x: jeda" : "1x: mulai 2x: durasi");
  display.display();
}

static bool swRun = false;
static unsigned long swStart = 0, swAcc = 0;
static unsigned long swLaps[5];
static int swLapN = 0;

static unsigned long swElapsed() {
  return swRun ? swAcc + millis() - swStart : swAcc;
}

static void fmtStopwatch(char* b, size_t n, unsigned long e) {
  snprintf(b, n, "%02lu:%02lu.%02lu", (e / 60000) % 100, (e / 1000) % 60, (e / 10) % 100);
}

static void stopwatchLoop(int g) {
  static unsigned long last = 0;
  if (g == G_HOLD) {
    exitMode();
    return;
  }
  if (g == 1) {
    if (swRun) swAcc += millis() - swStart;
    else swStart = millis();
    swRun = !swRun;
    play(MEL_BEEP);
  } else if (g == 2 && swRun) {
    if (swLapN < 5) swLaps[swLapN++] = swElapsed();
    play(MEL_BEEP);
  } else if (g >= 3) {
    swRun = false;
    swAcc = 0;
    swLapN = 0;
    play(MEL_BEEP);
  }
  if (!tick(last, 40)) return;

  char b[24];
  display.clearDisplay();
  drawTitle("STOPWATCH");
  fmtStopwatch(b, sizeof b, swElapsed());
  drawCentered(b, 16, 2);
  if (swLapN) {
    char l[16];
    fmtStopwatch(l, sizeof l, swLaps[swLapN - 1]);
    snprintf(b, sizeof b, "Lap %d  %s", swLapN, l);
    drawCentered(b, 40, 1);
  }
  drawHint("1x:mulai 2x:lap 3x:0");
  display.display();
}

static void drawCloud(int x, int y) {
  display.fillCircle(x + 6, y + 8, 6, SSD1306_WHITE);
  display.fillCircle(x + 16, y + 5, 7, SSD1306_WHITE);
  display.fillCircle(x + 24, y + 9, 5, SSD1306_WHITE);
  display.fillRect(x + 6, y + 9, 19, 5, SSD1306_WHITE);
}

static void drawWeatherIcon(int code, int x, int y) {
  if (code == 0) {
    int cx = x + 14, cy = y + 12;
    display.fillCircle(cx, cy, 6, SSD1306_WHITE);
    for (int i = 0; i < 8; i++) {
      float a = i * PI / 4;
      display.drawLine(cx + cosf(a) * 9, cy + sinf(a) * 9, cx + cosf(a) * 13, cy + sinf(a) * 13, SSD1306_WHITE);
    }
    return;
  }
  drawCloud(x, y);
  bool rain = (code >= 51 && code <= 67) || (code >= 80 && code <= 82);
  bool storm = code >= 95;
  if (rain) {
    for (int i = 0; i < 3; i++) display.drawLine(x + 8 + i * 7, y + 17, x + 5 + i * 7, y + 23, SSD1306_WHITE);
  } else if (storm) {
    display.drawLine(x + 16, y + 15, x + 11, y + 20, SSD1306_WHITE);
    display.drawLine(x + 11, y + 20, x + 17, y + 20, SSD1306_WHITE);
    display.drawLine(x + 17, y + 20, x + 12, y + 26, SSD1306_WHITE);
  }
}

static const char* weatherText(int code) {
  if (code == 0) return "Cerah";
  if (code <= 2) return "Cerah Berawan";
  if (code == 3) return "Berawan";
  if (code == 45 || code == 48) return "Berkabut";
  if (code >= 51 && code <= 57) return "Gerimis";
  if (code >= 61 && code <= 67) return "Hujan";
  if (code >= 80 && code <= 82) return "Hujan Lebat";
  if (code >= 95) return "Badai Petir";
  return "Berawan";
}

static void weatherLoop(int g) {
  static unsigned long last = 0;
  if (g == G_HOLD) {
    exitMode();
    return;
  }
  if (g == 1 && wxState != 1) {
    wxState = 0;
    if (netState != NET_UP) netConnect();
  }
  netUpdate();
  if (netState == NET_UP && wxState == 0) weatherFetch();
  if (wxState >= 2 && netState == NET_UP) netOff();
  if (!tick(last, 250)) return;

  display.clearDisplay();
  drawTitle("WEATHER");
  if (wxState == 2) {
    char b[8];
    snprintf(b, sizeof b, "%d", (int)roundf(wxTemp));
    drawWeatherIcon(wxCode, 4, 16);
    display.setTextSize(3);
    display.setCursor(48, 16);
    display.print(b);
    int cx = display.getCursorX();
    display.drawCircle(cx + 3, 18, 2, SSD1306_WHITE);
    display.setTextSize(2);
    display.setCursor(cx + 8, 16);
    display.print("C");
    drawCentered(weatherText(wxCode), 46, 1);
  } else if (wxState == 3 || netState == NET_FAIL) {
    drawCentered(netNoCreds ? "WiFi belum diatur" : "Gagal memuat data", 24, 1);
    drawCentered("1x: coba lagi", 36, 1);
  } else {
    drawCentered("Memuat cuaca...", 28, 1);
  }
  drawHint("1x: segarkan");
  display.display();
}

constexpr int GROUND = 56;
constexpr int DINO_X = 12;
constexpr int DINO_W = 12;
constexpr int DINO_H = 14;
static Cactus cacti[2];
static float dinoY, dinoV, dinoSpeed, dinoScore;
static bool dinoAlive = true, jumpReq = false;
static unsigned long dinoDiedAt = 0;

static void cactusSpawn(Cactus &c, float after) {
  c.w = random(5, 9);
  c.h = random(10, 19);
  c.x = max(after, (float)SCREEN_W) + random(60, 120) + dinoSpeed * 8;
}

static void dinoReset() {
  dinoY = GROUND - DINO_H;
  dinoV = 0;
  dinoSpeed = 3;
  dinoScore = 0;
  dinoAlive = true;
  jumpReq = false;
  cactusSpawn(cacti[0], SCREEN_W);
  cactusSpawn(cacti[1], cacti[0].x);
}

static void drawDino(int x, int y, bool alt) {
  display.fillRect(x + 4, y, 8, 7, SSD1306_WHITE);
  display.fillRect(x, y + 7, 10, 5, SSD1306_WHITE);
  display.drawPixel(x + 9, y + 2, SSD1306_BLACK);
  display.fillRect(x + 2, y + 12, 2, alt ? 2 : 1, SSD1306_WHITE);
  display.fillRect(x + 7, y + 12, 2, alt ? 1 : 2, SSD1306_WHITE);
}

static void dinoStep() {
  const int top = GROUND - DINO_H;
  bool onGround = dinoY >= top;
  if (jumpReq && onGround) {
    dinoV = -6.2f;
    play(MEL_JUMP);
  }
  jumpReq = false;
  dinoV += 0.6f;
  dinoY += dinoV;
  if (dinoY >= top) {
    dinoY = top;
    dinoV = 0;
  }
  for (int i = 0; i < 2; i++) {
    Cactus &c = cacti[i];
    c.x -= dinoSpeed;
    if (c.x + c.w < 0) cactusSpawn(c, cacti[1 - i].x);
    bool hitX = DINO_X + DINO_W - 2 > c.x && DINO_X + 2 < c.x + c.w;
    bool hitY = dinoY + DINO_H - 1 > GROUND - c.h;
    if (hitX && hitY) {
      dinoAlive = false;
      dinoDiedAt = millis();
      if ((uint16_t)dinoScore > hiScore) {
        hiScore = (uint16_t)dinoScore;
        prefs.putUShort("hi", hiScore);
      }
      play(MEL_DEAD);
    }
  }
  dinoScore += dinoSpeed * 0.04f;
  dinoSpeed = min(7.0f, dinoSpeed + 0.003f);
}

static void dinoLoop(int g) {
  static unsigned long last = 0;
  if (g == G_HOLD) {
    exitMode();
    return;
  }
  if (pressEdge) jumpReq = true;
  if (!dinoAlive && jumpReq && millis() - dinoDiedAt > 600) dinoReset();
  if (!tick(last, 33)) return;
  if (dinoAlive) dinoStep();

  display.clearDisplay();
  display.drawFastHLine(0, GROUND, SCREEN_W, SSD1306_WHITE);
  for (int i = 0; i < 2; i++) display.fillRect((int)cacti[i].x, GROUND - cacti[i].h, cacti[i].w, cacti[i].h, SSD1306_WHITE);
  drawDino(DINO_X, (int)dinoY, (millis() / 120) % 2);
  char b[24];
  snprintf(b, sizeof b, "HI %u  %u", hiScore, (unsigned)dinoScore);
  display.setTextSize(1);
  display.setCursor(SCREEN_W - 6 * strlen(b), 0);
  display.print(b);
  if (!dinoAlive) {
    drawCentered("GAME OVER", 20, 1);
    drawCentered("ketuk untuk ulang", 32, 1);
  }
  display.display();
}

void modeEnter(AppMode m) {
  switch (m) {
    case M_CLOCK: netConnect(); break;
    case M_TIMER: timerReset(); break;
    case M_STOPWATCH: swRun = false; swAcc = 0; swLapN = 0; break;
    case M_WEATHER: wxState = 0; netConnect(); break;
    case M_DINO: dinoReset(); break;
    default: break;
  }
}

void modeLoop(int g) {
  switch (mode) {
    case M_CLOCK: clockLoop(g); break;
    case M_TIMER: timerLoop(g); break;
    case M_STOPWATCH: stopwatchLoop(g); break;
    case M_WEATHER: weatherLoop(g); break;
    case M_DINO: dinoLoop(g); break;
    default: break;
  }
}
