#include <Arduino.h>
#include <TinyGPSPlus.h>
#include <Wire.h>
#include <U8g2lib.h>

// ---------- CONFIG ----------
#define GPS_RX_PIN 16
#define GPS_TX_PIN 17
#define GPS_BAUD   9600
#define SDA_PIN    21
#define SCL_PIN    22

HardwareSerial gpsSerial(2);
TinyGPSPlus gps;
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

enum GPSState { INIT, SEARCHING, LOCKED, NO_SIGNAL };
GPSState gpsState = INIT;

unsigned long lastUpdate = 0;
unsigned long lastAnim = 0;
unsigned long lastScreenSwitch = 0;
int animFrame = 0;
int screenIndex = 0;
const int totalScreens = 4;

// ---------- UTILS ----------
void drawCenteredText(const char* txt, int y, const uint8_t *font) {
  u8g2.setFont(font);
  int w = u8g2.getStrWidth(txt);
  u8g2.setCursor((128 - w) / 2, y);
  u8g2.print(txt);
}

inline void stableClear() {
  u8g2.clearBuffer();
  delayMicroseconds(400);
}

// ---------- CLEAN HEADER ----------
void drawHeader(const char* title) {
  u8g2.setFont(u8g2_font_t0_11b_tf);
  drawCenteredText(title, 11, u8g2_font_t0_11b_tf);
  // subtle thin line separator
  u8g2.drawHLine(20, 13, 88);
}

// ---------- BOOT / STATUS ----------
void drawBootAnimation() {
  stableClear();
  drawCenteredText("INITIALIZING", 22, u8g2_font_t0_11b_tf);
  drawCenteredText("TELEMETRY SYSTEM", 38, u8g2_font_6x12_tr);
  u8g2.drawRFrame(14, 48, 100, 8, 2);
  int progress = (millis() / 40) % 100;
  u8g2.drawBox(14, 48, progress, 8);
  u8g2.sendBuffer();
}

void drawSearching() {
  static const char *spinner[] = {"|", "/", "-", "\\"};
  if (millis() - lastAnim > 200) {
    animFrame = (animFrame + 1) % 4;
    lastAnim = millis();
  }
  stableClear();
  drawHeader("SEARCHING");
  drawCenteredText("ACQUIRING GPS SIGNAL", 32, u8g2_font_6x12_tr);
  drawCenteredText(spinner[animFrame], 48, u8g2_font_logisoso16_tr);
  u8g2.sendBuffer();
}

void drawNoSignal() {
  stableClear();
  drawHeader("NO SIGNAL");
  drawCenteredText("⚠ NO GPS DATA", 30, u8g2_font_6x12_tr);
  drawCenteredText("Check wiring / open sky", 46, u8g2_font_6x10_tr);
  u8g2.sendBuffer();
}

// ---------- TELEMETRY ----------
void drawTelemetryLatLon() {
  stableClear();
  drawHeader("COORDINATES");
  char buf1[40], buf2[40];
  if (gps.location.isValid()) {
    snprintf(buf1, sizeof(buf1), "Lat: %.6f", gps.location.lat());
    snprintf(buf2, sizeof(buf2), "Lon: %.6f", gps.location.lng());
  } else {
    strcpy(buf1, "Lat: ---");
    strcpy(buf2, "Lon: ---");
  }
  drawCenteredText(buf1, 44, u8g2_font_6x12_tr);
  drawCenteredText(buf2, 58, u8g2_font_6x10_tr);
  u8g2.sendBuffer();
}

void drawTelemetryAltitude() {
  stableClear();
  drawHeader("FLIGHT DATA");
  char buf1[32];
  if (gps.altitude.isValid())
    snprintf(buf1, sizeof(buf1), "Altitude: %.1f m", gps.altitude.meters());
  else
    strcpy(buf1, "Altitude: ---");

  drawCenteredText(buf1, 48, u8g2_font_6x12_tr);
  u8g2.sendBuffer();
}

void drawTelemetryTimeIST() {
  stableClear();
  drawHeader("TIME (IST)");
  char buf1[24], buf2[24];
  
  if (gps.time.isValid()) {
    // Convert UTC to IST (UTC +5:30)
    int hour = gps.time.hour();
    int minute = gps.time.minute();
    int second = gps.time.second();
    minute += 30;
    hour += 5;
    if (minute >= 60) { minute -= 60; hour++; }
    if (hour >= 24) hour -= 24;

    snprintf(buf1, sizeof(buf1), "%02d:%02d:%02d", hour, minute, second);
  } else {
    strcpy(buf1, "--:--:--");
  }

  if (gps.date.isValid())
    snprintf(buf2, sizeof(buf2), "%02d/%02d/%04d",
             gps.date.day(), gps.date.month(), gps.date.year());
  else
    strcpy(buf2, "Date: ----/--/----");

  drawCenteredText(buf1, 44, u8g2_font_6x12_tr);
  drawCenteredText(buf2, 60, u8g2_font_6x10_tr);
  u8g2.sendBuffer();
}

