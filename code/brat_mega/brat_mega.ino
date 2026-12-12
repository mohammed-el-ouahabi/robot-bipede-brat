#include <Servo.h>
#include <DFRobotDFPlayerMini.h>

// ===================== TYPES =====================
enum JointIndex { RA=0, RK=1, RH=2, LA=3, LK=4, LH=5, JOINT_COUNT=6 };

struct JointCal { int centerDeg; int offsetDeg; int minDeg; int maxDeg; bool invert; };
struct Pose { int cmd[JOINT_COUNT]; };

// ===================== HARDWARE =====================
Servo s[JOINT_COUNT];

const int JOINT_PIN[JOINT_COUNT] = {
  27, // RA
  26, // RK
  25, // RH
  24, // LA
  23, // LK
  22  // LH
};

const int SERVO_SOFT_MIN = 0;
const int SERVO_SOFT_MAX = 180;

int clampInt(int x, int lo, int hi) {
  if (x < lo) return lo;
  if (x > hi) return hi;
  return x;
}



// ===================== CALIBRATION  =====================
JointCal cal[JOINT_COUNT] = {
  /* RA */ {  86, 0,  60, 112, false },
  /* RK */ { 100, 0,  50, 150, false },
  /* RH */ {  90, 0,  55, 125, false },

  /* LA */ {  75, 0,  50, 100, true  },
  /* LK */ { 120, 0,  70, 170, true  },
  /* LH */ {  95, 0,  50, 120, true  }
};

int logicalToServoDeg(int joint, int logicalCmdDeg) {
  float cmd = (float)logicalCmdDeg;

  if (cal[joint].invert) cmd = -cmd;

  int deg = (int)(cal[joint].centerDeg + cal[joint].offsetDeg + cmd);

  deg = clampInt(deg, cal[joint].minDeg, cal[joint].maxDeg);
  deg = clampInt(deg, SERVO_SOFT_MIN, SERVO_SOFT_MAX);

  return deg;
}

// Skips per-joint cal min/max — only 0-180 hard limit. Used in frame edit mode.
int logicalToServoDegRaw(int joint, int logicalCmdDeg) {
  float cmd = (float)logicalCmdDeg;
  if (cal[joint].invert) cmd = -cmd;
  int deg = (int)(cal[joint].centerDeg + cal[joint].offsetDeg + cmd);
  return clampInt(deg, SERVO_SOFT_MIN, SERVO_SOFT_MAX);
}

// ===================== POSES =====================
const Pose POSE_NEUTRAL = { { 0, 0, 0, 0, 0, 0 } };

const int WALK_FRAMES = 6;
Pose WALK_FRAME[WALK_FRAMES] = {
  //       RA    RK    RH    LA    LK    LH
  { {     +18,    0,  +15,  -15,   -5,  -10 } },  // Frame 0
  { {      +0,    0,   -5,  -15,  +30,  +40 } },  // Frame 1
  { {      +0,    0,   -5,  +20,  +30,  +40 } },  // Frame 2
  { {     -15,    0,    0,  +25,  +15,  -25 } },  // Frame 3
  { {     -15,   20,  -50,   +0,  +15,  +10 } },  // Frame 4
  { {     +13,   20,  -50,   +0,  +15,   +10 } }   // Frame 5
};

// Duck pose — raw servo degrees, bypasses calibration limits
const int DUCK_RAW[JOINT_COUNT]        = {  86,  150,  20,  75,  70,  35 };

// Attack poses — raw servo degrees
const int ATTACK_POSE1_RAW[JOINT_COUNT] = {  86,  30,  55,  75, 180, 120 }; // crouch (LK=190 clamped to 180)
const int ATTACK_POSE2_RAW[JOINT_COUNT] = {  86, 170,  80,  75,  50,  95 }; // headbutt

// ===================== MOTION ENGINE =====================
int curServoDeg[JOINT_COUNT];

const int   UPDATE_MS   = 20;
float       DEG_PER_SEC = 130.0f;  // Fixed speed — three-speed buttons coming later
int         GAIT_SCALE  = 100;     // Fixed gait scale

void poseToTargets(const Pose &p, int outTargets[JOINT_COUNT]) {
  for (int j = 0; j < JOINT_COUNT; j++) outTargets[j] = logicalToServoDeg(j, p.cmd[j]);
}

