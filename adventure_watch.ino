/*
  Adventure watch for ESP32-S3 N16R8
  On the clock: turn or press = menu
  In the menu:  turn = move, press = open
  Everywhere:   hold 1 second = go back
*/
#include <Wire.h>
#include <Preferences.h>
#include <U8g2lib.h>
#include <RTClib.h>
#include <TinyGPSPlus.h>
#include <BLEDevice.h>
#include <BLEServer.h>


// change 1 to -1 if tilting moves the wrong way
const int TILT_X = 1, TILT_Y = 1;

const int GPS_RX = 17, GPS_TX = 18, ENC_CLK = 4, ENC_DT = 5, ENC_SW = 6;
const int BUZZER = 7, RGB_PIN = 48, MPU = 0x69;

U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
RTC_DS3231 rtc;
TinyGPSPlus gps;
Preferences prefs;

const char *ITEMS[] = {"Snake", "Pong", "Car Dodge", "Reaction", "Alarm",
  "Stopwatch", "Timer", "Set Time", "Steps", "GPS Speed", "Trip", "My Map",
  "World Clock", "Level", "Counter", "Dice", "Coin Toss", "Torch", "Disco",
  "SOS Light", "Screen Flip", "3D Cube", "Music", "Space Flight", "High Scores", "GPS Info", "Compass", "Flappy 3D", "Controls", "Tilt Ball", "Speedometer", "Breathe", "GPS Finder", "Calendar", "Focus 25", "Magic Ball", "Water", "Sync Time", "Moon Phase", "Metronome", "Tilt Setup", "Tilt Maze", "Find Phone", "Save Place", "Settings", "My Note", "Arrow Guide", "SOS Screen", "Treasure Hunt", "Habits", "Watch Face", "My Pet"};
enum { SNAKE, PONG, DODGE, REACT, ALARM, STOPW, TIMER, SETTIME, STEPS, SPEED,
  TRIP, HOME, WORLD, LEVEL, COUNTER, DICE, COIN, TORCH, DISCO, SOS, FLIP, CUBE, MUSIC, SPACE, SCORES, GPSINFO, COMPASS, FLAPPY, CTRL, BALL, SPEEDO, BREATHE, GPSFIND, CALENDAR, FOCUS, MAGIC, WATER, SYNC, MOON, METRO, TILTSET, MAZE, PHONE, PLACES, SETTINGS, NOTE, ARROW, HELP, HUNT, HABIT, FACE, PET, COUNT };
const int SHOW[] = {SPACE, DODGE, FLAPPY, SNAKE, BALL, MAZE, SCORES, MUSIC, GPSFIND,
                    HOME, ARROW, PLACES, WORLD, NOTE, SETTINGS, SYNC, ALARM, STOPW, TIMER, FACE, PET, HABIT, HUNT, HELP, PHONE, TILTSET};
const int SHOWN = sizeof(SHOW) / sizeof(SHOW[0]);
const int CLOCK = -2, MENU = -1;

int app = CLOCK, sel = 0, step_ = 0, valH, valM, alarmH, alarmM, lastDay = -1;
bool rtcOk, alarmOn, ringing = false, manual = false, over = false;
int light = 0, steps = 0, counter = 0, city = 0, dice = 1, orient, timerMin = 1;
bool heads = true, swRun = false, tmRun = false;
unsigned long swStart, swSaved = 0, tmEnd, tick, goTime, reaction = 0;
uint32_t baseUnix; unsigned long baseMs;
double trip = 0, lastLat = 0, lastLng = 0, homeLat, homeLng;
float tiltX = 0, tiltY = 0, tiltZ = 1;
float zeroRoll = 0, zeroPitch = 0, slide = 0;
unsigned long openedAt = 0, overAt = 0;
volatile int turns = 0;

float baseTX, baseTY;
int best[COUNT] = {0};
float ballX, ballY, goalX, goalY, topSpeed = 0;
unsigned long ballStart = 0;
float raw[3] = {0, 0, 1}, level[3];
int axisX = 1, axisY = 0, signX = 1, signY = 1;
uint8_t wall[16][6];                  // 1 = wall on right, 2 = wall below
float mazeX, mazeY;
unsigned long phoneUntil = 0;
const char *PLACE[] = {"Home", "School", "Friend"};
double placeLat[3], placeLng[3];
int place = 0, setting = 0, bright = 2, played = 0, bestMaze = 0;
String owner, memo;
unsigned long mazeStart = 0, savedAt = 0;
const char *HABITS[] = {"Reading", "Exercise", "Study"};
const char *FACES[] = {"Digital", "Analog", "Blueberry"};
int habit = 0, streak[3], face = 0, happy = 60, clearClicks = 0;
long habitDay[3];
double goldLat = 0, goldLng = 0;
bool sosOn = false;
unsigned long shakeAt = 0, feedAt = 0;
bool gpsOn = true, beating = false;
unsigned long gpsSince = 0, focusEnd = 0, syncedAt = 0;
int monthShift = 0, answer = 0, bpmSet = 100;
const char *ANSWERS[] = {"Yes!", "No", "Maybe", "Ask again", "For sure", "Not now"};
String message;
unsigned long messageAt = 0, findUntil = 0;
int ledR = 0, ledG = 0, ledB = 0;
bool netOk = false;
float shipX = 0, shipY = 0, rockX, rockY, rockZ;
int last_ = 0, zoom = 2, song = 0, note = -1, trailN = 0;
double trailLat[60], trailLng[60];
const int ZOOM[] = {50, 100, 250, 500, 1000, 5000};   // map radius, metres
const int SONG_COUNT = 15;
const char *SONGS[] = {"Happy Birthday", "Jingle Bells", "Fur Elise", "Ode to Joy",
  "Twinkle Twinkle", "Mary's Lamb", "Frere Jacques", "London Bridge",
  "Row Your Boat", "Merry Christmas", "Old MacDonald", "Yankee Doodle",
  "Silent Night", "Amazing Grace", "When the Saints"};
const char *TUNE[] = {
 "G1G1A2G2c2B4G1G1A2G2d2c4G1G1g2e2c2B2A4f1f1e2c2d2c4",
 "_G2E2D2C2_G6_G1_G1_G2E2D2C2_A8_A2F2E2D2_B8G2G2F2D2E8"
 "E2E2E4E2E2E4E2G2C3D1E8F2F2F3F1F2E2E2E1E1E2D2D2E2D4G4"
 "E2E2E4E2E2E4E2G2C3D1E8F2F2F3F1F2E2E2E1E1G2G2F2D2C8",
 "e1d#1e1d#1e1B1d1c1A3.1C1E1A1B3.1E1G#1B1c3.1E1e1d#1e1d#1e1B1d1c1A3.1C1E1A1B3.1E1c1B1A4",
 "E2E2F2G2G2F2E2D2C2C2D2E2E3D1D4E2E2F2G2G2F2E2D2C2C2D2E2D3C1C4"
 "D2D2E2C2D2E1F1E2C2D2E1F1E2D2C2D2_G4E2E2F2G2G2F2E2D2C2C2D2E2D3C1C4",
 "C2C2G2G2A2A2G4F2F2E2E2D2D2C4G2G2F2F2E2E2D4G2G2F2F2E2E2D4C2C2G2G2A2A2G4F2F2E2E2D2D2C4",
 "E2D2C2D2E2E2E4D2D2D4E2G2G4E2D2C2D2E2E2E2E2D2D2E2D2C8",
 "C2D2E2C2C2D2E2C2E2F2G4E2F2G4G1A1G1F1E2C2G1A1G1F1E2C2C2_G2C4C2_G2C4",
 "G3A1G2F2E2F2G4D2E2F4E2F2G4G3A1G2F2E2F2G4D4G4E2C6",
 "C3C3C2D1E3E2D1E2F1G6c1c1c1G1G1G1E1E1E1C1C1C1G2F1E2D1C6",
 "_G2C2C1D1C1_B1_A2_A2_A2D2D1E1D1C1_B2_G2_G2E2E1F1E1D1C2_A2_G1_G1_A2D2_B2C4"
 "_G2C2C2C2_B4_B2C2_B2_A2_G4D2E2D1D1C1C1G2_G2_G1_G1_A2D2_B2C4",
 "C2C2C2_G2_A2_A2_G4E2E2D2D2C6_G2C2C2C2_G2_A2_A2_G4E2E2D2D2C6"
 "_G1_G1C2C2C2_G1_G1C2C2C4C1C1C2C1C1C2C1C1C1C1C2C2C2C2C2_G2_A2_A2_G4E2E2D2D2C8",
 "C2C2D2E2C2E2D2_G2C2C2D2E2C4_B4C2C2D2E2F2E2D2C2_B2_G2_A2_B2C4C4"
 "_A3_B1_A2_G2_A2_B2C4_G3_A1_G2_F2_E4_G4_A3_B1_A2_G2_A2_B2C2_A2_G2C2_B2D2C4C4",
 "G3A1G2E6G3A1G2E6d4d2B6c4c2G6A4A2c3B1A2G3A1G2E6A4A2c3B1A2G3A1G2E6d4d2f3d1B2c6e6c2G2E2G3F1D2C8",
 "_G2C4E1C1E4D2C4_A2_G4_G2C4E1C1E4D2G8E2G3E1G1E1C4_G2_A3C1C1_A1_G4_G2C4E1C1E4D2C8",
 "C2E2F2G8C2E2F2G8C2E2F2G4E4C4E4D8E2E2D2C6C2E4G4G2F6E2F2G4E4C4D4C8"};
const char *songPos;

bool timeOk = false, useTilt = false;
float birdY = 30, birdV = 0;
int pipeX = 128, gapY = 30;
// games
int sx[100], sy[100], len, dir, fx, fy, score;
float bx, by, vx, vy;
int pad, lane, carY, carLane;

void IRAM_ATTR onTurn() {
  static uint8_t state = 3;
  static int8_t acc = 0;
  static const int8_t table[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};
  state = ((state << 2) | (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT)) & 15;
  acc += table[state];
  if ((state & 3) == 3) {          // knob has clicked into place
    if (acc >= 3) turns++;
    if (acc <= -3) turns--;
    acc = 0;
  }
}

bool soundOn = true;
void play(int f, int d) { if (soundOn) tone(BUZZER, f, d); }
int wrap(int v, int n) { return ((v % n) + n) % n; }
DateTime nowT() { return DateTime(baseUnix + (millis() - baseMs) / 1000); }
void setClock(DateTime t) {
  baseUnix = t.unixtime();
  baseMs = millis();
  timeOk = true;
  if (rtcOk) rtc.adjust(t);
}
void applyScreen() {
  const u8g2_cb_t *r[] = {U8G2_R0, U8G2_R2, U8G2_MIRROR};
  oled.setDisplayRotation(r[orient]);
}

