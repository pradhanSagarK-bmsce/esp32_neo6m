#include <Arduino.h>
#include <TinyGPSPlus.h>
#include <Wire.h>
#include <U8g2lib.h>

// ---------- CONFIG ----------
#define GPS_RX_PIN 16   // Connect to GPS TX
#define GPS_TX_PIN 17   // Connect to GPS RX
#define GPS_BAUD   9600
#define SDA_PIN    21
#define SCL_PIN    22

HardwareSerial gpsSerial(2);
TinyGPSPlus gps;

// ---------- DISPLAY ----------
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

enum GPSState { INIT, SEARCHING, LOCKED, NO_SIGNAL };
GPSState gpsState = INIT;

unsigned long lastUpdate = 0;
unsigned long lastAnim = 0;
unsigned long lastScreenSwitch = 0;
int animFrame = 0;
int screenIndex = 0;
const int totalScreens = 3;

int pulseBrightness = 0;
bool pulseUp = true;

// ---------- UTIL ----------
void drawCentered(const String &text, int y) {
  int w = u8g2.getStrWidth(text.c_str());
  u8g2.setCursor((128 - w) / 2, y);
  u8g2.print(text);
}

// ---------- ANIMATIONS ----------
void drawBootAnimation() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x13B_tf);
  drawCentered("⚙ INITIALIZING", 26);
  drawCentered("TELEMETRY SYSTEM", 44);

  u8g2.drawRFrame(14, 52, 100, 8, 3);
  int progress = (millis() / 25) % 101;
  u8g2.drawBox(14, 52, progress, 8);
  u8g2.sendBuffer();
}

void drawSearching() {
  static const char *spinner[] = {"|", "/", "-", "\\"};
  if (millis() - lastAnim > 200) {
    animFrame = (animFrame + 1) % 4;
    lastAnim = millis();
  }
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_tr);
  drawCentered("🛰 ACQUIRING SIGNAL", 24);
  drawCentered(spinner[animFrame], 40);
  drawCentered("Scanning satellites...", 56);
  u8g2.sendBuffer();
}

void drawNoSignal() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_tr);
  drawCentered("⚠ NO GPS DATA", 30);
  drawCentered("Check wiring / sky view", 50);
  u8g2.sendBuffer();
}

// ---------- HUD CORE ----------
void drawCenteredText(const char* text, int y) {
  int16_t w = u8g2.getUTF8Width(text);
  u8g2.setCursor((128 - w) / 2, y);
  u8g2.print(text);
}

void drawTelemetryScreen(const char* top, const char* bottom) {
  u8g2.clearBuffer();
  delayMicroseconds(400);

  u8g2.setFont(u8g2_font_7x13B_tf);
  drawCenteredText(top, (64 / 2) - 4);

  u8g2.setFont(u8g2_font_6x10_tr);
  drawCenteredText(bottom, 64 - 6);

  // subtle HUD pulse when locked
  if (gpsState == LOCKED) {
    if (pulseUp) pulseBrightness++; else pulseBrightness--;
    if (pulseBrightness > 100 || pulseBrightness < 0) pulseUp = !pulseUp;
    int barWidth = map(pulseBrightness, 0, 100, 10, 118);
    u8g2.drawHLine((128 - barWidth) / 2, 2, barWidth);
  }

  u8g2.sendBuffer();
}

// ---------- TELEMETRY LOGIC ----------
void drawTelemetryLatLon() {
  char top[24], bottom[24];
  if (gps.location.isValid()) {
    sprintf(top, "LAT %.5f", gps.location.lat());
    sprintf(bottom, "LON %.5f", gps.location.lng());
  } else {
    sprintf(top, "LAT ---");
    sprintf(bottom, "LON ---");
  }
  drawTelemetryScreen(top, bottom);
}

void drawTelemetryAltSpeed() {
  char top[24], bottom[24];
  if (gps.altitude.isValid()) sprintf(top, "ALT %.1f m", gps.altitude.meters());
  else sprintf(top, "ALT ---");
  if (gps.speed.isValid()) sprintf(bottom, "SPD %.1f km/h", gps.speed.kmph());
  else sprintf(bottom, "SPD ---");
  drawTelemetryScreen(top, bottom);
}

void drawTelemetryTimeSat() {
  char top[24], bottom[24];
  if (gps.time.isValid())
    sprintf(top, "%02d:%02d:%02d UTC", gps.time.hour(), gps.time.minute(), gps.time.second());
  else sprintf(top, "TIME ---");

  if (gps.satellites.isValid())
    sprintf(bottom, "SAT %d", gps.satellites.value());
  else sprintf(bottom, "SAT ---");
  drawTelemetryScreen(top, bottom);
}

void drawLockedHUD() {
  if (millis() - lastScreenSwitch > 3500) {
    screenIndex = (screenIndex + 1) % totalScreens;
    lastScreenSwitch = millis();
  }

  switch (screenIndex) {
    case 0: drawTelemetryLatLon(); break;
    case 1: drawTelemetryAltSpeed(); break;
    case 2: drawTelemetryTimeSat(); break;
  }
}

// ---------- MAIN ----------
void setup() {
  Serial.begin(115200);
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  u8g2.begin();
  u8g2.setFontMode(1);
  u8g2.setDrawColor(1);
  gpsState = INIT;
  Serial.println("Booting Spacecraft HUD Telemetry...");
}

void loop() {
  // feed GPS
  while (gpsSerial.available()) gps.encode(gpsSerial.read());

  bool hasData = gps.charsProcessed() > 10;
  bool hasFix  = gps.location.isValid() && gps.location.age() < 2000;

  // ---------- State Machine ----------
  switch (gpsState) {
    case INIT:
      drawBootAnimation();
      if (millis() > 3000) gpsState = SEARCHING;
      break;

    case SEARCHING:
      drawSearching();
      if (!hasData && millis() > 8000) gpsState = NO_SIGNAL;
      if (hasFix) gpsState = LOCKED;
      break;

    case NO_SIGNAL:
      drawNoSignal();
      if (hasData) gpsState = SEARCHING;
      break;

    case LOCKED:
      drawLockedHUD();
      if (!hasFix && millis() - lastUpdate > 6000) gpsState = SEARCHING;
      break;
  }

  // ---------- Serial Debug ----------
  if (millis() - lastUpdate > 2000) {
    lastUpdate = millis();
    Serial.printf("State: %d | Fix: %s | Sats: %d\n",
                  gpsState,
                  hasFix ? "YES" : "NO",
                  gps.satellites.value());
    if (hasFix)
      Serial.printf("Lat: %.6f  Lon: %.6f  Alt: %.1f  Spd: %.1f\n",
                    gps.location.lat(),
                    gps.location.lng(),
                    gps.altitude.meters(),
                    gps.speed.kmph());
  }
}