// Lean joints (RA, LA) are capped at this speed to keep weight transfer stable at any SPEED.
// Hips/knees move at full DEG_PER_SEC. Raise/lower to tune high-speed stability.
const float LEAN_MAX_SPD = 80.0f;

int computeDurationMs(const int targets[JOINT_COUNT]) {
  float maxSec = 0;
  for (int j = 0; j < JOINT_COUNT; j++) {
    int d = targets[j] - curServoDeg[j];
    if (d < 0) d = -d;
    float spd = ((j == RA || j == LA) && DEG_PER_SEC > LEAN_MAX_SPD)
                ? LEAN_MAX_SPD : DEG_PER_SEC;
    float sec = (float)d / spd;
    if (sec > maxSec) maxSec = sec;
  }
  int ms = (int)(maxSec * 1000.0f);
  return clampInt(ms, 150, 1200);
}

void moveTargetsSmooth(const int targets[JOINT_COUNT], int durationMs) {
  int steps = durationMs / UPDATE_MS;
  if (steps < 1) steps = 1;

  int start[JOINT_COUNT];
  for (int j = 0; j < JOINT_COUNT; j++) start[j] = curServoDeg[j];

  for (int i = 1; i <= steps; i++) {
    float tl = (float)i / (float)steps;
    float t  = tl * tl * (3.0f - 2.0f * tl);  // smoothstep: ease in + ease out
    for (int j = 0; j < JOINT_COUNT; j++) {
      int a = start[j] + (int)((targets[j] - start[j]) * t);
      s[j].write(a);
      curServoDeg[j] = a;
    }
    delay(UPDATE_MS);
  }
}

void goPoseRaw(const int rawDeg[JOINT_COUNT]) {
  int targets[JOINT_COUNT];
  for (int j = 0; j < JOINT_COUNT; j++)
    targets[j] = clampInt(rawDeg[j], SERVO_SOFT_MIN, SERVO_SOFT_MAX);
  int durationMs = computeDurationMs(targets);
  moveTargetsSmooth(targets, durationMs);
}

void goPose(const Pose &p) {
  int targets[JOINT_COUNT];
  poseToTargets(p, targets);
  int durationMs = computeDurationMs(targets);
  moveTargetsSmooth(targets, durationMs);
}

// Apply gait scale (%) to a pose (only used for walking)
Pose scaledPose(const Pose &in) {
  Pose out = in;
  for (int j = 0; j < JOINT_COUNT; j++) {
    long v = (long)in.cmd[j] * (long)GAIT_SCALE;
    v /= 100;
    out.cmd[j] = (int)v;
  }
  return out;
}

// ===================== FRAME EDITOR =====================
bool frameEditMode = false;
int  editFrameIdx  = 0;
Pose editPose;

int jointByName(const String &name) {
  if (name == "RA") return RA;
  if (name == "RK") return RK;
  if (name == "RH") return RH;
  if (name == "LA") return LA;
  if (name == "LK") return LK;
  if (name == "LH") return LH;
  return -1;
}

void feditApply() {
  // Edit mode: bypass cal min/max, only 0-180 limit
  int targets[JOINT_COUNT];
  for (int j = 0; j < JOINT_COUNT; j++) {
    long v = (long)editPose.cmd[j] * (long)GAIT_SCALE / 100L;
    targets[j] = logicalToServoDegRaw(j, (int)v);
  }
  int durationMs = computeDurationMs(targets);
  moveTargetsSmooth(targets, durationMs);
}

// Returns true if joint moved, false if hit 0-180 hard limit (reverts delta)
bool feditAdjust(int joint, int delta) {
  int before = logicalToServoDegRaw(joint, editPose.cmd[joint]);
  editPose.cmd[joint] += delta;
  int after  = logicalToServoDegRaw(joint, editPose.cmd[joint]);
  if (after == before) {
    editPose.cmd[joint] -= delta;
    return false;
  }
  return true;
}

void feditPrintFrame(int idx, const Pose &p) {
  Serial.print(F("  { { "));
  for (int j = 0; j < JOINT_COUNT; j++) {
    if (p.cmd[j] >= 0) Serial.print(F("+"));
    if (p.cmd[j] >= 0 && p.cmd[j] < 10)  Serial.print(F(" "));
    if (p.cmd[j] < 0  && p.cmd[j] > -10) Serial.print(F(" "));
    Serial.print(p.cmd[j]);
    if (j < JOINT_COUNT - 1) Serial.print(F(", "));
  }
  Serial.print(F(" } }  // Frame "));
  Serial.println(idx);
}