void newFood() { fx = random(0, 31); fy = random(0, 13); }

bool isGame(int a) { return (a >= 0 && a <= DODGE) || a == SPACE || a == FLAPPY || a == BALL || a == MAZE; }
void newRock() {                       // aimed near the ship
  rockX = constrain(shipX + random(-20, 21), -45, 45);
  rockY = constrain(shipY + random(-8, 9), -16, 16);
  rockZ = 0;
}
void saveBest() {
  if (score <= best[app]) return;
  best[app] = score;
  prefs.putInt(("hi" + String(app)).c_str(), score);
}

void wheel(int pos, int level) {       // RGB gradient
  pos &= 255;
  int a = pos % 85 * level / 85, b = level - a;
  if (pos < 85) rgbLedWrite(RGB_PIN, b, a, 0);
  else if (pos < 170) rgbLedWrite(RGB_PIN, 0, b, a);
  else rgbLedWrite(RGB_PIN, a, 0, b);
}

void stars(int t) {                    // flying through space
  for (int i = 0; i < 24; i++) {
    int z = 63 - (t + i * 11) % 64;
    int x = 64 + ((i * 37) % 101 - 50) * 16 / (z + 6);
    int y = 32 + ((i * 53) % 61 - 30) * 16 / (z + 6);
    if (x >= 0 && x < 127 && y >= 0 && y < 63)
      oled.drawBox(x, y, z < 16 ? 2 : 1, z < 16 ? 2 : 1);
  }
}

// 3D blueberry: a shaded ball with turning lines, crown and leaf
void berry(int x, int y, int rad, float turn) {
  oled.drawCircle(x, y, rad);
  for (int i = 0; i < 3; i++) {
    int w = fabs(cos(turn + i * PI / 3)) * rad;
    if (w > 1) oled.drawEllipse(x, y, w, rad);
  }
  oled.drawDisc(x - rad / 2, y - rad / 3, max(1, rad / 6));    // shine
  for (int i = 0; i < 5; i++) {                                 // crown
    float a = turn / 3 + i * 2 * PI / 5;
    oled.drawLine(x, y - rad, x + cos(a) * rad / 2, y - rad + sin(a) * rad / 4);
  }
  oled.drawLine(x, y - rad, x + 3, y - rad - 4);
  oled.drawEllipse(x + 9, y - rad - 3, 6, 2);                   // leaf
}

