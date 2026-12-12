#include <WiFi.h>
#include <WebServer.h>
#include <U8g2lib.h>

WebServer server(80);

// ===== OLED (NHD-3.12-25664UCW2, SSD1322, 256x64, 4-wire SPI) =====
#define OLED_MOSI  13
#define OLED_SCLK  12
#define OLED_CS    14
#define OLED_DC    27
#define OLED_RESET 26

U8G2_SSD1322_NHD_256X64_F_4W_SW_SPI u8g2(
  U8G2_R2, OLED_SCLK, OLED_MOSI, OLED_CS, OLED_DC, OLED_RESET
);

// ===== Eye layout on 256x64 display =====
#define EL_X   80   // left  eye centre X
#define ER_X  176   // right eye centre X
#define E_Y    32   // eye centre Y

#define E_SZ   36   // square eye size (normal/attack/estop)
#define E_PR    9   // square eye pupil radius
#define D_R    22   // duck eye radius (big round)
#define D_PR    7   // duck eye pupil radius (small/beady)
#define S_R    18   // sleep eye radius
#define HI_R    3   // highlight radius

// ===== Robot / eye state =====
static bool  robotArmed     = false;
static bool  eyeDuck        = false;
static bool  eyeAttack      = false;
static unsigned long attackExprEnd = 0;

// Eye animation vars
static bool  eyeBlinking   = false;
static unsigned long eyeBlinkEnd  = 0;
static int   eyePupilX     = 0;
static int   eyePupilY     = 0;
static int   eyeLookTgt    = 0;
static int   eyeBounce     = 0;
static unsigned long eyeNextBlink = 0;
static unsigned long eyeNextLook  = 0;
static unsigned long eyeNextDraw  = 0;

// ===== Wi-Fi AP =====
const char* AP_SSID = "BRAT_ROBOT";
const char* AP_PASS = "12345678";

// ===== UART to Mega =====
static const int ESP_RX_PIN = 16;  // RX2
static const int ESP_TX_PIN = 17;  // TX2

HardwareSerial Link(2);

// ===== UI state mirror =====
int uiSpeed = 130;
int uiGait  = 100;
const char* uiState  = "IDLE";
bool        uiNeutral = false;

// modules capteur + audio (miroir de la Mega)
int  uiDist    = -1;     // distance recue de la Mega (D:xx), -1 = pas de mesure
int  uiThresh  = 40;     // seuil d'arret en cm
int  uiVolume  = 20;     // volume DFPlayer 0-30
bool uiSensor  = false;  // capteur actif ou non

// ===== Helpers =====
void sendToMegaLine(const String& line) {
  Link.print(line);
  Link.print("\n");
  Serial.print("[->MEGA] ");
  Serial.println(line);
}

String jsonStatus() {
  String s = "{";
  s += "\"state\":\"";  s += uiState;         s += "\",";
  s += "\"speed\":";    s += String(uiSpeed); s += ",";
  s += "\"gait\":";     s += String(uiGait);  s += ",";
  s += "\"neutral\":";  s += uiNeutral ? "true" : "false"; s += ",";
  s += "\"armed\":";    s += robotArmed ? "true" : "false"; s += ",";
  s += "\"dist\":";     s += String(uiDist);   s += ",";
  s += "\"distThresh\":"; s += String(uiThresh); s += ",";
  s += "\"volume\":";   s += String(uiVolume); s += ",";
  s += "\"sensor\":";   s += uiSensor ? "true" : "false";
  s += "}";
  return s;
}

// ===== Read real state back from Mega =====
String linkBuf = "";

void readMegaStatus() {
  while (Link.available()) {
    char c = (char)Link.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (linkBuf.startsWith("M:")) {
        String payload = linkBuf.substring(2);
        int comma = payload.indexOf(',');
        if (comma >= 0) {
          String st = payload.substring(0, comma);
          uiNeutral = (payload.substring(comma + 1).toInt() == 1);
          if      (st == "IDLE")     uiState = "IDLE";
          else if (st == "WALKING")  uiState = "WALKING";
          else if (st == "STOPPING") uiState = "STOPPING";
          else if (st == "ESTOP")    uiState = "ESTOP";
          Serial.print("[<-MEGA] "); Serial.println(linkBuf);
        }
      }
      // distance du capteur : D:42
      else if (linkBuf.startsWith("D:")) {
        uiDist = linkBuf.substring(2).toInt();
      }
      linkBuf = "";
    } else {
      if (linkBuf.length() < 40) linkBuf += c;
    }
  }
}