void feditPrintAll() {
  Serial.println(F("//       RA    RK    RH    LA    LK    LH"));
  for (int i = 0; i < WALK_FRAMES; i++) feditPrintFrame(i, WALK_FRAME[i]);
}

// ===================== STATE + SAFETY =====================
enum RobotState { IDLE=0, WALKING=1, STOPPING=2, ESTOP=3 };
RobotState state = IDLE;

bool armed     = false;
bool eStop     = false;
bool atNeutral = false;

int walkCyclesRemaining = 0;
int walkFrameIndex = 0;

// Send real state to ESP32 over Serial1 after every state change
void sendStatus() {
  Serial1.print(F("M:"));
  switch (state) {
    case IDLE:     Serial1.print(F("IDLE"));     break;
    case WALKING:  Serial1.print(F("WALKING"));  break;
    case STOPPING: Serial1.print(F("STOPPING")); break;
    case ESTOP:    Serial1.print(F("ESTOP"));    break;
  }
  Serial1.print(F(","));
  Serial1.println(atNeutral ? F("1") : F("0"));
}

// ===================== MODULES : AUDIO (DFPlayer Mini) =====================
// DFPlayer sur Serial3 (TX3=14 -> RX module via 1k, RX3=15 <- TX module), 9600 bauds
// Sons sur la microSD (copier dans l'ordre) :
// 0001 obstacle / 0002 start / 0003 end / 0004 neutre / 0005 transition / 0006 canard / 0007 attaque
DFRobotDFPlayerMini dfp;
bool dfpOk = false;
int  volumeDfp = 20;            // 0 a 30

int  sonEnAttente = 0;          // 2e son a jouer apres le 1er (transition puis mode)
unsigned long sonAttenteMax = 0;

enum Son { SON_OBSTACLE=1, SON_START=2, SON_END=3, SON_NEUTRE=4, SON_TRANSITION=5, SON_CANARD=6, SON_ATTAQUE=7 };

void jouerSon(int n) {
  if (!dfpOk) return;
  sonEnAttente = 0;
  dfp.play(n);
}

// joue a puis b quand a est fini
void jouerDeuxSons(int a, int b) {
  if (!dfpOk) return;
  dfp.play(a);
  sonEnAttente  = b;
  sonAttenteMax = millis() + 3000;   // securite si on ne recoit pas "fin de lecture"
}

void majAudio() {
  if (!dfpOk || sonEnAttente == 0) return;
  bool fini = false;
  if (dfp.available() && dfp.readType() == DFPlayerPlayFinished) fini = true;
  if (millis() >= sonAttenteMax) fini = true;
  if (fini) {
    dfp.play(sonEnAttente);
    sonEnAttente = 0;
  }
}

// ===================== MODULES : CAPTEUR (HC-SR04 v2.0) =====================
// Version a 1 seule broche SIG : sortie pour l'impulsion, puis entree pour l'echo
const int US_PIN = 50;

bool capteurActif  = false;     // active/desactive depuis l'interface
int  seuilCm       = 40;        // seuil bas : en dessous le robot s'arrete
const int HYST_CM  = 5;         // seuil haut = seuil bas + 5 cm
int  derniereDist  = -1;
bool obstacleSonJoue = false;   // pour jouer l'avertissement une seule fois
unsigned long prochaineMesure = 0;