// solid 3D ball, lit from the top left, shaded with dots
void shadedBerry(int cx, int cy, int r) {
  const uint8_t dots[4][4] = {{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
  for (int y = -r; y <= r; y++)
    for (int x = -r; x <= r; x++) {
      int d = x * x + y * y;
      if (d > r * r) continue;
      float z = sqrt((float)(r * r - d));
      float lit = (-x * 0.5 - y * 0.6 + z * 0.62) / r;
      if (lit * 17 > dots[(y + 64) % 4][(x + 64) % 4] + 1) oled.drawPixel(cx + x, cy + y);
    }
  oled.drawCircle(cx, cy, r);
  if (r > 8) {                                   // the berry's little crown
    for (int i = 0; i < 5; i++) {
      float a = i * 2 * PI / 5 - PI / 2;
      oled.setDrawColor(0);
      oled.drawLine(cx - 3, cy - r / 2, cx - 3 + cos(a) * 6, cy - r / 2 + sin(a) * 4);
      oled.setDrawColor(1);
    }
    oled.drawDisc(cx - r / 2, cy - r / 4, 2);     // shine
  }
}

void startup() {
  for (int i = 0; i < 40; i++) {                  // warp speed
    oled.clearBuffer();
    stars(i * 4);
    oled.drawCircle(64, 32, i % 20 * 3);
    oled.sendBuffer();
    wheel(170 + i, i * 3);
    if (i % 10 == 0) play(600 + i * 20, 60);
  }
  float y = -20, v = 0;
  for (int i = 0; i < 50; i++) {                  // the berry drops and bounces
    v += 1.6;
    y += v;
    if (y > 30) { y = 30; v = -v * 0.6; if (v < -2) play(900, 40); }
    oled.clearBuffer();
    oled.drawEllipse(64, 50, 6 + y / 3 > 0 ? 6 + y / 3 : 1, 2);
    shadedBerry(64, y, 17);
    oled.sendBuffer();
  }
  oled.setFont(u8g2_font_7x13B_tr);
  for (int i = 0; i <= 30; i++) {                 // leaves unfold, name rises
    oled.clearBuffer();
    int leaf = i / 2;
    oled.drawEllipse(64 - 18 - leaf, 20, leaf + 1, leaf / 3 + 1);
    oled.drawEllipse(64 + 18 + leaf, 20, leaf + 1, leaf / 3 + 1);
    oled.drawHLine(64 - 18 - leaf * 2, 20, leaf * 2);
    oled.drawHLine(64 + 18, 20, leaf * 2);
    shadedBerry(64, 25, 17);
    for (int k = 0; k < 6; k++) {                 // sparkles
      float a = k * PI / 3 + i / 8.0;
      oled.drawPixel(64 + cos(a) * (22 + i % 8), 25 + sin(a) * (20 + i % 8));
    }
    center("Bloomberry OS", max(60, 78 - i));
    oled.sendBuffer();
    wheel(170 + i * 3, 120);
    if (i % 10 == 0) play(1000 + i * 40, 120);
    delay(40);
  }
  delay(900);
  rgbLedWrite(RGB_PIN, 0, 0, 0);
}

void newGoal() { goalX = random(10, 118); goalY = random(20, 56); }

// carve a new random maze, 16 x 6 squares
void newMaze() {
  bool seen[16][6] = {};
  int stack[96], top = 0;
  for (int x = 0; x < 16; x++)
    for (int y = 0; y < 6; y++) wall[x][y] = 3;
  seen[0][0] = true;
  stack[top++] = 0;
  while (top) {
    int x = stack[top - 1] % 16, y = stack[top - 1] / 16;
    int next[4], n = 0;
    if (x < 15 && !seen[x + 1][y]) next[n++] = 0;
    if (y < 5 && !seen[x][y + 1]) next[n++] = 1;
    if (x > 0 && !seen[x - 1][y]) next[n++] = 2;
    if (y > 0 && !seen[x][y - 1]) next[n++] = 3;
    if (!n) { top--; continue; }
    int d = next[random(n)];
    int nx = x + (d == 0) - (d == 2), ny = y + (d == 1) - (d == 3);
    if (d == 0) wall[x][y] &= ~1;
    if (d == 1) wall[x][y] &= ~2;
    if (d == 2) wall[nx][ny] &= ~1;
    if (d == 3) wall[nx][ny] &= ~2;
    seen[nx][ny] = true;
    stack[top++] = ny * 16 + nx;
  }
  mazeX = 4;
  mazeY = 4;
}

void startGame() {
  prefs.putInt("played", ++played);
  mazeStart = millis();
  if (app == MAZE) { newMaze(); ballStart = millis(); }
  if (app == BALL) { ballX = 64; ballY = 38; newGoal(); ballStart = millis(); }
  over = false;
  score = 0;
  baseTX = tiltX; baseTY = tiltY;
  if (app == SNAKE) {
    len = 4; dir = 0;
    for (int i = 0; i < len; i++) { sx[i] = 10 - i; sy[i] = 6; }
    newFood();
  }
  if (app == PONG) { bx = 64; by = 20; vx = 3; vy = 2; pad = 50; }
  if (app == DODGE) { lane = 1; carLane = random(3); carY = 10; }
  if (app == SPACE) { shipX = shipY = 0; newRock(); }
  if (app == FLAPPY) { birdY = 30; birdV = 0; pipeX = 128; gapY = 34; }
}

void openApp(int a) {
  app = a;
  step_ = 0;
  openedAt = millis();
  zeroRoll = atan2(tiltX, tiltZ);
  zeroPitch = atan2(tiltY, tiltZ);
  if (isGame(a)) startGame();
  if (a == ALARM) { valH = alarmH; valM = alarmM; }
  if (a == SETTIME) { valH = nowT().hour(); valM = nowT().minute(); }
}

void setGps(bool on) {
  gpsOn = on;
  gpsSince = millis();
  if (!on) gps = TinyGPSPlus();       // forget old readings
}

bool syncFromGps() {
  if (!gps.location.isValid() || !gps.time.isValid() || gps.time.age() > 1500
      || gps.date.year() < 2026) return false;
  DateTime utc(gps.date.year(), gps.date.month(), gps.date.day(),
               gps.time.hour(), gps.time.minute(), gps.time.second());
  setClock(utc + TimeSpan(0, 5, 30, 0));
  netOk = true;
  syncedAt = millis();
  play(3000, 150);
  return true;
}

// which sensor direction changed most since "level"?
bool learn(int &axis, int &sign, int skip) {
  int best_ = -1;
  float most = 0.25;                     // must tilt clearly
  for (int i = 0; i < 3; i++)
    if (i != skip && fabs(raw[i] - level[i]) > most) {
      most = fabs(raw[i] - level[i]);
      best_ = i;
    }
  if (best_ < 0) return false;
  axis = best_;
  sign = raw[best_] > level[best_] ? 1 : -1;
  return true;
}

void tiltSetupPress() {
  if (step_ == 0) {
    for (int i = 0; i < 3; i++) level[i] = raw[i];
    step_ = 1;
  } else if (step_ == 1) {
    if (learn(axisX, signX, -1)) step_ = 2;
  } else if (step_ == 2) {
    if (learn(axisY, signY, axisX)) {
      step_ = 3;
      prefs.putInt("ax", axisX);
      prefs.putInt("ay", axisY);
      prefs.putInt("sx", signX);
      prefs.putInt("sy", signY);
    }
  } else app = MENU;
}

void applyBright() {
  const int level[] = {1, 90, 255};
  oled.setContrast(level[bright]);
}

void savePlace() {
  if (!gps.location.isValid()) return;
  placeLat[place] = gps.location.lat();
  placeLng[place] = gps.location.lng();
  prefs.putDouble(("la" + String(place)).c_str(), placeLat[place]);
  prefs.putDouble(("ln" + String(place)).c_str(), placeLng[place]);
  savedAt = millis();
  play(3000, 150);
}

long today() { return nowT().unixtime() / 86400; }

void saveTreasure(double la, double ln) {
  goldLat = la;
  goldLng = ln;
  prefs.putDouble("gla", la);
  prefs.putDouble("gln", ln);
}

void extraPress() {
  if (app == HELP) {
    sosOn = !sosOn;
    light = sosOn ? 3 : 0;
  } else if (app == HUNT && goldLat == 0 && gps.location.isValid()) {
    saveTreasure(gps.location.lat(), gps.location.lng());
    play(3000, 200);
  } else if (app == HABIT && timeOk && habitDay[habit] != today()) {
    streak[habit] = habitDay[habit] == today() - 1 ? streak[habit] + 1 : 1;
    habitDay[habit] = today();
    prefs.putInt(("st" + String(habit)).c_str(), streak[habit]);
    prefs.putLong(("hd" + String(habit)).c_str(), habitDay[habit]);
    play(3000, 150);
  } else if (app == PET) {
    happy = min(100, happy + 10);
    feedAt = millis();
    prefs.putInt("happy", happy);
    play(1500, 80);
  }
}

void press() {
  if (app == CLOCK) app = MENU;
  else if (app == MENU) openApp(SHOW[sel]);
  else if (app == GPSFIND) setGps(!gpsOn);
  else if (app == FOCUS) focusEnd = focusEnd ? 0 : millis() + 25 * 60000UL;
  else if (app == MAGIC) answer = random(6);
  else if (app == SYNC) syncFromGps();
  else if (app >= HELP) extraPress();
  else if (app == TILTSET) tiltSetupPress();
  else if (app == PHONE) phoneUntil = millis() < phoneUntil ? 0 : millis() + 15000;
  else if (app == METRO) beating = !beating;
  
  else if (app == MUSIC) { note = note < 0 ? 0 : -1; prefs.putInt("song", song); }
  else if (app == CUBE) openApp(CUBE);       // press = re-centre
  else if (app == FLAPPY && !over) birdV = -3.2;
  else if (isGame(app)) { if (over) startGame(); }
  else if (app == REACT) {
    if (step_ == 0) { step_ = 1; goTime = millis() + 1000 + random(3000); }
    else { reaction = step_ == 2 ? millis() - goTime : 0; step_ = 0; }
  }
  else if (app == ALARM) {
    if (++step_ == 3) {
      alarmH = valH; alarmM = valM;
      prefs.putInt("h", alarmH);
      prefs.putInt("m", alarmM);
      prefs.putBool("on", alarmOn);
      app = MENU;
    }
  }
  else if (app == SETTIME) {
    if (++step_ == 2) {
      DateTime n = nowT();
      setClock(DateTime(n.year(), n.month(), n.day(), valH, valM, 0));
      manual = true;
      app = CLOCK;
    }
  }
  else if (app == STOPW) {
    if (swRun) swSaved += millis() - swStart;
    else swStart = millis();
    swRun = !swRun;
  }
  else if (app == TIMER) { prefs.putInt("tmin", timerMin); tmRun = !tmRun; tmEnd = millis() + timerMin * 60000UL; }
  else if (app == HOME || app == ARROW) place = (place + 1) % 3;
  else if (app == PLACES) savePlace();
  else if (app == SETTINGS) {
    if (setting == 0) { soundOn = !soundOn; prefs.putBool("snd", soundOn); }
    else { bright = (bright + 1) % 3; prefs.putInt("bri", bright); applyBright(); }
  }
  else if (app == COUNTER) counter++;
  else if (app == DICE) dice = random(1, 7);
  else if (app == COIN) heads = random(2);
  else if (app == TORCH || app == DISCO || app == SOS) {
    int m = app == TORCH ? 1 : app == DISCO ? 2 : 3;
    light = light == m ? 0 : m;
  }
}

void turned(int t) {
  if (app == CLOCK) app = MENU;
  else if (app == MENU) { sel = wrap(sel + t, SHOWN); slide = t > 0 ? 16 : -16; }
  else if (app == CALENDAR) monthShift = constrain(monthShift + t, -12, 12);
  else if (app == PLACES) place = wrap(place + t, 3);
  else if (app == HABIT) habit = wrap(habit + t, 3);
  else if (app == FACE) { face = wrap(face + t, 3); prefs.putInt("face", face); }
  else if (app == HUNT && goldLat != 0) {       // 3 clicks removes it
    if (++clearClicks >= 3) { saveTreasure(0, 0); clearClicks = 0; }
  }
  else if (app == SETTINGS) setting = wrap(setting + t, 2);
  else if (app == HOME) zoom = constrain(zoom + t, 0, 5);
  else if (app == MUSIC) { song = wrap(song + t, SONG_COUNT); note = -1; }
  else if (app == GPSINFO) step_ = wrap(step_ + t, 3);
  else if (app == CTRL) { useTilt = !useTilt; prefs.putBool("tilt", useTilt); }
  else if (app == SPACE) shipX = constrain(shipX + t * 8, -45, 45);
  else if (app == SNAKE) dir = wrap(dir + (t > 0 ? 1 : -1), 4);
  else if (app == PONG) pad = constrain(pad + t * 14, 0, 100);
  else if (app == DODGE) lane = constrain(lane + (t > 0 ? 1 : -1), 0, 2);
  else if (app == ALARM || app == SETTIME) {
    if (step_ == 0) valH = wrap(valH + t, 24);
    else if (step_ == 1) valM = wrap(valM + t, 60);
    else alarmOn = !alarmOn;
  }
  else if (app == STOPW) { swRun = false; swSaved = 0; }
  else if (app == TIMER && !tmRun) timerMin = constrain(timerMin + t, 1, 99);
  else if (app == STEPS) steps = 0;
  else if (app == TRIP) trip = 0;
  else if (app == WORLD) city = wrap(city + t, 8);
  else if (app == METRO) bpmSet = constrain(bpmSet + t * 5, 40, 220);
  else if (app == COUNTER) counter += t;
  else if (app == FLIP) {
    orient = wrap(orient + t, 3);
    prefs.putInt("rot", orient);
    applyScreen();
  }
}

void readControls() {
  noInterrupts();
  int t = turns;
  turns = 0;
  interrupts();
  if (t) turned(t);

  static bool was = HIGH, held = false;
  static unsigned long changed = 0;
  bool b = digitalRead(ENC_SW);
  if (b != was && millis() - changed > 30) {
    changed = millis();
    was = b;
    if (b == LOW) {
      held = false;
      play(2500, 30);
      if (ringing) { ringing = false; held = true; }
      else if (app == REACT || (app == FLAPPY && !over)) { press(); held = true; }
    } else if (!held) press();
  }
  if (was == LOW && !held && millis() - changed > 1000) {
    held = true;
    note = -1;
    app = (app == MENU) ? CLOCK : MENU;
  }
}

void updateGame() {
  static unsigned long last = 0;
  unsigned long wait = app == SNAKE ? 220 : 50;
  if (over || millis() - openedAt < 400 || millis() - last < wait) return;
  last = millis();
  float tx = (tiltX - baseTX) * TILT_X, ty = (tiltY - baseTY) * TILT_Y;
  if (!useTilt) tx = ty = 0;
  if (useTilt && app == PONG) pad = constrain((int)(50 + tx * 140), 0, 100);
  if (useTilt && app == DODGE) {       // gap stops flickering between lanes
    if (tx < -0.25) lane = 0;
    else if (tx > 0.25) lane = 2;
    else if (fabs(tx) < 0.15) lane = 1;
  }
  if (app == SPACE && fabs(tx) + fabs(ty) > 0.08) {
    shipX = constrain(tx * 110, -45, 45);
    shipY = constrain(ty * 45, -16, 16);
  }
  if (app == SNAKE && max(fabs(tx), fabs(ty)) > 0.2) {
    int want = fabs(tx) > fabs(ty) ? (tx > 0 ? 0 : 2) : (ty > 0 ? 1 : 3);
    if ((want + 2) % 4 != dir) dir = want;     // no reversing
  }
  if (app == SNAKE) {
    int x = sx[0] + (dir == 0) - (dir == 2);
    int y = sy[0] + (dir == 1) - (dir == 3);
    x = wrap(x, 32); y = wrap(y, 13);
    for (int i = 0; i < len - 1; i++) if (sx[i] == x && sy[i] == y) over = true;
    for (int i = len - 1; i > 0; i--) { sx[i] = sx[i-1]; sy[i] = sy[i-1]; }
    sx[0] = x; sy[0] = y;
    if (x == fx && y == fy) {
      if (len < 99) { sx[len] = sx[len-1]; sy[len] = sy[len-1]; len++; }
      score++; play(3000, 40);
      bool onBody = true;
      while (onBody) {
        newFood();
        onBody = false;
        for (int i = 0; i < len; i++) if (sx[i] == fx && sy[i] == fy) onBody = true;
      }
    }
  } else if (app == PONG) {
    bx += vx; by += vy;
    if (bx <= 0 || bx >= 126) vx = -vx;
    if (by <= 12) vy = fabs(vy);
    if (by >= 58 && vy > 0) {
      if (bx >= pad - 2 && bx <= pad + 28) { vy = -vy; score++; play(3000, 30); }
      else over = true;
    }
  } else if (app == SPACE) {
    rockZ += 0.025 + min(score, 30) * 0.001;
    if (rockZ >= 1) {
      if (fabs(rockX - shipX) < 13 && fabs(rockY - shipY) < 10) over = true;
      else { score++; newRock(); }
    }
  } else if (app == MAZE) {             // solve as many as you can in 60 s
    float dx = constrain((tiltX - baseTX) * TILT_X * 7, -2.0f, 2.0f);
    float dy = constrain((tiltY - baseTY) * TILT_Y * 7, -2.0f, 2.0f);
    int cx = mazeX / 8, cy = mazeY / 8;
    float nx = mazeX + dx;
    if (wall[cx][cy] & 1) nx = min(nx, cx * 8 + 5.0f);
    if (cx == 0 || (wall[cx - 1][cy] & 1)) nx = max(nx, cx * 8 + 3.0f);
    mazeX = nx;
    cx = mazeX / 8;
    float ny = mazeY + dy;
    if (wall[cx][cy] & 2) ny = min(ny, cy * 8 + 5.0f);
    if (cy == 0 || (wall[cx][cy - 1] & 2)) ny = max(ny, cy * 8 + 3.0f);
    mazeY = ny;
    if (mazeX >= 120 && mazeY >= 40) {
      int secs = max(1L, (long)((millis() - mazeStart) / 1000));
      if (!bestMaze || secs < bestMaze) { bestMaze = secs; prefs.putInt("fast", secs); }
      mazeStart = millis();
      score++; newMaze(); play(3000, 150);
    }
    if (millis() - ballStart > 60000) over = true;
  } else if (app == BALL) {             // roll into targets for 30 seconds
    ballX = constrain(ballX + (tiltX - baseTX) * TILT_X * 12, 4, 123);
    ballY = constrain(ballY + (tiltY - baseTY) * TILT_Y * 12, 16, 59);
    if (fabs(ballX - goalX) < 6 && fabs(ballY - goalY) < 6) {
      score++;
      newGoal();
      play(3000, 40);
    }
    if (millis() - ballStart > 30000) over = true;
  } else if (app == FLAPPY) {
    birdV += 0.45;
    birdY += birdV;
    pipeX -= 3;
    if (pipeX < -12) { pipeX = 128; gapY = random(28, 46); score++; }
    if (birdY < 14 || birdY > 61) over = true;
    if (pipeX < 34 && pipeX > 14 && fabs(birdY - gapY) > 13) over = true;
  } else {
    carY += 2 + score / 8;
    if (carY > 44 && carY < 64 && carLane == lane) over = true;
    if (carY >= 64) { carY = 10; carLane = random(3); score++; }
  }
  if (over) { overAt = millis(); saveBest(); play(200, 400); }
}

void center(const char *s, int y) {
  oled.drawStr((128 - oled.getStrWidth(s)) / 2, y, s);
}

// spinning wireframe cube
void cube(int cx, int cy, float size, float a, float b) {
  int px[8], py[8];
  for (int i = 0; i < 8; i++) {
    float x = i & 1 ? 1 : -1, y = i & 2 ? 1 : -1, z = i & 4 ? 1 : -1;
    float x2 = x * cos(a) - z * sin(a), z2 = x * sin(a) + z * cos(a);
    float y2 = y * cos(b) - z2 * sin(b), z3 = y * sin(b) + z2 * cos(b);
    float k = size * 3 / (z3 + 4);
    px[i] = cx + x2 * k;
    py[i] = cy + y2 * k;
  }
  for (int i = 0; i < 8; i++)
    for (int bit = 1; bit < 8; bit <<= 1)
      if (!(i & bit)) oled.drawLine(px[i], py[i], px[i | bit], py[i | bit]);
}

void box3d(int x, int y, int w, int h) {
  int d = w / 4 + 1;
  oled.drawFrame(x, y, w, h);
  oled.drawFrame(x + d, y - d, w, h);
  oled.drawLine(x, y, x + d, y - d);
  oled.drawLine(x + w - 1, y, x + w - 1 + d, y - d);
  oled.drawLine(x + w - 1, y + h - 1, x + w - 1 + d, y + h - 1 - d);
}

void house(int x, int y) {
  oled.drawTriangle(x - 5, y - 1, x + 5, y - 1, x, y - 6);
  oled.drawBox(x - 3, y - 1, 7, 6);
}

// north is up, you are in the middle, rings show distance
void drawMap() {
  char t[28];
  snprintf(t, sizeof(t), "Edge = %dm", ZOOM[zoom]);
  oled.drawStr(0, 9, t);
  oled.drawStr(100, 9, "N ^");
  if (!gps.location.isValid()) {
    center(gpsOn ? "Waiting for GPS" : "GPS is OFF", 32);
    center("Go under open sky", 46);
    return;
  }
  double la = gps.location.lat(), ln = gps.location.lng();
  float scale = 24.0 / ZOOM[zoom];
  oled.drawCircle(40, 37, 24);
  oled.drawCircle(40, 37, 12);
  oled.drawTriangle(40, 33, 37, 40, 43, 40);          // you
  for (int i = 0; i < trailN; i++) {                  // where you walked
    double d = TinyGPSPlus::distanceBetween(la, ln, trailLat[i], trailLng[i]) * scale;
    double c = radians(TinyGPSPlus::courseTo(la, ln, trailLat[i], trailLng[i]));
    if (d < 24) oled.drawPixel(40 + d * sin(c), 37 - d * cos(c));
  }
  for (int i = 0; i < 3; i++) {                       // saved places
    if (placeLat[i] == 0) continue;
    double d = TinyGPSPlus::distanceBetween(la, ln, placeLat[i], placeLng[i]) * scale;
    double c = radians(TinyGPSPlus::courseTo(la, ln, placeLat[i], placeLng[i]));
    d = min(d, 22.0);
    char letter[2] = {PLACE[i][0], 0};
    oled.drawStr(37 + d * sin(c), 41 - d * cos(c), letter);
  }
  oled.drawStr(72, 24, PLACE[place]);
  if (placeLat[place] == 0) oled.drawStr(72, 37, "not saved");
  else {
    double m = TinyGPSPlus::distanceBetween(la, ln, placeLat[place], placeLng[place]);
    snprintf(t, sizeof(t), m < 1000 ? "%.0f m" : "%.1f km", m < 1000 ? m : m / 1000);
    oled.drawStr(72, 37, t);
    oled.drawStr(72, 50, TinyGPSPlus::cardinal(
                 TinyGPSPlus::courseTo(la, ln, placeLat[place], placeLng[place])));
  }
  oled.drawStr(72, 63, "Turn:zoom");
}

// car seen from behind: body, roof, rear window, lights, wheels
void car(int x, int y, int w) {
  int h = max(3, w / 3), t = max(2, w / 4);
  oled.drawFrame(x - w / 2, y - h, w, h);
  oled.drawLine(x - w / 2 + 1, y - h, x - w / 4, y - h - t);
  oled.drawLine(x + w / 2 - 2, y - h, x + w / 4, y - h - t);
  oled.drawHLine(x - w / 4, y - h - t, w / 2);
  oled.drawBox(x - w / 2, y, max(2, w / 5), max(2, h / 2));
  oled.drawBox(x + w / 2 - max(2, w / 5), y, max(2, w / 5), max(2, h / 2));
  oled.drawBox(x - w / 2 + 2, y - h + 2, 2, 2);
  oled.drawBox(x + w / 2 - 4, y - h + 2, 2, 2);
}

// lumpy rotating rock with craters
void asteroid(int x, int y, float size, float turn) {
  const float lump[] = {1.0, 0.75, 1.1, 0.9, 1.15, 0.7, 1.05, 0.85, 0.95};
  int px = 0, py = 0;
  for (int i = 0; i <= 9; i++) {
    float a = turn + i * 2 * PI / 9;
    int nx = x + cos(a) * size * lump[i % 9], ny = y + sin(a) * size * lump[i % 9];
    if (i) oled.drawLine(px, py, nx, ny);
    px = nx;
    py = ny;
  }
  if (size > 4) {
    oled.drawCircle(x + cos(turn) * size * 0.4, y + sin(turn) * size * 0.4, size / 5);
    oled.drawDisc(x - cos(turn) * size * 0.3, y - sin(turn) * size * 0.2, size / 8);
  }
}

// starfighter seen from behind, with flickering engines
void ship(int x, int y) {
  oled.drawTriangle(x, y - 7, x - 4, y + 3, x + 4, y + 3);
  oled.drawLine(x - 4, y, x - 15, y + 5);
  oled.drawLine(x - 15, y + 5, x - 4, y + 3);
  oled.drawLine(x + 4, y, x + 15, y + 5);
  oled.drawLine(x + 15, y + 5, x + 4, y + 3);
  oled.drawVLine(x - 15, y + 1, 5);
  oled.drawVLine(x + 15, y + 1, 5);
  oled.setDrawColor(0);
  oled.drawDisc(x, y - 1, 1);
  oled.setDrawColor(1);
  int flame = 2 + random(0, 4);
  oled.drawVLine(x - 2, y + 4, flame);
  oled.drawVLine(x + 2, y + 4, flame);
}

// analogue and blueberry clock faces
void clockFace(DateTime n, int style) {
  char t[12];
  if (style == 1) {
    oled.drawCircle(64, 32, 31);
    for (int i = 0; i < 12; i++) {
      float a = i * PI / 6;
      oled.drawLine(64 + 27 * sin(a), 32 - 27 * cos(a), 64 + 30 * sin(a), 32 - 30 * cos(a));
    }
    float h = (n.hour() % 12 + n.minute() / 60.0) * PI / 6;
    float m = n.minute() * PI / 30, sec = n.second() * PI / 30;
    oled.drawLine(64, 32, 64 + 15 * sin(h), 32 - 15 * cos(h));
    oled.drawLine(65, 32, 65 + 15 * sin(h), 32 - 15 * cos(h));
    oled.drawLine(64, 32, 64 + 23 * sin(m), 32 - 23 * cos(m));
    oled.drawDisc(64 + 27 * sin(sec), 32 - 27 * cos(sec), 1);
    oled.drawDisc(64, 32, 2);
  } else {
    shadedBerry(24, 34, 18);
    snprintf(t, sizeof(t), "%02d:%02d", n.hour(), n.minute());
    oled.setFont(u8g2_font_logisoso24_tr);
    oled.drawStr(50, 44, t);
    oled.setFont(u8g2_font_6x12_tr);
    oled.drawStr(58, 60, "Bloomberry");
  }
}

void drawPet() {
  if (shakeAt && millis() - shakeAt < 1500) happy = 100;
  static unsigned long hungry = 0;
  if (millis() - hungry > 60000) { hungry = millis(); happy = max(0, happy - 2); }
  int y = 34 + ((happy > 50 && (millis() / 300) % 2) ? -2 : 0);
  oled.drawCircle(64, y, 20);
  oled.drawEllipse(73, y - 23, 7, 3);                  // leaf
  oled.drawLine(64, y - 20, 68, y - 23);
  int look = constrain((int)(tiltX * 6), -3, 3);
  for (int side = -1; side <= 1; side += 2) {
    oled.drawCircle(64 + side * 8, y - 5, 5);
    oled.drawDisc(64 + side * 8 + look, y - 5, 2);
  }
  if (millis() - feedAt < 800) oled.drawDisc(64, y + 9, 4);
  else if (happy > 50) oled.drawCircle(64, y + 6, 6, U8G2_DRAW_LOWER_LEFT | U8G2_DRAW_LOWER_RIGHT);
  else if (happy > 20) oled.drawHLine(58, y + 10, 13);
  else oled.drawCircle(64, y + 13, 6, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
  oled.drawFrame(2, 12, 7, 50);                        // happiness bar
  oled.drawBox(2, 62 - happy / 2, 7, happy / 2);
  oled.drawStr(0, 9, "My Pet");
  oled.drawStr(92, 62, "Feed");
}

void draw() {
  char top[24] = "", big[16] = "", small[28] = "";
  oled.clearBuffer();
  oled.setFont(u8g2_font_6x12_tr);

  if (message.length() && millis() - messageAt < 8000) {
    center("MESSAGE", 10);
    for (unsigned i = 0; i < message.length() && i < 60; i += 20)
      oled.drawStr(4, 28 + i / 20 * 13, message.substring(i, i + 20).c_str());
    oled.sendBuffer();
    return;
  }

  if (app == MENU) {
    cube(10, 8, 5, millis() / 600.0, 0.5);
    cube(118, 8, 5, -millis() / 600.0, 0.5);
    char clk[8] = "MENU";
    if (timeOk) snprintf(clk, sizeof(clk), "%02d:%02d", nowT().hour(), nowT().minute());
    center(clk, 11);
    slide *= 0.6;
    int o = slide;
    if (abs(o) < 8) center(ITEMS[SHOW[wrap(sel - 1, SHOWN)]], 25 + o);
    oled.drawFrame(8, 30, 108, 17);             // front of the bar
    oled.drawLine(8, 30, 12, 27);
    oled.drawLine(12, 27, 119, 27);             // top
    oled.drawLine(115, 30, 119, 27);
    oled.drawLine(119, 27, 119, 43);            // side
    oled.drawLine(115, 46, 119, 43);
    center(ITEMS[SHOW[sel]], 43 + o / 2);
    if (abs(o) < 8) center(ITEMS[SHOW[wrap(sel + 1, SHOWN)]], 61 + o);
    int bob = 2 * sin(millis() / 150.0);
    oled.drawTriangle(1 + bob, 34, 1 + bob, 42, 5 + bob, 38);
    oled.sendBuffer();
    return;
  }

  unsigned long age = millis() - openedAt;
  if (app >= 0 && age < 400) {
    cube(64, 32, 3 + age / 12.0, age / 110.0, age / 160.0);
    oled.drawFrame(64 - age / 6, 32 - age / 12, age / 3, age / 6);
    oled.sendBuffer();
    return;
  }

  if (isGame(app)) {
    snprintf(top, sizeof(top), "%s %d  HI %d", ITEMS[app], score, best[app]);
    oled.drawStr(0, 9, top);
    if (app == SNAKE) {
      for (int i = len - 1; i > 0; i--) oled.drawDisc(sx[i] * 4 + 2, 14 + sy[i] * 4, 2);
      int hx = sx[0] * 4 + 2, hy = 14 + sy[0] * 4;
      oled.drawDisc(hx, hy, 3);
      oled.setDrawColor(0);                       // eyes
      oled.drawPixel(hx - 1, hy - 1);
      oled.drawPixel(hx + 1, hy - 1);
      oled.setDrawColor(1);
      if ((millis() / 200) % 2)                   // flicking tongue
        oled.drawLine(hx, hy, hx + (dir == 0) * 6 - (dir == 2) * 6,
                      hy + (dir == 1) * 6 - (dir == 3) * 6);
      oled.drawDisc(fx * 4 + 2, 14 + fy * 4, 2);  // apple
      oled.drawLine(fx * 4 + 2, 12 + fy * 4, fx * 4 + 4, 10 + fy * 4);
    } else if (app == PONG) {
      oled.drawLine(24, 12, 0, 63);     // table seen at an angle
      oled.drawLine(104, 12, 127, 63);
      oled.drawHLine(24, 12, 81);
      int rad = 1 + max(0, (int)by - 12) / 12;
      oled.drawDisc(constrain((int)bx, rad, 127 - rad), (int)by, rad);
      box3d(pad, 59, 28, 4);
    } else if (app == SPACE) {
      stars(millis() / 25);
      float q = rockZ * rockZ;
      asteroid(64 + rockX * q, 36 + rockY * q, 2 + q * 11, millis() / 400.0);
      ship(64 + shipX, 38 + shipY);
    } else if (app == MAZE) {
      oled.drawFrame(0, 12, 128, 49);
      for (int x = 0; x < 16; x++)
        for (int y = 0; y < 6; y++) {
          if (wall[x][y] & 1) oled.drawVLine(min(x * 8 + 8, 127), 12 + y * 8, 9);
          if (wall[x][y] & 2) oled.drawHLine(x * 8, 20 + y * 8, 9);
        }
      oled.drawBox(122, 54, 4, 4);                   // exit
      oled.drawDisc(mazeX, 12 + mazeY, 2);
      oled.setCursor(112, 9);
      oled.print(max(0L, 60L - (long)((millis() - ballStart) / 1000)));
    } else if (app == BALL) {
      oled.drawFrame(0, 12, 128, 52);
      oled.drawLine(0, 12, 6, 18);
      oled.drawLine(127, 12, 121, 18);
      int pulse = 4 + (millis() / 150) % 3;
      oled.drawCircle(goalX, goalY, pulse);
      oled.drawEllipse(ballX + 2, ballY + 4, 4, 1);    // shadow
      oled.drawDisc(ballX, ballY, 3);
      int left = max(0L, 30L - (long)(millis() - ballStart) / 1000);
      oled.setCursor(112, 9);
      oled.print(left);
    } else if (app == FLAPPY) {
      int top = gapY - 13, low = gapY + 13;
      oled.drawFrame(pipeX, 12, 9, max(1, top - 12));      // pipes with caps
      oled.drawBox(pipeX - 2, top - 3, 13, 3);
      oled.drawFrame(pipeX, low, 9, max(1, 64 - low));
      oled.drawBox(pipeX - 2, low, 13, 3);
      oled.drawVLine(pipeX + 2, 12, max(1, top - 15));
      oled.drawVLine(pipeX + 2, low + 3, max(1, 61 - low));
      int y = birdY;
      oled.drawDisc(24, y, 4);
      oled.drawTriangle(28, y - 1, 33, y + 1, 28, y + 3);   // beak
      oled.setDrawColor(0);
      oled.drawBox(25, y - 2, 2, 2);                        // eye
      oled.drawLine(19, y, 23, y + ((millis() / 120) % 2 ? 3 : -2));  // wing
      oled.setDrawColor(1);
    } else {
      oled.drawLine(56, 14, 0, 63);
      oled.drawLine(72, 14, 127, 63);
      oled.drawHLine(0, 14, 128);                  // horizon, sun and hills
      oled.drawDisc(108, 14, 5, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
      oled.drawTriangle(4, 14, 18, 10, 32, 14);
      for (int i = 0; i < 4; i++) {            // moving road stripes
        float q = ((millis() / 4 + i * 100) % 400) / 400.0;
        int y = 14 + q * q * 49, len2 = 1 + q * 6;
        oled.drawLine(62 - q * q * 18, y, 62 - q * q * 20, y + len2);
        oled.drawLine(66 + q * q * 18, y, 66 + q * q * 20, y + len2);
      }
      float q = (carY - 10) / 54.0;
      int w = 4 + q * q * 18;
      car(64 + (carLane - 1) * q * q * 40, 18 + q * q * 36, w + 4);
      car(64 + (lane - 1) * 40, 59, 28);
    }
    unsigned long boom = millis() - overAt;
    if (over && boom < 700) {
      for (int i = 0; i < 12; i++) {
        float ang = i * PI / 6;
        int d = boom / 12 + (i % 3) * 3;
        oled.drawBox(64 + d * cos(ang), 36 + d * sin(ang) * 0.6, 2, 2);
      }
      cube(64, 36, 4 + boom / 60.0, boom / 90.0, boom / 130.0);
    } else if (over) {
      oled.setDrawColor(0); oled.drawBox(10, 20, 108, 28); oled.setDrawColor(1);
      center("GAME OVER", 32);
      center("Press to replay", 45);
    }
    oled.sendBuffer();
    return;
  }

  if (app == CUBE) {
    cube(64, 32, 22, (atan2(tiltX, tiltZ) - zeroRoll) * TILT_X + 0.5,
         (atan2(tiltY, tiltZ) - zeroPitch) * TILT_Y + 0.4);
    oled.sendBuffer();
    return;
  }
  if (app == HOME) { drawMap(); oled.sendBuffer(); return; }

  if (app == SCORES) {
    char title[24];
    snprintf(title, sizeof(title), "PLAYED %d  MAZE %ds", played, bestMaze);
    center(title, 10);
    const int g[] = {SPACE, DODGE, FLAPPY, SNAKE, BALL, MAZE};
    oled.setFont(u8g2_font_5x7_tr);
    for (int i = 0; i < 6; i++) {
      char line[24];
      snprintf(line, sizeof(line), "%-13s %d", ITEMS[g[i]], best[g[i]]);
      oled.drawStr(4, 20 + i * 8, line);
    }
    oled.sendBuffer();
    return;
  }

  if (app == SPEEDO) {                  // dial: 0 to 60 km/h
    float v = gps.location.isValid() ? gps.speed.kmph() : 0;
    float a = PI * (1 - min(v, 60.0f) / 60);
    oled.drawCircle(64, 52, 40, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
    oled.drawCircle(64, 52, 37, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
    for (int i = 0; i <= 6; i++) {
      float t = i * PI / 6;
      oled.drawLine(64 + 33 * cos(t), 52 - 33 * sin(t), 64 + 37 * cos(t), 52 - 37 * sin(t));
    }
    oled.drawLine(64, 52, 64 + 30 * cos(a), 52 - 30 * sin(a));
    oled.drawDisc(64, 52, 3);
    char line[28];
    if (gps.location.isValid())
      snprintf(line, sizeof(line), "%.1f km/h  top %.0f", v, topSpeed);
    else strcpy(line, "Waiting for GPS");
    center(line, 63);
    oled.sendBuffer();
    return;
  }

  if (app == BREATHE) {               // 4 seconds in, 4 seconds out
    unsigned long m = millis() % 8000;
    int size = m < 4000 ? m / 200 : (8000 - m) / 200;
    oled.drawCircle(64, 31, 4 + size);
    oled.drawDisc(64, 31, 2 + size / 2);
    center(m < 4000 ? "Breathe in" : "Breathe out", 63);
    oled.sendBuffer();
    return;
  }

  if (app == GPSFIND) {
    char line[28];
    center("GPS FINDER", 9);
    if (!gpsOn) center("Press to turn ON", 36);
    else {
      oled.drawCircle(28, 36, 18);
      oled.drawCircle(28, 36, 9);
      float a = millis() / 300.0;             // radar sweep
      oled.drawLine(28, 36, 28 + 18 * cos(a), 36 + 18 * sin(a));
      snprintf(line, sizeof(line), "Sats %d", (int)gps.satellites.value());
      oled.drawStr(54, 26, line);
      snprintf(line, sizeof(line), "Time %lus", (millis() - gpsSince) / 1000);
      oled.drawStr(54, 39, line);
      oled.drawStr(54, 52, gps.location.isValid() ? "FOUND!" :
                   gps.charsProcessed() < 10 ? "No data" : "Searching");
      center("Press to turn OFF", 63);
    }
    oled.sendBuffer();
    return;
  }
  if (app == CALENDAR) {
    DateTime d = nowT();
    int mo = d.month() - 1 + monthShift, yr = d.year();
    if (mo < 0) { mo += 12; yr--; }
    if (mo > 11) { mo -= 12; yr++; }
    const char *names[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                           "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const int len_[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int days = len_[mo] + (mo == 1 && yr % 4 == 0);
    char t[16];
    snprintf(t, sizeof(t), "%s %d", names[mo], yr);
    center(t, 9);
    int col = DateTime(yr, mo + 1, 1).dayOfTheWeek(), row = 0;
    oled.setFont(u8g2_font_5x7_tr);
    for (int day = 1; day <= days; day++) {
      snprintf(t, sizeof(t), "%2d", day);
      int x = 2 + col * 18, y = 20 + row * 8;
      oled.drawStr(x, y, t);
      if (!monthShift && day == d.day()) oled.drawFrame(x - 2, y - 8, 15, 10);
      if (++col == 7) { col = 0; row++; }
    }
    oled.sendBuffer();
    return;
  }
  if (app == FOCUS) {
    long left = focusEnd ? (long)(focusEnd - millis()) / 1000 : 1500;
    char t[8];
    snprintf(t, sizeof(t), "%02ld:%02ld", left / 60, left % 60);
    center("FOCUS", 9);
    oled.setFont(u8g2_font_logisoso24_tr);
    center(t, 44);
    oled.drawFrame(4, 52, 120, 8);
    oled.drawBox(4, 52, (1500 - left) * 120 / 1500, 8);
    oled.sendBuffer();
    return;
  }
  if (app == MAGIC) {
    center("Ask, then press", 9);
    berry(64, 34, 15, millis() / 500.0);
    center(ANSWERS[answer], 63);
    oled.sendBuffer();
    return;
  }
  if (app == TILTSET) {
    const char *ask[] = {"Hold it level", "Tilt RIGHT side down",
                         "Tilt BOTTOM down", "Saved!"};
    center("TILT SETUP", 10);
    center(ask[step_], 32);
    if (step_ == 1 || step_ == 2) center("keep holding, then", 46);
    center("press the knob", 60);
    oled.sendBuffer();
    return;
  }
  if (app == PHONE) {
    center("FIND PHONE", 10);
    bool ringingPhone = millis() < phoneUntil;
    center(ringingPhone ? "Calling phone..." : "Press to ring", 36);
    center("Website must be open", 60);
    oled.sendBuffer();
    return;
  }
  if (app == ARROW) {            // big arrow to a saved place
    char t[24];
    center(PLACE[place], 9);
    if (!gps.location.isValid()) center(gpsOn ? "Waiting for GPS" : "GPS is OFF", 36);
    else if (placeLat[place] == 0) center("Not saved yet", 36);
    else {
      double la = gps.location.lat(), ln = gps.location.lng();
      double m = TinyGPSPlus::distanceBetween(la, ln, placeLat[place], placeLng[place]);
      double c = TinyGPSPlus::courseTo(la, ln, placeLat[place], placeLng[place]);
      bool walking = gps.course.isValid() && gps.speed.kmph() > 2;
      if (walking) c -= gps.course.deg();    // point relative to where you walk
      float a = radians(c), tipX = 64 + 20 * sin(a), tipY = 32 - 20 * cos(a);
      oled.drawTriangle(tipX, tipY,
                        64 + 11 * sin(a + 2.4), 32 - 11 * cos(a + 2.4),
                        64 + 11 * sin(a - 2.4), 32 - 11 * cos(a - 2.4));
      oled.drawStr(0, 36, walking ? "GO" : "N=up");
      snprintf(t, sizeof(t), "%.0f m away", m);
      center(m < 15 ? "You are here!" : t, 63);
    }
    oled.sendBuffer();
    return;
  }
  if (app == HELP) {
    char t[28];
    if (sosOn && (millis() / 500) % 2) oled.drawFrame(0, 0, 128, 64);
    center("SOS - I NEED HELP", 12);
    if (gps.location.isValid()) {
      snprintf(t, sizeof(t), "Lat  %.5f", gps.location.lat());
      center(t, 28);
      snprintf(t, sizeof(t), "Long %.5f", gps.location.lng());
      center(t, 41);
    } else center("No GPS location yet", 34);
    center(sosOn ? "Press to stop" : "Press for alarm", 58);
    oled.sendBuffer();
    return;
  }
  if (app == HUNT) {
    char t[28];
    center("TREASURE HUNT", 10);
    if (!gps.location.isValid()) center("Waiting for GPS", 36);
    else if (goldLat == 0) center("Press to hide it", 36);
    else {
      double m = TinyGPSPlus::distanceBetween(gps.location.lat(),
                 gps.location.lng(), goldLat, goldLng);
      snprintf(t, sizeof(t), "%.0f m", m);
      center(m < 8 ? "FOUND IT!" : t, 32);
      center(m < 25 ? "Very hot!" : m < 100 ? "Warm" : "Cold", 46);
      center("Turn 3x: new hunt", 62);
      static unsigned long beep = 0;               // faster when closer
      unsigned long gap = constrain((long)(m * 20), 200L, 3000L);
      if (millis() - beep > gap) { beep = millis(); play(2500, 60); }
    }
    oled.sendBuffer();
    return;
  }
  if (app == HABIT) {
    center("HABITS", 10);
    for (int i = 0; i < 3; i++) {
      char t[28];
      bool done = timeOk && habitDay[i] == today();
      int run = timeOk && today() - habitDay[i] <= 1 ? streak[i] : 0;
      snprintf(t, sizeof(t), "%c %-9s %s %d", i == habit ? '>' : ' ', HABITS[i],
               done ? "[x]" : "[ ]", run);
      oled.drawStr(0, 26 + i * 13, t);
    }
    if (!timeOk) center("Set the time first", 63);
    oled.sendBuffer();
    return;
  }
  if (app == FACE) {
    clockFace(nowT(), face == 0 ? 2 : face);
    if (face == 0) {                        // preview of the digital face
      oled.clearBuffer();
      center("12:34", 36);
    }
    oled.drawStr(0, 9, FACES[face]);
    oled.sendBuffer();
    return;
  }
  if (app == PET) {
    drawPet();
    oled.sendBuffer();
    return;
  }
  if (app == CLOCK && face > 0 && timeOk && !ringing) {
    clockFace(nowT(), face);
    oled.sendBuffer();
    return;
  }
  if (app == PLACES) {
    center("SAVE PLACE", 10);
    center(PLACE[place], 28);
    center(millis() - savedAt < 3000 ? "Saved!" : gps.location.isValid()
           ? "Press to save here" : "Waiting for GPS", 46);
    center("Turn: choose", 62);
    oled.sendBuffer();
    return;
  }
  if (app == SETTINGS) {
    const char *lv[] = {"Low", "Medium", "High"};
    char t[28];
    center("SETTINGS", 10);
    snprintf(t, sizeof(t), "%s Sound: %s", setting == 0 ? ">" : " ", soundOn ? "On" : "Off");
    oled.drawStr(10, 30, t);
    snprintf(t, sizeof(t), "%s Screen: %s", setting == 1 ? ">" : " ", lv[bright]);
    oled.drawStr(10, 44, t);
    center("Press to change", 62);
    oled.sendBuffer();
    return;
  }
  if (app == NOTE) {
    center("MY NOTE", 10);
    if (!memo.length()) center("Send from website", 36);
    for (unsigned i = 0; i < memo.length() && i < 60; i += 20)
      oled.drawStr(4, 28 + i / 20 * 13, memo.substring(i, i + 20).c_str());
    oled.sendBuffer();
    return;
  }
  if (app == SYNC) {
    char t[24];
    DateTime d = nowT();
    center("SYNC TIME", 9);
    if (timeOk) snprintf(t, sizeof(t), "%02d:%02d:%02d", d.hour(), d.minute(), d.second());
    else strcpy(t, "--:--:--");
    center(t, 28);
    if (syncedAt && millis() - syncedAt < 5000) center("Synced!", 46);
    else center(gps.location.isValid() ? "Press to sync" : "Waiting for GPS", 46);
    center("or use the website", 62);
    oled.sendBuffer();
    return;
  }
  if (app == MOON) {
    const char *phase[] = {"New moon", "Waxing crescent", "First quarter",
      "Waxing gibbous", "Full moon", "Waning gibbous", "Last quarter",
      "Waning crescent"};
    // days since the new moon of 6 January 2000
    float age = fmod((nowT().unixtime() - 947182440UL) / 86400.0, 29.530589);
    float k = cos(2 * PI * age / 29.530589);
    for (int y = -18; y <= 18; y++) {
      int w = sqrt(324 - y * y);
      int edge = w * k;
      if (age < 14.77) oled.drawHLine(64 + edge, 31 + y, w - edge + 1);
      else oled.drawHLine(64 - w, 31 + y, w - edge + 1);
    }
    oled.drawCircle(64, 31, 18);
    center(timeOk ? phase[(int)(age / 29.530589 * 8 + 0.5) % 8] : "Set the time", 62);
    oled.sendBuffer();
    return;
  }
  if (app == METRO) {
    char t[24];
    center("METRONOME", 9);
    float a = beating ? sin(millis() * PI * bpmSet / 60000.0) * 0.6 : 0;
    oled.drawLine(64, 48, 64 + 34 * sin(a), 48 - 34 * cos(a));
    oled.drawDisc(64 + 24 * sin(a), 48 - 24 * cos(a), 4);
    oled.drawTriangle(52, 52, 76, 52, 64, 40);
    snprintf(t, sizeof(t), "%d BPM  %s", bpmSet, beating ? "ON" : "press");
    center(t, 63);
    oled.sendBuffer();
    return;
  }

  DateTime n = nowT();
  if (app == CLOCK) {
    const char *d[] = {"Sunday", "Monday", "Tuesday", "Wednesday",
                       "Thursday", "Friday", "Saturday"};
    snprintf(top, sizeof(top), "%.3s %s %s", d[n.dayOfTheWeek()],
             netOk ? "TIME OK" : "", alarmOn ? "[AL]" : "");
    snprintf(big, sizeof(big), "%02d:%02d", n.hour(), n.minute());
    snprintf(small, sizeof(small), "%02d/%02d/%04d  :%02d",
             n.day(), n.month(), n.year(), n.second());
  } else {
    strcpy(top, ITEMS[app]);
    strcpy(small, "Press   Hold: back");
  }

  if (app == ALARM || app == SETTIME) {
    snprintf(big, sizeof(big), "%02d:%02d", valH, valM);
    if (step_ == 2) strcpy(big, alarmOn ? "ON" : "OFF");
    strcpy(small, step_ == 0 ? "Turn: hour, press" : step_ == 1 ?
           "Turn: minute, press" : "Turn: on/off, press");
  } else if (app == GPSINFO) {
    bool fix = gps.location.isValid();
    if (!fix) snprintf(small, sizeof(small), "%s", gps.charsProcessed() < 10
                       ? "No data: check wire" : "Searching, go outside");
    else if (step_ == 0) {
      snprintf(big, sizeof(big), "%.1f", gps.speed.kmph());
      snprintf(small, sizeof(small), "km/h   sats %d", (int)gps.satellites.value());
    } else if (step_ == 1) {
      snprintf(big, sizeof(big), "%.0fm", gps.altitude.meters());
      strcpy(small, "Height   (turn)");
    } else {
      snprintf(big, sizeof(big), "%.4f", gps.location.lat());
      snprintf(small, sizeof(small), "Long %.4f", gps.location.lng());
    }
  } else if (app == COMPASS) {
    if (gps.course.isValid() && gps.speed.kmph() > 2) {
      double a = radians(gps.course.deg());
      oled.drawEllipse(64, 34, 26, 15);
      oled.drawEllipse(64, 36, 26, 15);
      oled.drawLine(64, 34, 64 + 22 * sin(a), 34 - 12 * cos(a));
      oled.drawDisc(64 + 22 * sin(a), 34 - 12 * cos(a), 2);
      snprintf(small, sizeof(small), "Heading %s", TinyGPSPlus::cardinal(gps.course.deg()));
    } else strcpy(small, "Walk outside to use");
  } else if (app == CTRL) {
    strcpy(big, useTilt ? "TILT" : "KNOB");
    strcpy(small, "Turn to change");
  } else if (app == MUSIC) {
    strcpy(small, note < 0 ? "Press play  Turn pick" : "Playing...");
    snprintf(big, sizeof(big), "#%d", song + 1);
    snprintf(small, sizeof(small), "%s%s", note < 0 ? "" : "> ", SONGS[song]);
    if (note >= 0)
      for (int i = 0; i < 16; i++)
        oled.drawBox(i * 8, 15 - random(2, 12) / 2, 6, random(1, 5));
  } else if (app == REACT) {
    if (step_ == 1) strcpy(big, "wait");
    else if (step_ == 2) strcpy(big, "GO!");
    else snprintf(big, sizeof(big), "%lums", reaction);
  } else if (app == STOPW) {
    unsigned long ms = swSaved + (swRun ? millis() - swStart : 0);
    snprintf(big, sizeof(big), "%02lu:%02lu.%lu",
             ms / 60000, ms / 1000 % 60, ms / 100 % 10);
    strcpy(small, "Press go  Turn reset");
  } else if (app == TIMER) {
    long left = tmRun ? (long)(tmEnd - millis()) / 1000 : timerMin * 60L;
    snprintf(big, sizeof(big), "%02ld:%02ld", left / 60, left % 60);
    strcpy(small, "Turn set  Press go");
  } else if (app == STEPS) {
    snprintf(big, sizeof(big), "%d", steps);
    strcpy(small, "Turn: reset");
  } else if (app == SPEED) {
    if (gps.location.isValid()) {
      snprintf(big, sizeof(big), "%.1f", gps.speed.kmph());
      strcpy(small, "km/h");
    } else strcpy(small, gps.charsProcessed() < 10 ? "No data: check wire"
                                                   : "Searching...");
  } else if (app == TRIP) {
    snprintf(big, sizeof(big), "%.2f", trip / 1000);
    strcpy(small, "km    Turn: reset");
  } else if (app == HOME) {
    if (homeLat == 0) strcpy(small, "Press: save home");
    else if (gps.location.isValid()) {
      double la = gps.location.lat(), ln = gps.location.lng();
      snprintf(big, sizeof(big), "%.0fm",
               TinyGPSPlus::distanceBetween(la, ln, homeLat, homeLng));
      snprintf(small, sizeof(small), "Home is %s", TinyGPSPlus::cardinal(
               TinyGPSPlus::courseTo(la, ln, homeLat, homeLng)));
    } else strcpy(small, "Waiting for GPS");
  } else if (app == WORLD) {
    const char *c[] = {"London", "Paris", "New York", "Los Angeles",
                       "Dubai", "Singapore", "Tokyo", "Sydney"};
    const long off[] = {-19800, -16200, -37800, -48600, -5400, 9000, 12600, 19800};
    DateTime w = n + TimeSpan(off[city]);
    snprintf(big, sizeof(big), "%02d:%02d", w.hour(), w.minute());
    snprintf(small, sizeof(small), "%s  (turn)", c[city]);
  } else if (app == LEVEL) {
    oled.drawCircle(64, 33, 17);
    oled.drawDisc(64 + constrain((int)(tiltX * 40), -14, 14),
                  33 + constrain((int)(tiltY * 40), -14, 14), 3);
  } else if (app == COUNTER) snprintf(big, sizeof(big), "%d", counter);
  else if (app == DICE) snprintf(big, sizeof(big), "%d", dice);
  else if (app == COIN) strcpy(big, heads ? "HEADS" : "TAILS");
  else if (app == TORCH) strcpy(big, light == 1 ? "ON" : "OFF");
  else if (app == DISCO) strcpy(big, light == 2 ? "ON" : "OFF");
  else if (app == SOS) strcpy(big, light == 3 ? "ON" : "OFF");
  else if (app == FLIP) {
    const char *o[] = {"Normal", "Upside", "Mirror"};
    strcpy(big, o[orient]);
    strcpy(small, "Turn until correct");
  }

  if (app == CLOCK && !timeOk) {
    strcpy(big, "--:--");
    strcpy(top, "Getting time...");
    strcpy(small, "Connect by Bluetooth");
  }
  if (app == CLOCK) stars(millis() / 60);
  if (!gpsOn && (app == GPSINFO || app == COMPASS)) strcpy(small, "GPS is OFF");
  if (ringing) strcpy(top, "RINGING! Press");
  oled.drawStr(0, 10, top);
  oled.drawStr(0, 62, small);
  oled.setFont(app == CLOCK && timeOk ? u8g2_font_logisoso32_tn : u8g2_font_logisoso24_tr);
  if (oled.getStrWidth(big) > 126) oled.setFont(u8g2_font_7x13B_tr);
  center(big, 49);
  oled.sendBuffer();
}

void readMotion() {
  Wire.beginTransmission(MPU);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(MPU, 6) != 6) return;
  float a[3];
  for (int i = 0; i < 3; i++) {
    int16_t v = Wire.read() << 8;
    v |= Wire.read();
    a[i] = v / 16384.0;
  }
  tiltZ += 0.25 * (a[2] - tiltZ);
  for (int i = 0; i < 3; i++) raw[i] += 0.25 * (a[i] - raw[i]);
  tiltX = signX * raw[axisX];    // smooth out shaking
  tiltY = signY * raw[axisY];
  float sum = a[0]*a[0] + a[1]*a[1] + a[2]*a[2];
  if (sum > 3.0) shakeAt = millis();
  static bool high = false;
  static unsigned long last = 0;
  if (!high && sum > 1.56 && millis() - last > 300) { high = true; steps++; last = millis(); }
  if (sum < 1.1) high = false;
}

void updateLight() {
  static unsigned long last = 0;
  static int i = 0;
  if (millis() - last < 150) return;
  last = millis();
  int r = 0, g = 0, b = 0;
  if (light == 4) { r = ledR; g = ledG; b = ledB; }
  if (millis() < findUntil && (millis() / 300) % 2) r = g = b = 255;
  if (light == 1) r = g = b = 255;
  if (light == 2) { r = random(80); g = random(80); b = random(80); }
  if (light == 3) {
    const char *s = "10101000111011101110001010100000000";
    if (s[i] == '1') r = 100;
    i = (i + 1) % strlen(s);
  }
  if (app == BREATHE) {
    int m = millis() % 8000;
    r = 0;
    g = b = (m < 4000 ? m : 8000 - m) / 40;
  }
  rgbLedWrite(RGB_PIN, r, g, b);
}

#define SERVICE_ID "7b1e0001-5c2a-4f6e-9a3d-1c2b3a4d5e6f"
#define COMMAND_ID "7b1e0002-5c2a-4f6e-9a3d-1c2b3a4d5e6f"
#define STATUS_ID  "7b1e0003-5c2a-4f6e-9a3d-1c2b3a4d5e6f"
BLECharacteristic *statusChar;
QueueHandle_t inbox;                   // waiting Bluetooth commands
bool unlocked = false;

class OnWrite : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *ch) {
    char text[64];
    strlcpy(text, ch->getValue().c_str(), sizeof(text));
    xQueueSend(inbox, text, 0);
  }
};
class OnLink : public BLEServerCallbacks {
  void onDisconnect(BLEServer *server) {
    unlocked = false;
    BLEDevice::startAdvertising();
  }
};

void startBluetooth() {
  inbox = xQueueCreate(8, 64);
  BLEDevice::init("Bloomberry");
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new OnLink());
  BLEService *service = server->createService(SERVICE_ID);
  BLECharacteristic *cmd = service->createCharacteristic(
      COMMAND_ID, BLECharacteristic::PROPERTY_WRITE);
  cmd->setCallbacks(new OnWrite());
  statusChar = service->createCharacteristic(
      STATUS_ID, BLECharacteristic::PROPERTY_READ);
  service->start();
  BLEDevice::getAdvertising()->addServiceUUID(SERVICE_ID);
  BLEDevice::startAdvertising();
}

void runCommand(String c) {
  if (c.startsWith("pin:")) { unlocked = c.substring(4) == "1234"; return; }
  if (!unlocked) return;
  if (c.startsWith("time:")) {
    setClock(DateTime((uint32_t)strtoul(c.c_str() + 5, NULL, 10)));
    manual = true;
    netOk = true;
  }
  else if (c.startsWith("msg:")) {
    message = c.substring(4);
    messageAt = millis();
    play(2500, 300);
  }
  else if (c == "find") findUntil = millis() + 8000;
  else if (c.startsWith("rgb:")) {
    long v = strtol(c.c_str() + 4, NULL, 16);
    ledR = v >> 16; ledG = v >> 8; ledB = v;
    light = 4;
  }
  else if (c == "rgboff") light = 0;
  else if (c.startsWith("song:")) {
    openApp(MUSIC);
    song = constrain((int)c.substring(5).toInt(), 0, SONG_COUNT - 1);
    note = 0;
  }
  else if (c == "stop") note = -1;
  else if (c == "sync") { openApp(SYNC); syncFromGps(); }
  else if (c.startsWith("name:")) {
    owner = c.substring(5, 23);
    prefs.putString("owner", owner);
    message = "Name saved";
    messageAt = millis();
  }
  else if (c.startsWith("note:")) {
    memo = c.substring(5);
    prefs.putString("memo", memo);
    openApp(NOTE);
  }
  else if (c == "gps") { setGps(!gpsOn); openApp(GPSFIND); }
  else if (c.startsWith("timer:")) {
    openApp(TIMER);
    timerMin = constrain((int)c.substring(6).toInt(), 1, 99);
    tmRun = true;
    tmEnd = millis() + timerMin * 60000UL;
  }
  else if (c.startsWith("alarm:")) {
    int h, m, on;
    if (sscanf(c.c_str(), "alarm:%d:%d:%d", &h, &m, &on) == 3) {
      alarmH = constrain(h, 0, 23);
      alarmM = constrain(m, 0, 59);
      alarmOn = on;
      prefs.putInt("h", alarmH);
      prefs.putInt("m", alarmM);
      prefs.putBool("on", alarmOn);
    }
  }
  else if (ringing) ringing = false;
  else if (c == "left") turned(-1);
  else if (c == "right") turned(1);
  else if (c == "press") press();
  else if (c == "back") { note = -1; app = MENU; }
  else if (c.startsWith("open:")) {
    int a = c.substring(5).toInt();
    for (int i = 0; i < SHOWN; i++)
      if (SHOW[i] == a) { note = -1; sel = i; openApp(a); }
  }
}

void updateStatus() {
  DateTime n = nowT();
  char t[200];
  snprintf(t, sizeof(t), "%s\n%02d:%02d:%02d\nHigh scores: Space %d, Car %d, Flappy %d, Snake %d",
           unlocked ? "Connected" : "Wrong PIN", n.hour(), n.minute(), n.second(),
           best[SPACE], best[DODGE], best[FLAPPY], best[SNAKE]);
  String out = t;
  if (gps.location.isValid())
    out += "\nGPS " + String(gps.location.lat(), 5) + ", " + String(gps.location.lng(), 5);
  else out += "\nGPS: no location yet";
  if (millis() < phoneUntil) out += "\nRING PHONE";
  statusChar->setValue(out.c_str());
}

void setup() {
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  attachInterrupt(ENC_CLK, onTurn, CHANGE);
  attachInterrupt(ENC_DT, onTurn, CHANGE);
  Wire.begin(8, 9);
  Wire.setTimeOut(50);
  randomSeed(esp_random());

  prefs.begin("watch");
  alarmH = prefs.getInt("h", 7);
  alarmM = prefs.getInt("m", 0);
  alarmOn = prefs.getBool("on", false);
  orient = prefs.getInt("rot", 0);
  homeLat = prefs.getDouble("lat", 0);
  homeLng = prefs.getDouble("lng", 0);
  oled.begin();
  applyScreen();
  soundOn = prefs.getBool("snd", true);
  bright = prefs.getInt("bri", 2);
  applyBright();
  owner = prefs.getString("owner", "");
  memo = prefs.getString("memo", "");
  played = prefs.getInt("played", 0);
  face = prefs.getInt("face", 0);
  happy = prefs.getInt("happy", 60);
  goldLat = prefs.getDouble("gla", 0);
  goldLng = prefs.getDouble("gln", 0);
  for (int i = 0; i < 3; i++) {
    streak[i] = prefs.getInt(("st" + String(i)).c_str(), 0);
    habitDay[i] = prefs.getLong(("hd" + String(i)).c_str(), 0);
  }
  bestMaze = prefs.getInt("fast", 0);
  timerMin = prefs.getInt("tmin", 1);
  song = constrain(prefs.getInt("song", 0), 0, SONG_COUNT - 1);
  for (int i = 0; i < 3; i++) {
    placeLat[i] = prefs.getDouble(("la" + String(i)).c_str(), 0);
    placeLng[i] = prefs.getDouble(("ln" + String(i)).c_str(), 0);
  }
  for (int g = 0; g < COUNT; g++)
    best[g] = prefs.getInt(("hi" + String(g)).c_str(), 0);
  startup();
  if (owner.length()) {
    oled.clearBuffer();
    oled.setFont(u8g2_font_7x13B_tr);
    center("Hello", 26);
    center(owner.c_str(), 46);
    oled.sendBuffer();
    delay(1200);
  }
  startBluetooth();

  rtcOk = rtc.begin();
  DateTime start(F(__DATE__), F(__TIME__));
  String built = String(__DATE__) + __TIME__;
  if (prefs.getString("built") != built) timeOk = true;   // just uploaded
  else if (rtcOk && !rtc.lostPower() && rtc.now().isValid()) {
    start = rtc.now();
    timeOk = true;
  }
  prefs.putString("built", built);
  baseUnix = start.unixtime();
  baseMs = millis();
  if (rtcOk && timeOk) rtc.adjust(start);
  useTilt = false;                       // knob controls
  axisX = prefs.getInt("ax", 1);
  axisY = prefs.getInt("ay", 0);
  signX = prefs.getInt("sx", 1);
  signY = prefs.getInt("sy", 1);

  Wire.beginTransmission(MPU);
  Wire.write(0x6B);
  Wire.write(0);
  Wire.endTransmission();
  Serial1.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
  play(2000, 200);
}

void loop() {
  while (Serial1.available()) {
    char c = Serial1.read();
    if (gpsOn) gps.encode(c);
  }
  static bool hadFix = false;
  if (gps.location.isValid() && !hadFix) play(3500, 400);   // found!
  hadFix = gps.location.isValid();

  if (sosOn && app != HELP) { sosOn = false; light = 0; }
  static unsigned long sosBeep = 0;
  if (sosOn && millis() - sosBeep > 500) { sosBeep = millis(); tone(BUZZER, 3000, 250); }

  static unsigned long beatAt = 0;
  if (beating && app != METRO) beating = false;
  if (beating && millis() - beatAt >= 60000UL / bpmSet) {
    beatAt = millis();
    play(2000, 30);
  }

  if (focusEnd && millis() >= focusEnd) {
    focusEnd = 0;
    message = "Focus done! Break";
    messageAt = millis();
    play(2500, 800);
  }
  char text[64];
  while (xQueueReceive(inbox, text, 0)) runCommand(String(text));

  // wake the motion sensor again if its power dropped for a moment
  static unsigned long wakeAt = 0;
  if (millis() - wakeAt > 2000) {
    wakeAt = millis();
    Wire.beginTransmission(MPU);
    Wire.write(0x6B);
    Wire.write(0);
    Wire.endTransmission();
  }

  // stop an unanswered alarm after one minute
  static unsigned long ringStart = 0;
  if (!ringing) ringStart = millis();
  else if (millis() - ringStart > 60000) ringing = false;
  static unsigned long statusAt = 0, findAt = 0;
  if (millis() - statusAt > 1000) { statusAt = millis(); updateStatus(); }
  if (millis() < findUntil && millis() - findAt > 300) {
    findAt = millis();
    play(3000, 150);
  }
  readControls();
  if (isGame(app)) updateGame();
  updateLight();

  static unsigned long noteAt = 0, noteFor = 0;
  if (note == 0) { songPos = TUNE[song]; note = 1; noteFor = 0; }
  if (note > 0 && millis() - noteAt >= noteFor) {
    if (!*songPos) note = -1;
    else {
      float octave = 2;                 // one octave up sounds louder
      if (*songPos == '_') { octave = 1; songPos++; }
      char c = *songPos++;
      if (c >= 'a') { octave *= 2; c -= 32; }
      const int base[] = {440, 494, 262, 294, 330, 349, 392};   // A to G
      float f = c == '.' ? 0 : base[c - 'A'] * octave;
      if (*songPos == '#') { f *= 1.0595; songPos++; }
      noteFor = (*songPos++ - '0') * 160;
      noteAt = millis();
      if (f > 0) play((int)f, noteFor - 30);
    }
  }

  // remember where you walked
  if (gps.location.isValid() && (trailN == 0 || TinyGPSPlus::distanceBetween(
        gps.location.lat(), gps.location.lng(),
        trailLat[last_], trailLng[last_]) > 10)) {
    static int next = 0;
    last_ = next;
    trailLat[next] = gps.location.lat();
    trailLng[next] = gps.location.lng();
    next = (next + 1) % 60;
    if (trailN < 60) trailN++;
  }

  if (app == REACT && step_ == 1 && millis() >= goTime) {
    step_ = 2; goTime = millis(); play(3000, 80);
  }
  if (tmRun && (long)(millis() - tmEnd) >= 0) { tmRun = false; ringing = true; }

  if (gps.location.isUpdated() && gps.location.isValid()) {
    double la = gps.location.lat(), ln = gps.location.lng();
    if (lastLat != 0 && gps.speed.kmph() > 2)
      trip += TinyGPSPlus::distanceBetween(lastLat, lastLng, la, ln);
    lastLat = la; lastLng = ln;
  }
  if (gps.location.isValid() && gps.speed.kmph() > 2)
    topSpeed = max(topSpeed, (float)gps.speed.kmph());

  static unsigned long synced = 0;      // refresh from GPS every 10 minutes
  if ((synced == 0 || millis() - synced > 600000UL) && gps.location.isValid()
      && gps.time.isValid() && gps.time.age() < 1000 && gps.date.year() >= 2026) {
    DateTime utc(gps.date.year(), gps.date.month(), gps.date.day(),
                 gps.time.hour(), gps.time.minute(), gps.time.second());
    setClock(utc + TimeSpan(0, 5, 30, 0));
    netOk = true;
    synced = millis();
  }

  static unsigned long lastMotion = 0;
  if (millis() - lastMotion >= 20) { lastMotion = millis(); readMotion(); }

  if (millis() - tick >= 50) {
    tick = millis();
    DateTime n = nowT();
    if (timeOk && alarmOn && n.hour() == alarmH && n.minute() == alarmM && n.day() != lastDay) {
      lastDay = n.day();
      ringing = true;
    }
    draw();
  }
  static unsigned long beep = 0;
  if (ringing && millis() - beep > 600) { beep = millis(); play(2000, 300); }
}