#include "webpage.h"

// ===== HTTP handlers =====
void handleRoot() {
  server.send(200, "text/html", FPSTR(INDEX_HTML));
}

void handleStatus() {
  server.send(200, "application/json", jsonStatus());
}

void handleSet() {
  if (server.hasArg("speed")) {
    int v = server.arg("speed").toInt();
    if (v < 30) v = 30;
    if (v > 180) v = 180;
    uiSpeed = v;
    sendToMegaLine("SPEED=" + String(uiSpeed));
  }
  if (server.hasArg("gait")) {
    int g = server.arg("gait").toInt();
    if (g < 40) g = 40;
    if (g > 120) g = 120;
    uiGait = g;
    sendToMegaLine("GAIT=" + String(uiGait));
  }
  if (server.hasArg("dist")) {
    int d = server.arg("dist").toInt();
    if (d < 10) d = 10;
    if (d > 100) d = 100;
    uiThresh = d;
    sendToMegaLine("DIST=" + String(uiThresh));
  }
  if (server.hasArg("volume")) {
    int v = server.arg("volume").toInt();
    if (v < 0) v = 0;
    if (v > 30) v = 30;
    uiVolume = v;
    sendToMegaLine("VOL=" + String(uiVolume));
  }
  server.send(200, "application/json", jsonStatus());
}

// ===== OLED EYE DRAWING =====

// Square eye: white box + round black pupil + highlight
void drawEyeSquare(int cx, int cy, int px, int py) {
  int half = E_SZ / 2;
  int pX = constrain(cx + px, cx - half + E_PR + 1, cx + half - E_PR - 1);
  int pY = constrain(cy + py, cy - half + E_PR + 1, cy + half - E_PR - 1);
  u8g2.setDrawColor(1);
  u8g2.drawBox(cx - half, cy - half, E_SZ, E_SZ);
  u8g2.setDrawColor(0);
  u8g2.drawDisc(pX, pY, E_PR);
  u8g2.setDrawColor(1);
  u8g2.drawDisc(pX - 3, pY - 3, HI_R);
}

// Square eye blink: thin horizontal bar
void drawEyeSquareBlink(int cx, int cy) {
  u8g2.setDrawColor(1);
  u8g2.drawBox(cx - E_SZ / 2, cy - 3, E_SZ, 6);
}

// Angry square eye: square + V-brow above
// isLeft=true → brow slants down toward centre
void drawEyeSquareAngry(int cx, int cy, int px, int py, bool isLeft) {
  drawEyeSquare(cx, cy, px, py);
  int half   = E_SZ / 2;
  int innerX = isLeft ? (cx + half - 2) : (cx - half + 2);
  int outerX = isLeft ? (cx - half + 4) : (cx + half - 4);
  int baseY  = cy - half - 2;
  u8g2.setDrawColor(1);
  for (int t = 0; t < 3; t++)
    u8g2.drawLine(innerX, baseY + t, outerX, baseY + 10 + t);
}

// Thick white X on black background — for attack/headbutt
void drawEyeAttackX(int cx, int cy) {
  int s = E_SZ / 2 - 2;  // arm length
  u8g2.setDrawColor(1);
  for (int t = -3; t <= 3; t++) {
    u8g2.drawLine(cx - s, cy - s + t, cx + s, cy + s + t);
    u8g2.drawLine(cx + s, cy - s + t, cx - s, cy + s + t);
  }
}

// Square X-eye for ESTOP
void drawEyeSquareX(int cx, int cy) {
  int half = E_SZ / 2;
  u8g2.setDrawColor(1);
  u8g2.drawBox(cx - half, cy - half, E_SZ, E_SZ);
  u8g2.setDrawColor(0);
  int s = half - 4;
  for (int t = -1; t <= 1; t++) {
    u8g2.drawLine(cx - s + t, cy - s, cx + s + t, cy + s);
    u8g2.drawLine(cx + s + t, cy - s, cx - s + t, cy + s);
  }
}