// retourne la distance en cm, ou -1 si pas d'echo
int mesurerDistanceCm() {
  pinMode(US_PIN, OUTPUT);
  digitalWrite(US_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(US_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(US_PIN, LOW);
  pinMode(US_PIN, INPUT);
  unsigned long t = pulseIn(US_PIN, HIGH, 30000UL);   // max 30 ms
  if (t == 0) return -1;
  return (int)(t / 58UL);                              // d = t/58 en cm
}

void majCapteur() {
  if (!capteurActif) return;
  unsigned long now = millis();
  if (now < prochaineMesure) return;
  prochaineMesure = now + 100;                         // 100 ms mini entre 2 mesures

  int d = mesurerDistanceCm();
  if (d <= 0) return;                                  // mesure nulle rejetee
  derniereDist = d;
  Serial1.print(F("D:"));                              // distance vers l'ESP32
  Serial1.println(d);

  // zone critique : on arrete la marche + avertissement (une seule fois)
  if (d <= seuilCm) {
    if (state == WALKING) {
      state = STOPPING;
      Serial.println(F("Obstacle -> STOP"));
      sendStatus();
    }
    if (!obstacleSonJoue) {
      jouerSon(SON_OBSTACLE);
      obstacleSonJoue = true;
    }
  }
  // zone libre : on peut re-avertir au prochain obstacle
  else if (d > seuilCm + HYST_CM) {
    obstacleSonJoue = false;
  }
}

// Attach servos and hold center — user must press NEUTRAL before walking
void startRobot() {
  if (armed) return;

  for (int j = 0; j < JOINT_COUNT; j++) {
    s[j].attach(JOINT_PIN[j]);
    curServoDeg[j] = clampInt(cal[j].centerDeg, SERVO_SOFT_MIN, SERVO_SOFT_MAX);
    s[j].write(curServoDeg[j]);
    delay(60);
  }
  delay(300);

  armed     = true;
  atNeutral = false;
  state     = IDLE;
  sendStatus();
}

// END behavior: go neutral then detach servos (DISARM)
void endRobot() {
  if (!armed) return;

  goPose(POSE_NEUTRAL);
  atNeutral = true;

  for (int j = 0; j < JOINT_COUNT; j++) {
    s[j].detach();
    pinMode(JOINT_PIN[j], INPUT);
    delay(20);
  }

  armed = false;
  state = IDLE;
  sendStatus();
}

// ===================== COMMAND PARSING (USB Serial + ESP32 Serial1) =====================
// Single-letter legacy: a w s n x r
// New line commands: START / END / WALK / STOP / NEUTRAL / ESTOP / RESET
// Sliders: SPEED=xx, GAIT=yy (only accepted when IDLE, armed, not estop)

bool slidersAllowed() {
  return (armed && !eStop && state == IDLE);
}

void applyKey(char k) {
  // ESTOP + reset
  if (k == 'x') {
    eStop = true;
    state = ESTOP;
    if (armed) { goPose(POSE_NEUTRAL); atNeutral = true; }
    Serial.println(F("ESTOP."));
    sendStatus();
    return;
  }
  if (k == 'r') {
    eStop = false;
    state = IDLE;
    Serial.println(F("ESTOP cleared."));
    sendStatus();
    return;
  }
  if (eStop) return;

  if (k == 'a' && !armed) {
    jouerSon(SON_START);
    startRobot();
    Serial.println(F("STARTED. Press NEUTRAL before walking."));
    return;
  }

  if (!armed) return;

  if (k == 'w') {
    if (!atNeutral) { Serial.println(F("WALK rejected — press NEUTRAL first.")); sendStatus(); return; }
    walkCyclesRemaining = 10;
    walkFrameIndex = 0;
    obstacleSonJoue = false;
    atNeutral = false;
    state = WALKING;
    Serial.println(F("WALK: 10 cycles."));
    sendStatus();
  } else if (k == 's') {
    state = STOPPING;
    Serial.println(F("STOPPING..."));
    sendStatus();
  } else if (k == 'n') {
    jouerDeuxSons(SON_TRANSITION, SON_NEUTRE);
    state = IDLE;
    goPose(POSE_NEUTRAL);
    atNeutral = true;
    Serial.println(F("NEUTRAL."));
    sendStatus();
  }
}

void printHelp() {
  Serial.println(F(""));
  Serial.println(F("============================================"));
  Serial.println(F("            BRAT MEGA COMMANDS"));
  Serial.println(F("============================================"));
  Serial.println(F("  START    = arm servos (hold center)"));
  Serial.println(F("  END      = go neutral + disarm servos"));
  Serial.println(F("--------------------------------------------"));
  Serial.println(F("  DUCK     = go to duck pose (arms if needed)"));
  Serial.println(F("--------------------------------------------"));
  Serial.println(F("  WALK     = walk 5 cycles (needs NEUTRAL first)"));
  Serial.println(F("  WALK=N   = walk N cycles  (1-20)"));
  Serial.println(F("  STOP     = finish current step + neutral"));
  Serial.println(F("  NEUTRAL  = go to neutral pose"));
  Serial.println(F("--------------------------------------------"));
  Serial.println(F("  ESTOP    = emergency stop (hold safe)"));
  Serial.println(F("  RESET    = clear ESTOP"));
  Serial.println(F("--------------------------------------------"));
  Serial.println(F("  SPEED=xx = set speed  (30-180 deg/s)"));
  Serial.println(F("  GAIT=yy  = set gait   (40-120 %)"));
  Serial.println(F("  >> SPEED and GAIT only work when IDLE"));
  Serial.println(F("--------------------------------------------"));
  Serial.println(F("  SENSOR=1/0 = capteur ultrason ON/OFF"));
  Serial.println(F("  DIST=xx  = seuil d'arret (10-100 cm)"));
  Serial.println(F("  VOL=xx   = volume audio (0-30)"));
  Serial.println(F("  QUACK    = son du canard"));
  Serial.println(F("--------------------------------------------"));
  Serial.println(F("  STATUS   = show state / speed / gait"));
  Serial.println(F("  HELP     = show this list"));
  Serial.println(F("--------------------------------------------"));
  Serial.println(F("  FEDIT=N          = live-edit frame N (0-3)"));
  Serial.println(F("  FJ=JOINT,DELTA       = adjust one joint"));
  Serial.println(F("  FJ=J1+J2,DELTA       = two joints, same delta"));
  Serial.println(F("  FJ=J1,D1,J2,D2       = two joints, different deltas"));
  Serial.println(F("  FVAL             = commit edits + print all frames"));
  Serial.println(F("  FPRINT           = print all frames (no save)"));
  Serial.println(F("  FEXIT            = exit frame edit mode"));
  Serial.println(F("============================================"));
  Serial.println(F(""));
}

void printStatus() {
  Serial.println(F("--- STATUS ---"));
  Serial.print(F("  State : "));
  switch (state) {
    case IDLE:     Serial.println(F("IDLE"));     break;
    case WALKING:  Serial.println(F("WALKING"));  break;
    case STOPPING: Serial.println(F("STOPPING")); break;
    case ESTOP:    Serial.println(F("ESTOP"));    break;
  }
  Serial.print(F("  Armed   : ")); Serial.println(armed     ? F("YES") : F("NO"));
  Serial.print(F("  Neutral : ")); Serial.println(atNeutral ? F("YES — can walk") : F("NO  — press NEUTRAL"));
  Serial.print(F("  Speed   : ")); Serial.print((int)DEG_PER_SEC); Serial.println(F(" deg/s"));
  Serial.print(F("  Gait    : ")); Serial.print(GAIT_SCALE);       Serial.println(F(" %"));
  Serial.print(F("  Capteur : ")); Serial.print(capteurActif ? F("ON, ") : F("OFF, ")); Serial.print(derniereDist); Serial.print(F(" cm / seuil ")); Serial.println(seuilCm);
  Serial.print(F("  Audio   : ")); Serial.print(dfpOk ? F("OK, volume ") : F("non detecte, volume ")); Serial.println(volumeDfp);
  Serial.println(F("--------------"));
}

void applyLine(const String &lineIn) {
  String line = lineIn;
  line.trim();
  if (line.length() == 0) return;

  String u = line;
  u.toUpperCase();

  if (u == "HELP")   { printHelp();   return; }
  if (u == "STATUS") { printStatus(); return; }

  // Buttons
  if (u == "START") { if (!eStop && !armed) { jouerSon(SON_START); startRobot(); Serial.println(F("STARTED.")); } return; }
  if (u == "END")   { if (!eStop && armed)  { jouerSon(SON_END);   endRobot();   Serial.println(F("DISARMED.")); } return; }

  if (u == "ATTACK") {
    if (eStop) return;
    if (state == WALKING || state == STOPPING) { Serial.println(F("ATTACK rejected — stop first.")); return; }
    if (!armed) startRobot();
    state = IDLE;
    atNeutral = false;
    jouerSon(SON_ATTAQUE);
    Serial.println(F("Attack: crouch..."));
    goPoseRaw(ATTACK_POSE1_RAW);
    Serial.println(F("Attack: headbutt!"));
    int targets2[JOINT_COUNT];
    for (int j = 0; j < JOINT_COUNT; j++)
      targets2[j] = clampInt(ATTACK_POSE2_RAW[j], SERVO_SOFT_MIN, SERVO_SOFT_MAX);
    moveTargetsSmooth(targets2, 150);
    delay(2000);
    Serial.println(F("Attack: recover..."));
    goPose(POSE_NEUTRAL);
    atNeutral = true;
    Serial.println(F("Attack done."));
    sendStatus();
    return;
  }

  if (u == "DUCKATTACK") {
    if (eStop) return;
    if (state == WALKING || state == STOPPING) { Serial.println(F("DUCKATTACK rejected — stop first.")); return; }
    if (!armed) startRobot();
    state = IDLE;
    atNeutral = false;
    jouerSon(SON_ATTAQUE);
    Serial.println(F("Duck attack: crouch..."));
    goPoseRaw(ATTACK_POSE1_RAW);
    Serial.println(F("Duck attack: headbutt!"));
    int targets2[JOINT_COUNT];
    for (int j = 0; j < JOINT_COUNT; j++)
      targets2[j] = clampInt(ATTACK_POSE2_RAW[j], SERVO_SOFT_MIN, SERVO_SOFT_MAX);
    moveTargetsSmooth(targets2, 150);
    delay(2000);
    Serial.println(F("Duck attack: back to duck..."));
    goPoseRaw(DUCK_RAW);
    Serial.println(F("Duck attack done."));
    sendStatus();
    return;
  }

  if (u == "DUCK") {
    if (eStop) return;
    if (state == WALKING || state == STOPPING) { Serial.println(F("DUCK rejected — stop first.")); return; }
    if (!armed) startRobot();
    state = IDLE;
    atNeutral = false;
    jouerDeuxSons(SON_TRANSITION, SON_CANARD);
    goPoseRaw(DUCK_RAW);
    Serial.println(F("Duck pose."));
    sendStatus();
    return;
  }

  if (u == "WALK")    { applyKey('w'); return; }
  if (u == "STOP")    { applyKey('s'); return; }
  if (u == "NEUTRAL") { applyKey('n'); return; }
  if (u == "ESTOP")   { applyKey('x'); return; }
  if (u == "RESET")   { applyKey('r'); return; }

  if (u.startsWith("WALK=")) {
    if (!armed || eStop) return;
    if (!atNeutral) { Serial.println(F("WALK rejected — press NEUTRAL first.")); return; }
    int n = u.substring(5).toInt();
    n = clampInt(n, 1, 20);
    walkCyclesRemaining = n;
    walkFrameIndex = 0;
    obstacleSonJoue = false;
    atNeutral = false;
    state = WALKING;
    Serial.print(F("WALK: ")); Serial.print(n); Serial.println(F(" cycles."));
    sendStatus();
    return;
  }

  // Step to a single walk frame (for debugging — needs START + NEUTRAL first)
  if (u.startsWith("FRAME=")) {
    if (!armed || eStop) { Serial.println(F("FRAME ignored — not armed.")); return; }
    int n = u.substring(6).toInt();
    n = clampInt(n, 0, WALK_FRAMES - 1);
    state = IDLE;
    atNeutral = false;
    Pose p = scaledPose(WALK_FRAME[n]);
    goPose(p);
    Serial.print(F("Frame ")); Serial.print(n); Serial.println(F(" — send NEUTRAL to return."));
    sendStatus();
    return;
  }

  // Sliders (locked unless IDLE)
  if (u.startsWith("SPEED=")) {
    if (!slidersAllowed()) { Serial.println(F("SPEED ignored — must be IDLE.")); return; }
    int v = u.substring(6).toInt();
    v = clampInt(v, 30, 180);
    DEG_PER_SEC = (float)v;
    Serial.print(F("Speed = ")); Serial.print((int)DEG_PER_SEC); Serial.println(F(" deg/s"));
    return;
  }

  if (u.startsWith("GAIT=")) {
    if (!slidersAllowed()) { Serial.println(F("GAIT ignored — must be IDLE.")); return; }
    int g = u.substring(5).toInt();
    g = clampInt(g, 40, 120);
    GAIT_SCALE = g;
    Serial.print(F("Gait = ")); Serial.print(GAIT_SCALE); Serial.println(F(" %"));
    return;
  }

  // ---- Modules : capteur + audio ----
  if (u == "QUACK") { jouerSon(SON_CANARD); return; }

  if (u.startsWith("SENSOR=")) {
    capteurActif = (u.substring(7).toInt() == 1);
    if (!capteurActif) derniereDist = -1;
    obstacleSonJoue = false;
    Serial.print(F("Capteur ")); Serial.println(capteurActif ? F("ON") : F("OFF"));
    return;
  }

  if (u.startsWith("DIST=")) {
    seuilCm = clampInt(u.substring(5).toInt(), 10, 100);
    Serial.print(F("Seuil = ")); Serial.print(seuilCm); Serial.println(F(" cm"));
    return;
  }

  if (u.startsWith("VOL=")) {
    volumeDfp = clampInt(u.substring(4).toInt(), 0, 30);
    if (dfpOk) dfp.volume(volumeDfp);
    Serial.print(F("Volume = ")); Serial.println(volumeDfp);
    return;
  }

  // ---- Frame Editor ----
  if (u == "FPRINT") { feditPrintAll(); return; }

  if (u == "FEXIT") {
    frameEditMode = false;
    Serial.println(F("Frame edit: exited."));
    return;
  }

  if (u == "FVAL") {
    if (frameEditMode) {
      WALK_FRAME[editFrameIdx] = editPose;
      // Expand cal limits to cover the new values (no margin — exact fit)
      const char* jnames[] = {"RA","RK","RH","LA","LK","LH"};
      for (int j = 0; j < JOINT_COUNT; j++) {
        int deg = logicalToServoDegRaw(j, editPose.cmd[j]);
        if (deg < cal[j].minDeg) {
          cal[j].minDeg = deg;
          Serial.print(F("Cal ")); Serial.print(jnames[j]); Serial.print(F(" minDeg -> ")); Serial.println(deg);
        }
        if (deg > cal[j].maxDeg) {
          cal[j].maxDeg = deg;
          Serial.print(F("Cal ")); Serial.print(jnames[j]); Serial.print(F(" maxDeg -> ")); Serial.println(deg);
        }
      }
      Serial.print(F("Frame ")); Serial.print(editFrameIdx); Serial.println(F(" committed."));
    }
    feditPrintAll();
    return;
  }

  if (u.startsWith("FEDIT=")) {
    if (!armed || eStop) { Serial.println(F("FEDIT: arm first.")); return; }
    int n = clampInt(u.substring(6).toInt(), 0, WALK_FRAMES - 1);
    editFrameIdx  = n;
    editPose      = WALK_FRAME[n];
    frameEditMode = true;
    state         = IDLE;
    atNeutral     = false;
    feditApply();
    Serial.print(F("Editing frame ")); Serial.print(n);
    Serial.println(F(" — FJ=JOINT,DELTA  FJ=J1+J2,DELTA  FVAL  FEXIT"));
    feditPrintFrame(n, editPose);
    return;
  }

  if (u.startsWith("FJ=")) {
    if (!frameEditMode) { Serial.println(F("FJ: send FEDIT=N first.")); return; }
    String body = u.substring(3);

    // Format A: FJ=J1,D1,J2,D2  — two joints, independent deltas
    // Count commas to detect format
    int c1 = body.indexOf(',');
    int c2 = (c1 >= 0) ? body.indexOf(',', c1 + 1) : -1;
    int c3 = (c2 >= 0) ? body.indexOf(',', c2 + 1) : -1;

    if (c1 >= 0 && c2 >= 0 && c3 < 0 && body.indexOf('+') < 0) {
      // Format A: FJ=J1,D1,J2,D2 — two joints, independent deltas
      String n1  = body.substring(0, c1);
      int    d1  = body.substring(c1 + 1, c2).toInt();
      int    c2b = body.lastIndexOf(',');
      String n2  = body.substring(c2 + 1, c2b);
      int    d2  = body.substring(c2b + 1).toInt();
      int j1 = jointByName(n1), j2 = jointByName(n2);
      if (j1 < 0) { Serial.print(F("FJ: unknown — ")); Serial.println(n1); return; }
      if (j2 < 0) { Serial.print(F("FJ: unknown — ")); Serial.println(n2); return; }
      if (!feditAdjust(j1, d1)) { Serial.print(n1); Serial.println(F(": CLAMPED — at servo limit")); }
      else { Serial.print(n1); Serial.print(F("=")); Serial.println(editPose.cmd[j1]); }
      if (!feditAdjust(j2, d2)) { Serial.print(n2); Serial.println(F(": CLAMPED — at servo limit")); }
      else { Serial.print(n2); Serial.print(F("=")); Serial.println(editPose.cmd[j2]); }
    } else {
      // Format B: FJ=JOINT,DELTA  or  FJ=J1+J2,DELTA — same delta
      if (c1 < 0) { Serial.println(F("FJ format: FJ=J,D  or  FJ=J1+J2,D  or  FJ=J1,D1,J2,D2")); return; }
      String jointSpec = body.substring(0, c1);
      int    delta     = body.substring(c1 + 1).toInt();
      int    plusIdx   = jointSpec.indexOf('+');
      int    j1 = -1, j2 = -1;
      if (plusIdx >= 0) {
        j1 = jointByName(jointSpec.substring(0, plusIdx));
        j2 = jointByName(jointSpec.substring(plusIdx + 1));
      } else {
        j1 = jointByName(jointSpec);
      }
      if (j1 < 0) { Serial.print(F("FJ: unknown — ")); Serial.println(jointSpec); return; }
      if (!feditAdjust(j1, delta)) { Serial.print(jointSpec.substring(0, plusIdx >= 0 ? plusIdx : jointSpec.length())); Serial.println(F(": CLAMPED")); }
      else { Serial.print(jointSpec.substring(0, plusIdx >= 0 ? plusIdx : jointSpec.length())); Serial.print(F("=")); Serial.println(editPose.cmd[j1]); }
      if (j2 >= 0) {
        if (!feditAdjust(j2, delta)) { Serial.print(jointSpec.substring(plusIdx + 1)); Serial.println(F(": CLAMPED")); }
        else { Serial.print(jointSpec.substring(plusIdx + 1)); Serial.print(F("=")); Serial.println(editPose.cmd[j2]); }
      }
    }
    feditApply();
    return;
  }

  Serial.print(F("Unknown: ")); Serial.println(line);
}

void readStreamChars(Stream &st, String &buf) {
  while (st.available()) {
    char c = (char)st.read();
    // legacy single-letter commands
    if (c=='a' || c=='w' || c=='s' || c=='n' || c=='x' || c=='r') {
      applyKey(c);
      continue;
    }

    if (c == '\r') continue;
    if (c == '\n') {
      applyLine(buf);
      buf = "";
    } else {
      if (buf.length() < 80) buf += c;
    }
  }
}

String bufUSB;
String bufESP;

// ===================== WALK LOOP =====================
void walkingStep() {
  // Above 75 deg/s, shrink step amplitude proportionally — keeps lean shift
  // rate constant so stability doesn't degrade at higher speeds.
  const float WALK_BASE_SPD = 130.0f;
  int ws = (DEG_PER_SEC > WALK_BASE_SPD)
           ? clampInt((int)((float)GAIT_SCALE * WALK_BASE_SPD / DEG_PER_SEC), 30, GAIT_SCALE)
           : GAIT_SCALE;

  Pose p;
  for (int j = 0; j < JOINT_COUNT; j++)
    p.cmd[j] = (int)((long)WALK_FRAME[walkFrameIndex].cmd[j] * ws / 100L);
  goPose(p);

  delay(50);  // settle — robot physically stabilises before next frame

  walkFrameIndex++;
  if (walkFrameIndex >= WALK_FRAMES) {
    walkFrameIndex = 0;
    walkCyclesRemaining--;
    if (walkCyclesRemaining <= 0) state = STOPPING;
  }
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200); // Mega Serial1: RX1=19, TX1=18

  // Float pins until START (prevents random power-on motion)
  for (int j = 0; j < JOINT_COUNT; j++) pinMode(JOINT_PIN[j], INPUT);

  // capteur ultrason
  pinMode(US_PIN, INPUT);

  // DFPlayer sur Serial3
  Serial3.begin(9600);
  if (dfp.begin(Serial3)) {
    dfpOk = true;
    dfp.volume(volumeDfp);
    Serial.println(F("DFPlayer OK."));
  } else {
    Serial.println(F("DFPlayer non detecte (carte SD ? cablage ?)."));
  }

  Serial.println(F("MEGA READY."));
  printHelp();
}

void loop() {
  // Read both command sources
  readStreamChars(Serial,  bufUSB);
  readStreamChars(Serial1, bufESP);

  // modules (tournent meme si le robot n'est pas arme)
  majCapteur();
  majAudio();

  if (!armed) { delay(20); return; }
  if (state == ESTOP) { delay(50); return; }

  if (state == STOPPING) {
    goPose(POSE_NEUTRAL);
    atNeutral = true;
    state = IDLE;
    Serial.println(F("Stopped at neutral."));
    sendStatus();
  }

  if (state == WALKING) walkingStep();

  delay(10);
}
