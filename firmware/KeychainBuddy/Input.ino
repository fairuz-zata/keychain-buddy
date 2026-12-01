void buzzerInit() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_BUZZER, 2000, 8);
#else
  ledcSetup(0, 2000, 8);
  ledcAttachPin(PIN_BUZZER, 0);
#endif
}

void buzzerTone(int f) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWriteTone(PIN_BUZZER, f);
#else
  ledcWriteTone(0, f);
#endif
}

static const Note* melody = nullptr;
static int melodyLen = 0;
static int melodyIdx = 0;
static unsigned long melodyNext = 0;

void playMelody(const Note* m, int n) {
  melody = m;
  melodyLen = n;
  melodyIdx = 0;
  melodyNext = 0;
}

void buzzerUpdate() {
  if (!melody) return;
  unsigned long now = millis();
  if (now < melodyNext) return;
  if (melodyIdx >= melodyLen) {
    buzzerTone(0);
    melody = nullptr;
    return;
  }
  buzzerTone(melody[melodyIdx].f);
  melodyNext = now + melody[melodyIdx].ms;
  melodyIdx++;
}

int touchUpdate() {
  static unsigned long changeAt = 0, pressAt = 0, releaseAt = 0;
  static int taps = 0;
  static bool holdSent = false;
  unsigned long now = millis();
  bool raw = digitalRead(PIN_TOUCH) == HIGH;
  pressEdge = false;

  if (raw != touchDown && now - changeAt >= DEBOUNCE_MS) {
    changeAt = now;
    touchDown = raw;
    if (raw) {
      pressAt = now;
      holdSent = false;
      pressEdge = true;
    } else if (!holdSent) {
      taps++;
      releaseAt = now;
    }
  }
  if (touchDown && !holdSent && now - pressAt >= HOLD_MS) {
    holdSent = true;
    taps = 0;
    return G_HOLD;
  }
  if (!touchDown && taps > 0 && now - releaseAt >= MULTI_MS) {
    int n = taps;
    taps = 0;
    return n;
  }
  return G_NONE;
}