// Big duck eye: tall vertical oval + small beady pupil + highlight
void drawEyeDuck(int cx, int cy) {
  u8g2.setDrawColor(1);
  u8g2.drawFilledEllipse(cx, cy, 14, 22, U8G2_DRAW_ALL);
  u8g2.setDrawColor(0);
  u8g2.drawDisc(cx + 2, cy + 4, D_PR);
  u8g2.setDrawColor(1);
  u8g2.drawDisc(cx - 3, cy - 5, HI_R);
}

// Sleeping eye: flat lid (box) + inner corner droop (right triangle) + pupil peeking out
void drawEyeSleep(int cx, int cy) {
  bool isLeft    = (cx < 128);
  int  half      = E_SZ / 2;
  int  flatBotY  = cy + 3;   // straight lid bottom (outer side, +15% more shut)
  int  droopBotY = cy + 11;  // inner corner droops lower
  int  innerX    = isLeft ? cx + half : cx - half;

  u8g2.setDrawColor(1);
  u8g2.drawBox(cx - half, cy - half, E_SZ, E_SZ);          // full white square
  u8g2.setDrawColor(0);
  u8g2.drawBox(cx - half, cy - half, E_SZ, flatBotY - (cy - half) + 1); // flat lid
  u8g2.drawTriangle(cx, flatBotY, innerX, flatBotY, innerX, droopBotY); // inner droop
  u8g2.drawDisc(cx, cy + 13, 4);                            // pupil peeking out
  u8g2.setDrawColor(1);
}

// ===== OLED UPDATE (non-blocking, ~25 fps) =====
void updateOLED() {
  unsigned long now = millis();
  if (now < eyeNextDraw) return;
  eyeNextDraw = now + 40;

  bool estop   = (strcmp(uiState, "ESTOP")   == 0);
  bool walking = (strcmp(uiState, "WALKING") == 0);

  // Expire attack expression after 4.5 s
  if (eyeAttack && now >= attackExprEnd) eyeAttack = false;

  u8g2.clearBuffer();

  // ── Unarmed: sleeping + Zzz ───────────────────────────
  if (!robotArmed) {
    drawEyeSleep(EL_X, E_Y);
    drawEyeSleep(ER_X, E_Y);
    u8g2.setFont(u8g2_font_ncenB08_tr);
    u8g2.drawStr(200, 24, "z");
    u8g2.drawStr(212, 14, "z");
    u8g2.drawStr(223,  4, "Z");
    u8g2.sendBuffer();
    return;
  }

  // ── ESTOP: square X eyes ──────────────────────────────
  if (estop) {
    drawEyeSquareX(EL_X, E_Y);
    drawEyeSquareX(ER_X, E_Y);
    u8g2.sendBuffer();
    return;
  }

  // ── Duck: big round beady eyes (static) ───────────────
  if (eyeDuck && !eyeAttack) {
    drawEyeDuck(EL_X, E_Y);
    drawEyeDuck(ER_X, E_Y);
    u8g2.sendBuffer();
    return;
  }

  // ── Blink (suppressed during attack) ──────────────────
  if (!eyeAttack) {
    if (!eyeBlinking && now >= eyeNextBlink) {
      eyeBlinking  = true;
      eyeBlinkEnd  = now + 150;
      eyeNextBlink = now + (unsigned long)random(2500, 5500);
    }
    if (eyeBlinking && now >= eyeBlinkEnd) eyeBlinking = false;
  } else {
    eyeBlinking = false;
  }

  // ── Walking bounce ─────────────────────────────────────
  if (walking) {
    eyeBounce = (eyeBounce + 1) % 16;
    eyePupilY = (eyeBounce < 8) ? -3 : 2;
  } else {
    eyePupilY = 0;
    eyeBounce = 0;
  }

  // ── Look around (idle, not mid-blink) ──────────────────
  if (!walking && !eyeAttack && !eyeBlinking && now >= eyeNextLook) {
    int r = random(4);
    eyeLookTgt  = (r == 0) ? 8 : (r == 1) ? -8 : 0;
    eyeNextLook = now + (unsigned long)random(1800, 4500);
  }
  if      (eyePupilX < eyeLookTgt) eyePupilX++;
  else if (eyePupilX > eyeLookTgt) eyePupilX--;

  // ── Draw expression ────────────────────────────────────
  if (eyeBlinking) {
    drawEyeSquareBlink(EL_X, E_Y);
    drawEyeSquareBlink(ER_X, E_Y);
  } else if (eyeAttack) {
    drawEyeAttackX(EL_X, E_Y);
    drawEyeAttackX(ER_X, E_Y);
  } else {
    drawEyeSquare(EL_X, E_Y, eyePupilX, eyePupilY);
    drawEyeSquare(ER_X, E_Y, eyePupilX, eyePupilY);
  }

  u8g2.sendBuffer();
}

