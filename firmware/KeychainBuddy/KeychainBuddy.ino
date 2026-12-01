#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <FluxGarage_RoboEyes.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <time.h>
#include "Config.h"

Adafruit_SSD1306 display(SCREEN_W, SCREEN_H, &Wire, -1);
RoboEyes<Adafruit_SSD1306> roboEyes(display);
WiFiManager wm;
Preferences prefs;
Motion motion;

AppState state = S_IDLE;
AppMode mode = M_CLOCK;
int menuIndex = 0;
bool sleeping = false;
unsigned long reactUntil = 0;
int eyePos = 4;

bool touchDown = false;
bool pressEdge = false;

int netState = NET_OFF;
unsigned long netSince = 0;
bool netNoCreds = false;
unsigned long portalDoneAt = 0;

volatile int wxState = 0;
float wxTemp = 0;
int wxCode = 0;

uint16_t hiScore = 0;

const char* const MODE_NAMES[MODE_COUNT] = {"Digital Clock", "Focus Timer", "Stopwatch", "Weather", "Dino Runner"};

bool tick(unsigned long &last, unsigned long ms) {
  unsigned long now = millis();
  if (now - last < ms) return false;
  last = now;
  return true;
}

void setup() {
  setCpuFrequencyMhz(80);
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  pinMode(PIN_TOUCH, INPUT);
  randomSeed(micros());
  buzzerInit();

  display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  display.setRotation(FLIP_DISPLAY ? 2 : 0);
  display.setTextColor(SSD1306_WHITE);
  roboEyes.begin(SCREEN_W, SCREEN_H, 60);
  roboEyes.setAutoblinker(ON, 3, 2);
  eyesReset();

  motionInit();
  prefs.begin("kb", false);
  hiScore = prefs.getUShort("hi", 0);
  WiFi.mode(WIFI_OFF);
  play(MEL_BOOT);
}

void loop() {
  int g = touchUpdate();
  motionUpdate();
  buzzerUpdate();
  if (sleeping) {
    sleepLoop(g);
    return;
  }
  switch (state) {
    case S_IDLE: idleLoop(g); break;
    case S_MENU: menuLoop(g); break;
    case S_MODE: modeLoop(g); break;
    case S_PORTAL: portalLoop(g); break;
  }
}

void enterSleep() {
  sleeping = true;
  display.clearDisplay();
  display.display();
  display.ssd1306_command(SSD1306_DISPLAYOFF);
}

void wakeUp() {
  sleeping = false;
  display.ssd1306_command(SSD1306_DISPLAYON);
  motionResetFaceDown();
  eyesReset();
  play(MEL_WAKE);
}

void sleepLoop(int g) {
  if (g != G_NONE || touchDown || !motion.faceDown) wakeUp();
  else delay(20);
}

void eyesReset() {
  roboEyes.setMood(DEFAULT);
  roboEyes.setHFlicker(OFF, 0);
  roboEyes.setSweat(OFF);
  roboEyes.setCuriosity(OFF);
  roboEyes.setPosition(DEFAULT);
  roboEyes.setIdleMode(ON, 2, 2);
  reactUntil = 0;
  eyePos = 4;
}

void react(int kind) {
  eyesReset();
  unsigned long ms = 1500;
  switch (kind) {
    case R_TAP:
      roboEyes.setMood(HAPPY);
      roboEyes.anim_laugh();
      play(MEL_TAP);
      break;
    case R_MULTI:
      roboEyes.anim_confused();
      play(MEL_CONFUSED);
      ms = 1200;
      break;
    case R_HOLD:
      roboEyes.setMood(HAPPY);
      play(MEL_PURR);
      ms = 2000;
      break;
    case R_SHAKE:
      roboEyes.setMood(ANGRY);
      roboEyes.setHFlicker(ON, 2);
      play(MEL_ALARM);
      break;
    case R_FALL:
      roboEyes.setSweat(ON);
      roboEyes.setCuriosity(ON);
      play(MEL_FALL);
      break;
  }
  reactUntil = millis() + ms;
}

void applyTilt() {
  static const byte POS[9] = {NW, N, NE, W, DEFAULT, E, SW, S, SE};
  int key = (motion.tiltY + 1) * 3 + (motion.tiltX + 1);
  if (key == eyePos) return;
  eyePos = key;
  roboEyes.setPosition(POS[key]);
  roboEyes.setIdleMode(key == 4, 2, 2);
}

void idleLoop(int g) {
  if (motion.faceDown) {
    enterSleep();
    return;
  }
  if (g == 3) {
    openMenu();
    return;
  }
  if (g == 4) {
    portalStart();
    return;
  }
  if (g == 1) react(R_TAP);
  else if (g > 0) react(R_MULTI);
  else if (g == G_HOLD) react(R_HOLD);
  else if (motion.shake) react(R_SHAKE);
  else if (motion.freefall) react(R_FALL);

  if (reactUntil && millis() > reactUntil) eyesReset();
  else if (!reactUntil) applyTilt();
  roboEyes.update();
}

void backToIdle() {
  state = S_IDLE;
  eyesReset();
  motionResetRef();
}

void openMenu() {
  state = S_MENU;
  menuIndex = 0;
  play(MEL_BEEP);
  drawMenu();
}

void menuLoop(int g) {
  static unsigned long last = 0;
  if (g == 1) {
    menuIndex = (menuIndex + 1) % MODE_COUNT;
    play(MEL_BEEP);
  } else if (g == G_HOLD) {
    enterMode((AppMode)menuIndex);
    return;
  } else if (g >= 2) {
    backToIdle();
    return;
  }
  if (g != G_NONE || tick(last, 100)) drawMenu();
}

void enterMode(AppMode m) {
  mode = m;
  state = S_MODE;
  play(MEL_OK);
  modeEnter(m);
}

void exitMode() {
  netOff();
  state = S_MENU;
  drawMenu();
}
