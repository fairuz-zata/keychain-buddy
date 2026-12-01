static void startSntp() {
  configTzTime(NTP_TZ, "pool.ntp.org", "time.google.com");
}

void netConnect() {
  if (WiFi.status() == WL_CONNECTED) {
    netState = NET_UP;
    netSince = millis();
    startSntp();
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  netNoCreds = WiFi.SSID().length() == 0;
  netSince = millis();
  if (netNoCreds) {
    netState = NET_FAIL;
    return;
  }
  WiFi.begin();
  netState = NET_CONNECTING;
}

void netUpdate() {
  if (netState != NET_CONNECTING) return;
  if (WiFi.status() == WL_CONNECTED) {
    netState = NET_UP;
    netSince = millis();
    startSntp();
  } else if (millis() - netSince > NET_TIMEOUT_MS) {
    netState = NET_FAIL;
  }
}

void netOff() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  netState = NET_OFF;
}

static bool parseField(const String &body, const char *key, String &out) {
  int cur = body.indexOf("\"current\":{");
  if (cur < 0) return false;
  int i = body.indexOf(key, cur);
  if (i < 0) return false;
  i += strlen(key);
  int j = i;
  while (j < (int)body.length() && body[j] != ',' && body[j] != '}') j++;
  out = body.substring(i, j);
  return true;
}

static void weatherTask(void *) {
  bool ok = false;
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + String(WX_LAT, 4) +
               "&longitude=" + String(WX_LON, 4) +
               "&current=temperature_2m,weather_code&timezone=Asia%2FJakarta";
  if (http.begin(client, url) && http.GET() == 200) {
    String body = http.getString();
    String t, c;
    if (parseField(body, "\"temperature_2m\":", t) && parseField(body, "\"weather_code\":", c)) {
      wxTemp = t.toFloat();
      wxCode = c.toInt();
      ok = true;
    }
  }
  http.end();
  wxState = ok ? 2 : 3;
  vTaskDelete(NULL);
}

void weatherFetch() {
  if (wxState == 1) return;
  wxState = 1;
  xTaskCreate(weatherTask, "wx", 10240, NULL, 1, NULL);
}

void portalStart() {
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  wm.setConfigPortalBlocking(false);
  wm.setConfigPortalTimeout(PORTAL_TIMEOUT_S);
  wm.startConfigPortal(PORTAL_SSID);
  portalDoneAt = 0;
  state = S_PORTAL;
  play(MEL_OK);
}

void portalLoop(int g) {
  static unsigned long last = 0;
  wm.process();
  unsigned long now = millis();
  bool connected = WiFi.status() == WL_CONNECTED;
  if (!portalDoneAt && connected) {
    portalDoneAt = now;
    play(MEL_DONE);
  }
  bool finished = portalDoneAt ? now - portalDoneAt > 1500
                               : (!wm.getConfigPortalActive() || g == G_HOLD || g >= 2);
  if (finished) {
    wm.stopConfigPortal();
    netOff();
    backToIdle();
    return;
  }
  if (!tick(last, 200)) return;
  display.clearDisplay();
  drawTitle("WIFI SETUP");
  display.setTextSize(1);
  if (connected) {
    drawCentered("Tersambung!", 26, 1);
    drawCentered(WiFi.SSID().c_str(), 38, 1);
  } else {
    display.setCursor(0, 14);
    display.println("1. Sambung ke WiFi:");
    display.print("   ");
    display.println(PORTAL_SSID);
    display.println("2. Buka 192.168.4.1");
    display.println("3. Pilih jaringan");
    display.setCursor(0, 56);
    display.print("2x ketuk: batal");
  }
  display.display();
}