void handleCmd() {
  String c = server.arg("c");
  c.toLowerCase();

  if (c == "start") {
    uiState    = "IDLE";
    robotArmed = true;
    eyeDuck    = false;
    eyeAttack  = false;
    eyePupilX  = 0;
    sendToMegaLine("START");
  } else if (c == "end") {
    uiState    = "IDLE";
    robotArmed = false;
    eyeDuck    = false;
    eyeAttack  = false;
    sendToMegaLine("END");
  } else if (c == "walk" || c.startsWith("walk=")) {
    uiState = "WALKING";
    if (c.startsWith("walk=")) {
      sendToMegaLine("WALK=" + c.substring(5));
    } else {
      sendToMegaLine("WALK");
    }
  } else if (c == "stop") {
    uiState = "STOPPING";
    sendToMegaLine("STOP");
  } else if (c == "neutral") {
    uiState = "IDLE";
    eyeDuck  = false;
    sendToMegaLine("NEUTRAL");
  } else if (c == "estop") {
    uiState = "ESTOP";
    sendToMegaLine("ESTOP");
  } else if (c == "reset") {
    uiState    = "IDLE";
    robotArmed = true;
    eyeAttack  = false;
    sendToMegaLine("RESET");
  } else if (c == "duck") {
    eyeDuck   = true;
    eyeAttack = false;
    sendToMegaLine("DUCK");
  } else if (c == "attack") {
    eyeAttack     = true;
    eyeDuck       = false;
    attackExprEnd = millis() + 4500;
    sendToMegaLine("ATTACK");
  } else if (c == "duckattack") {
    eyeAttack     = true;
    eyeDuck       = true;   // returns to duck after attack expires
    attackExprEnd = millis() + 4500;
    sendToMegaLine("DUCKATTACK");
  } else if (c == "quack") {
    sendToMegaLine("QUACK");
  } else if (c == "sensoron") {
    uiSensor = true;
    sendToMegaLine("SENSOR=1");
  } else if (c == "sensoroff") {
    uiSensor = false;
    uiDist   = -1;
    sendToMegaLine("SENSOR=0");
  }

  server.send(200, "application/json", jsonStatus());
}

void setup() {
  Serial.begin(115200);
  delay(200);

  // UART to Mega — init BEFORE OLED so GPIO matrix is set first
  Link.begin(115200, SERIAL_8N1, ESP_RX_PIN, ESP_TX_PIN);
  Serial.println("ESP32 starting AP + Web UI...");
  Serial.println("UART link (Serial2): RX2=GPIO16, TX2=GPIO17");

  // OLED
  u8g2.begin();
  u8g2.clearBuffer();
  u8g2.sendBuffer();
  eyeNextBlink = millis() + random(2000, 4000);

  // Wi-Fi AP
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);

  IPAddress ip = WiFi.softAPIP();
  Serial.print("AP IP: ");
  Serial.println(ip);

  // Web routes
  server.on("/", handleRoot);
  server.on("/status", handleStatus);
  server.on("/set", handleSet);
  server.on("/cmd", handleCmd);
  server.begin();

  uiState = "IDLE";
}

void loop() {
  server.handleClient();
  readMegaStatus();
  updateOLED();
}