// ---------- 2D SATELLITE WITH PANELS + DISH ----------
void drawSatelliteIcon(int cx, int cy) {
  // Central body
  u8g2.drawBox(cx - 6, cy - 5, 12, 10);

  // Left solar panel
  u8g2.drawFrame(cx - 22, cy - 6, 8, 12);
  for (int i = -5; i < 6; i += 4)
    u8g2.drawHLine(cx - 22, cy + i, 8);

  // Right solar panel
  u8g2.drawFrame(cx + 14, cy - 6, 8, 12);
  for (int i = -5; i < 6; i += 4)
    u8g2.drawHLine(cx + 14, cy + i, 8);

  // Connectors between panels and body
  u8g2.drawLine(cx - 14, cy, cx - 10, cy);
  u8g2.drawLine(cx + 10, cy, cx + 14, cy);

  // Dish antenna (saucer + stick)
  u8g2.drawCircle(cx + 2, cy - 9, 4, U8G2_DRAW_ALL);
  u8g2.drawLine(cx, cy - 5, cx + 2, cy - 9);
  u8g2.drawTriangle(cx + 2, cy - 13, cx + 4, cy - 9, cx, cy - 9);
}

void drawSatelliteScreen() {
  stableClear();
  drawHeader("SATELLITES");
  drawSatelliteIcon(64, 33);
  char buf[24];
  snprintf(buf, sizeof(buf), "%d Active", gps.satellites.value());
  drawCenteredText(buf, 58, u8g2_font_6x10_tr);
  u8g2.sendBuffer();
}

// ---------- ROTATION ----------
void drawLockedHUD() {
  if (millis() - lastScreenSwitch > 3500) {
    screenIndex = (screenIndex + 1) % totalScreens;
    lastScreenSwitch = millis();
  }

  switch (screenIndex) {
    case 0: drawTelemetryLatLon(); break;
    case 1: drawTelemetryAltitude(); break;
    case 2: drawTelemetryTimeIST(); break;
    case 3: drawSatelliteScreen(); break;
  }
}

// ---------- MAIN ----------
void setup() {
  Serial.begin(115200);
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  Wire.begin(SDA_PIN, SCL_PIN);
  u8g2.begin();
  gpsState = INIT;
}

void loop() {
  while (gpsSerial.available()) gps.encode(gpsSerial.read());

  bool hasData = gps.charsProcessed() > 10;
  bool hasFix  = gps.location.isValid() && gps.location.age() < 2000;

  switch (gpsState) {
    case INIT:
      drawBootAnimation();
      if (millis() > 3000) gpsState = SEARCHING;
      break;
    case SEARCHING:
      drawSearching();
      if (!hasData && millis() > 8000) gpsState = NO_SIGNAL;
      if (hasFix) {
        gpsState = LOCKED;
        screenIndex = 0;
        lastScreenSwitch = millis();
      }
      break;
    case NO_SIGNAL:
      drawNoSignal();
      if (hasData) gpsState = SEARCHING;
      break;
    case LOCKED:
      drawLockedHUD();
      if (!hasFix && (millis() - lastUpdate > 6000)) gpsState = SEARCHING;
      break;
  }

   // ---------- SERIAL TELEMETRY LOG ----------
  if (millis() - lastUpdate > 2000) {
    lastUpdate = millis();

    // Convert UTC → IST
    int hour = gps.time.hour();
    int minute = gps.time.minute();
    int second = gps.time.second();
    minute += 30;
    hour += 5;
    if (minute >= 60) { minute -= 60; hour++; }
    if (hour >= 24) hour -= 24;

    Serial.println("========== TELEMETRY LOG ==========");
    Serial.printf("State: %d | Fix: %s | Sats: %d\n",
                  gpsState, hasFix ? "YES" : "NO", gps.satellites.value());

    if (gps.location.isValid()) {
      Serial.printf("Latitude:  %.6f\n", gps.location.lat());
      Serial.printf("Longitude: %.6f\n", gps.location.lng());
    } else {
      Serial.println("Latitude:  ---");
      Serial.println("Longitude: ---");
    }

    if (gps.altitude.isValid())
      Serial.printf("Altitude:  %.2f m\n", gps.altitude.meters());
    else
      Serial.println("Altitude:  ---");

    if (gps.date.isValid() && gps.time.isValid()) {
      Serial.printf("Date (IST): %02d/%02d/%04d\n",
                    gps.date.day(), gps.date.month(), gps.date.year());
      Serial.printf("Time (IST): %02d:%02d:%02d\n", hour, minute, second);
    } else {
      Serial.println("Date/Time: ---");
    }
    Serial.println("===================================\n");
  }
}
