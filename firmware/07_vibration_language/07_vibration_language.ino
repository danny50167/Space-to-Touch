/*
 * 07_vibration_language (12/27, 의대 친구 실험, ESP32 전용)
 * 거리 경고를 리듬(R) / 세기(I) / 리듬+세기(RI) 가운데 무엇으로 줄 때 가장 잘 알아듣는지 본다.
 * 설계: 의대 친구의 "장치 코드 변경 안내서". 가운데 모터 하나만 쓴다.
 *
 * 배선은 03과 같다. 모터 25/26/27, 버튼 18 (1 멀다) / 19 (2 가깝다) / 23 (3 매우 가깝다), 다른 쪽 다리는 G.
 *
 * 명령 (치고 Enter. 소문자도 된다)
 *   START P1 R        블록 하나 시작: 연습 6번 → 본시행 24번 → BLOCK END (순서는 아래 순서표)
 *   START S2 C        추가 실험 블록 (참가자 S1~S6, 조건 A / B / C, 순서는 followup_sequences.h)
 *   ERR               바로 앞 시행을 장치 오류로 표시 (같은 번호의 줄이 ERR로 다시 나온다. 나중 줄을 쓴다)
 *   STOP              지금 하는 것을 그만두기
 *   DUMP              지금 참가자의 기록 전부 다시 보기 (Wi-Fi가 끊겼을 때)
 *   PLAY R 1          패턴 하나를 12초 동안 울리기. PLAY A 1 ~ PLAY C 3도 된다 (예비 테스트. 버튼이나 STOP으로 멈춤)
 *   DUTY 60 80 100    I·RI의 1·2·3단계 세기(%) 바꾸기 (A / B / C는 안 바뀐다)
 *   DUTYR 80          R의 고정 세기(%) 바꾸기
 *   SET               지금 설정 보기
 *   MODE LIVE         센서를 켜고 가운데 거리를 1초에 5번 출력, 새 규칙으로 진동
 *   MODE EXP          센서를 쓰지 않는 실험 모드 (켰을 때 상태)
 *   RULE R            LIVE에서 쓸 규칙 (R / I / RI)
 *   MUTE / UNMUTE     LIVE에서 진동 끄기 / 켜기
 *   CHECK P1 R 1      실제 장애물 확인 블록 12번 (끝의 1, 2 = 첫 번째 / 두 번째 규칙의 순서표)
 *                     상자를 놓고 UNMUTE → 버튼을 누르거나 4초가 지나면 저절로 꺼진다
 *
 * 세기 100% = PWM 150 (255가 아니다). 모터가 3V 정격일 수 있어 5V 전원에서 150을 넘기지 않는다.
 * DUTY로 바꾼 값은 전원을 끄면 처음 값으로 돌아간다. 확정하면 아래 상수를 고친다.
 */

#if !defined(ARDUINO_ARCH_ESP32)
#error "07은 ESP32에서만 쓴다"
#endif

#include <Wire.h>
#include "wifi_log.h"
#include <VL53L1X.h>
#include "followup_sequences.h"  // 추가 실험 S1~S6의 순서

// ===== 진동 언어 설정 =====
const uint16_t PULSE_MS = 150;        // 펄스 길이. 12/27: 100에서 RI 1단계가 약해 늘림
const uint16_t INTERVAL_FAR = 1000;   // 1단계 간격 (시작 → 다음 시작)
const uint16_t INTERVAL_NEAR = 400;   // 2단계 간격 (3단계는 연속)
int dutyFixedR = 80;                  // R의 고정 세기(%). I/RI의 2단계와 같게 둔다
int dutyLevel[3] = {60, 80, 100};     // I/RI의 단계별 세기(%). 12/27: 40/70/100에서 RI 1단계가 안 느껴져 올림
const uint8_t PWM_AT_100 = 150;       // 세기 100%의 PWM 값. 더 올리지 않는다

const uint16_t DIST_MM[3] = {2000, 1300, 700};  // 이보다 가까우면 1 / 2 / 3단계
const uint16_t HYST_MM = 100;                   // 멀어질 때 여유 거리

// ===== 실험 설정 =====
const uint16_t MAX_STIMULUS_MS = 4000;  // 답이 없으면 여기서 멈추고 무응답
const uint16_t REST_MIN_MS = 2000;
const uint16_t REST_MAX_MS = 4000;
const uint16_t PLAY_MS = 12000;
const uint8_t DEBOUNCE_MS = 25;

const uint8_t MOTOR_PINS[3] = {25, 26, 27};
const uint8_t CENTER = 1;
const uint8_t BUTTON_PINS[3] = {18, 19, 23};
const uint8_t MUX_ADDR = 0x70;
const uint16_t NO_TARGET = 0xFFFF;

enum Rule : uint8_t { R, I, RI, COND_A, COND_B, COND_C };
const char *const RULE_NAMES[6] = {"R", "I", "RI", "A", "B", "C"};

// ===== 추가 실험 조건 A / B / C (리듬과 세기가 함께 바뀐다. 3단계는 연속) =====
const uint16_t COND_INTERVAL[3][2] = {{1000, 400}, {750, 300}, {750, 300}};     // 1, 2단계 간격
const uint8_t COND_DUTY[3][3] = {{60, 80, 100}, {60, 80, 100}, {80, 90, 100}};  // 1, 2, 3단계 세기(%)
const uint8_t FOLLOWUP = 100;  // 참가자 번호: P1~P4 = 1~4, S1~S6 = 101~106
const uint8_t *const FU_PRAC[6][3] = {
  {S1_B1_PRAC, S1_B2_PRAC, S1_B3_PRAC}, {S2_B1_PRAC, S2_B2_PRAC, S2_B3_PRAC},
  {S3_B1_PRAC, S3_B2_PRAC, S3_B3_PRAC}, {S4_B1_PRAC, S4_B2_PRAC, S4_B3_PRAC},
  {S5_B1_PRAC, S5_B2_PRAC, S5_B3_PRAC}, {S6_B1_PRAC, S6_B2_PRAC, S6_B3_PRAC}};
const uint8_t *const FU_MAIN[6][3] = {
  {S1_B1_MAIN, S1_B2_MAIN, S1_B3_MAIN}, {S2_B1_MAIN, S2_B2_MAIN, S2_B3_MAIN},
  {S3_B1_MAIN, S3_B2_MAIN, S3_B3_MAIN}, {S4_B1_MAIN, S4_B2_MAIN, S4_B3_MAIN},
  {S5_B1_MAIN, S5_B2_MAIN, S5_B3_MAIN}, {S6_B1_MAIN, S6_B2_MAIN, S6_B3_MAIN}};

const uint8_t PRACTICE = 6;
const uint8_t MAIN_TRIALS = 24;
// 안내서 부록의 순서표. [참가자][규칙 R, I, RI] = 연습 6번 + 본시행 24번
const char *const ORDERS[4][3] = {
  {"123213" "331231333221" "221112312321",
   "332112" "321211132113" "113232323322",
   "133122" "222131232212" "311131333231"},
  {"132312" "113212213323" "211132233132",
   "123312" "322311122122" "121231333133",
   "211332" "233223312122" "131231231131"},
  {"131223" "313212313311" "123223132122",
   "221133" "332313121233" "323112122211",
   "312231" "223331312111" "213233223211"},
  {"233112" "332131122232" "112332331211",
   "113223" "131233223231" "122113113232",
   "231231" "323311221132" "332233211211"},
};
// 실제 장애물 확인 블록 (첫 번째 / 두 번째 규칙)
const uint8_t CHECK_TRIALS = 12;
const char *const CHECK_ORDERS[2] = {"213312132231", "321132312123"};

struct Trial {
  uint8_t rule, no, target;   // target = 정답(의도) 단계
  uint8_t answer;             // 0 = 무응답
  bool practice, error, check;
  uint8_t sensorLevel;        // 확인 블록에서만
  uint16_t mm;
  uint32_t startMs, buttonMs;
};
const uint16_t MAX_TRIALS = 240;
Trial trials[MAX_TRIALS];
uint16_t trialCount = 0;
uint8_t participant = 0;      // 1~4 = P1~P4, 101~106 = S1~S6, 0 = 아직 없음

enum State : uint8_t { IDLE, PLAY, REST, STIM, WAIT_BOX };
State state = IDLE;
bool checkBlock = false;      // 지금 블록이 확인 블록인지
uint8_t blockRule = R;
uint8_t blockSet = 0;         // 확인 블록의 순서표 번호
uint8_t trialIdx = 0;
Trial cur;
uint32_t restStart = 0;
uint16_t restMs = 0;
bool restWarned = false;
uint32_t playStart = 0;
uint8_t playRule = R, playLevel = 1;

bool live = false;
bool muted = false;
uint8_t liveRule = R;
VL53L1X sensor;
uint16_t rawMm = NO_TARGET, filteredMm = NO_TARGET;
uint16_t history[3] = {NO_TARGET, NO_TARGET, NO_TARGET};
uint8_t historyIdx = 0;
uint8_t liveLevel = 0;        // 지금 울리는 단계
uint8_t wantLevel = 0;        // 거리로 정한 단계 (멀어질 때는 지금 주기를 마친 뒤 liveLevel에 옮긴다)
uint32_t patternStart = 0;
uint32_t lastSensorMs = 0;

// ───── 진동 ─────
void motorPercent(int percent) {
  analogWrite(MOTOR_PINS[CENTER], (percent * PWM_AT_100 + 50) / 100);
}

uint16_t intervalOf(uint8_t rule, uint8_t level) {  // 0 = 연속
  if (rule == I || level == 3) return 0;
  if (rule >= COND_A) return COND_INTERVAL[rule - COND_A][level - 1];
  return level == 1 ? INTERVAL_FAR : INTERVAL_NEAR;
}

int dutyOf(uint8_t rule, uint8_t level) {  // 세기(%)
  if (rule >= COND_A) return COND_DUTY[rule - COND_A][level - 1];
  return rule == R ? dutyFixedR : dutyLevel[level - 1];
}

void drive(uint8_t rule, uint8_t level, uint32_t elapsed) {
  if (level == 0) {
    motorPercent(0);
    return;
  }
  uint16_t interval = intervalOf(rule, level);
  bool on = interval == 0 || elapsed % interval < PULSE_MS;
  motorPercent(on ? dutyOf(rule, level) : 0);
}

// ───── 버튼 ─────
bool anyButtonDown() {
  for (uint8_t i = 0; i < 3; i++) {
    if (digitalRead(BUTTON_PINS[i]) == LOW) return true;
  }
  return false;
}

uint8_t pressBtn = 0;         // 지금 눌린 것으로 보이는 버튼 (1~3)
uint32_t pressMs = 0;         // 처음 눌린 순간
bool pressTaken = false;

void resetButtons() { pressBtn = 0; pressTaken = false; }

// 새로 눌린 버튼 1~3을 한 번만 돌려준다. 누른 순간은 pressMs (25 ms 이어져야 진짜로 본다)
uint8_t buttonEvent() {
  uint32_t now = millis();
  if (pressBtn != 0) {
    if (digitalRead(BUTTON_PINS[pressBtn - 1]) != LOW) {
      resetButtons();
    } else if (!pressTaken && now - pressMs >= DEBOUNCE_MS) {
      pressTaken = true;
      return pressBtn;
    }
    return 0;
  }
  for (uint8_t i = 0; i < 3; i++) {
    if (digitalRead(BUTTON_PINS[i]) == LOW) {
      pressBtn = i + 1;
      pressMs = now;
      break;
    }
  }
  return 0;
}

// ───── 기록 ─────
void printTrialHeader(bool check) {
  Log.println(check ? "참가자,조건,시행번호,의도단계,센서거리mm,센서단계,자극시작ms,버튼ms,응답"
                    : "참가자,조건,구분,시행번호,정답단계,자극시작ms,버튼ms,응답");
}

void printPerson() {
  Log.print(participant > FOLLOWUP ? 'S' : 'P');
  Log.print(participant % FOLLOWUP);
}

void printTrial(const Trial &t) {
  printPerson();
  Log.print(',');
  Log.print(RULE_NAMES[t.rule]);
  Log.print(',');
  if (t.check) {
    if (t.error) Log.print("ERR ");
  } else {
    Log.print(t.error ? "ERR" : t.practice ? "PRAC" : "MAIN");
    Log.print(',');
  }
  Log.print(t.no);
  Log.print(',');
  Log.print(t.target);
  Log.print(',');
  if (t.check) {
    if (t.mm == NO_TARGET) Log.print(-1);
    else Log.print(t.mm);
    Log.print(',');
    Log.print(t.sensorLevel);
    Log.print(',');
  }
  Log.print(t.startMs);
  Log.print(',');
  if (t.answer) Log.print(t.buttonMs);
  Log.print(',');
  if (t.answer) Log.print(t.answer);
  Log.println();
}

void printSettings() {
  Log.print("# 설정: R 세기 ");
  Log.print(dutyFixedR);
  Log.print("%, I/RI 세기 ");
  for (uint8_t i = 0; i < 3; i++) {
    Log.print(dutyLevel[i]);
    Log.print(i < 2 ? "/" : "%");
  }
  Log.print(", 간격 ");
  Log.print(INTERVAL_FAR);
  Log.print('/');
  Log.print(INTERVAL_NEAR);
  Log.print(" ms, 펄스 ");
  Log.print(PULSE_MS);
  Log.print(" ms, 100% = PWM ");
  Log.println(PWM_AT_100);
}

// 블록을 시작할 때: # 설정: 조건 B, 간격 750/300 ms, 세기 60/80/100%, 펄스 150 ms, 제한 4000 ms
void printBlockSettings(uint8_t rule) {
  Log.print("# 설정: 조건 ");
  Log.print(RULE_NAMES[rule]);
  Log.print(", 간격 ");
  if (rule == I) {
    Log.print("연속");
  } else {
    Log.print(intervalOf(rule, 1));
    Log.print('/');
    Log.print(intervalOf(rule, 2));
    Log.print(" ms");
  }
  Log.print(", 세기 ");
  for (uint8_t level = 1; level <= 3; level++) {
    Log.print(dutyOf(rule, level));
    Log.print(level < 3 ? "/" : "%");
  }
  Log.print(", 펄스 ");
  Log.print(PULSE_MS);
  Log.print(" ms, 제한 ");
  Log.print(MAX_STIMULUS_MS);
  Log.println(" ms");
}

void dump() {
  if (trialCount == 0) {
    Log.println("# 아직 기록이 없음");
    return;
  }
  Log.println("# 다시 보기 시작");
  for (uint16_t i = 0; i < trialCount; i++) {
    if (i == 0 || trials[i].check != trials[i - 1].check) printTrialHeader(trials[i].check);
    printTrial(trials[i]);
  }
  Log.println("# 다시 보기 끝");
}

// ───── 센서 ─────
uint8_t rawLevel(uint16_t mm) {
  uint8_t lv = 0;
  for (uint8_t k = 0; k < 3; k++) {
    if (mm < DIST_MM[k]) lv = k + 1;
  }
  return lv;
}

uint8_t nextLevel(uint16_t mm, uint8_t prev) {
  uint8_t now = rawLevel(mm);
  if (now >= prev) return now;
  uint8_t held = rawLevel(mm == NO_TARGET || mm <= HYST_MM ? mm : mm - HYST_MM);
  return held < prev ? held : prev;
}

uint16_t median3(uint16_t a, uint16_t b, uint16_t c) {
  return max(min(a, b), min(max(a, b), c));
}

bool startSensor() {
  Wire.beginTransmission(MUX_ADDR);
  Wire.write(1 << CENTER);
  if (Wire.endTransmission() != 0) return false;
  sensor = VL53L1X();
  sensor.setTimeout(80);
  if (!sensor.init()) return false;
  sensor.setDistanceMode(VL53L1X::Long);
  sensor.setMeasurementTimingBudget(50000);
  sensor.startContinuous(50);
  for (uint8_t i = 0; i < 3; i++) history[i] = NO_TARGET;
  rawMm = filteredMm = NO_TARGET;
  wantLevel = liveLevel = 0;
  lastSensorMs = millis();
  return sensor.last_status == 0;
}

void readSensor() {
  uint32_t now = millis();
  if (now - lastSensorMs > 500) {  // 멈춤: 1초마다 다시 켠다
    static uint32_t lastTry = 0;
    if (state == STIM || now - lastTry < 1000) return;
    motorPercent(0);
    rawMm = filteredMm = NO_TARGET;  // 멈추기 전 거리가 남아 보이지 않게 한다
    wantLevel = liveLevel = 0;
    bool ok = startSensor();
    lastTry = millis();
    if (!ok) lastSensorMs = lastTry - 501;
    Log.println(ok ? "# 가운데 센서를 다시 켬" : "# 가운데 센서를 찾을 수 없음. 다시 찾는 중");
    return;
  }
  if (!sensor.dataReady()) return;
  uint16_t mm = sensor.read(false);
  if (sensor.last_status != 0) return;
  if (sensor.ranging_data.range_status != VL53L1X::RangeValid) mm = NO_TARGET;
  lastSensorMs = now;
  rawMm = mm;
  history[historyIdx] = mm;
  historyIdx = (historyIdx + 1) % 3;
  filteredMm = median3(history[0], history[1], history[2]);
  wantLevel = nextLevel(filteredMm, wantLevel);
}

// 가까워지면 바로, 멀어지면 지금 주기를 마친 뒤 단계를 바꾼다
void driveLive(uint8_t rule) {
  uint32_t now = millis();
  if (wantLevel != liveLevel) {
    uint16_t interval = liveLevel == 0 ? 0 : intervalOf(rule, liveLevel);
    bool cycleDone = interval == 0 || (now - patternStart) % interval + 5 >= interval;
    if (wantLevel > liveLevel || cycleDone) {
      liveLevel = wantLevel;
      patternStart = now;
    }
  }
  drive(rule, liveLevel, now - patternStart);
}

void printLive() {
  static uint32_t last = 0;
  if (checkBlock || millis() - last < 200) return;
  last = millis();
  Log.print(last);
  Log.print(',');
  Log.print(rawMm == NO_TARGET ? -1 : (int)rawMm);
  Log.print(',');
  Log.print(filteredMm == NO_TARGET ? -1 : (int)filteredMm);
  Log.print(',');
  Log.println(wantLevel);
}

// ───── 시행 ─────
void stopAll() {
  motorPercent(0);
  state = IDLE;
  checkBlock = false;
}

void beginRest() {
  state = REST;
  restMs = random(REST_MIN_MS, REST_MAX_MS + 1);
  restStart = millis();
  restWarned = false;
}

void askForBox() {
  state = WAIT_BOX;
  char target = CHECK_ORDERS[blockSet][trialIdx];
  Log.print("# 시행 ");
  Log.print(trialIdx + 1);
  Log.print("/12: 상자를 ");
  Log.print(target);
  Log.println(target == '1' ? "단계(약 1.6 m)에 놓고 UNMUTE" : target == '2' ? "단계(약 1.0 m)에 놓고 UNMUTE"
                                                                : "단계(약 0.4 m)에 놓고 UNMUTE");
}

// 추가 실험: 그 조건이 참가자의 몇 번째 블록인지 (0~2)
uint8_t followupBlock(uint8_t person, uint8_t rule) {
  const char *order = FU_ORDER[person - FOLLOWUP];
  return strchr(order, RULE_NAMES[rule][0]) - order;
}

// 지금 블록의 idx번째 정답 단계 (0~5 연습, 6~29 본시행)
uint8_t targetAt(uint8_t idx) {
  if (participant < FOLLOWUP) return ORDERS[participant - 1][blockRule][idx] - '0';
  uint8_t s = participant - FOLLOWUP - 1;
  uint8_t b = followupBlock(participant, blockRule);
  return idx < PRACTICE ? FU_PRAC[s][b][idx] : FU_MAIN[s][b][idx - PRACTICE];
}

void startStimulus() {
  cur = Trial();
  cur.rule = blockRule;
  cur.check = checkBlock;
  if (checkBlock) {
    cur.no = trialIdx + 1;
    cur.target = CHECK_ORDERS[blockSet][trialIdx] - '0';
    // 상자를 옮기던 때의 여유 거리가 남지 않게 지금 거리로 단계를 새로 정한다
    wantLevel = liveLevel = rawLevel(filteredMm);
    cur.mm = filteredMm;
    cur.sensorLevel = liveLevel;
  } else {
    cur.practice = trialIdx < PRACTICE;
    cur.no = cur.practice ? trialIdx + 1 : trialIdx - PRACTICE + 1;
    cur.target = targetAt(trialIdx);
  }
  resetButtons();
  state = STIM;
  cur.startMs = patternStart = millis();
  drive(blockRule, checkBlock ? liveLevel : cur.target, 0);
}

void finishTrial(uint8_t answer) {
  motorPercent(0);
  cur.answer = answer;
  cur.buttonMs = pressMs;
  if (trialCount < MAX_TRIALS) trials[trialCount++] = cur;
  else Log.println("# 기억 공간이 가득 참. 이 줄은 DUMP에 안 나온다");
  printTrial(cur);
  trialIdx++;
  if (trialIdx >= (checkBlock ? CHECK_TRIALS : PRACTICE + MAIN_TRIALS)) {
    stopAll();
    Log.println("BLOCK END");
  } else if (checkBlock) {
    askForBox();
  } else {
    if (trialIdx == PRACTICE) Log.println("# 연습 끝, 본시행 시작");
    beginRest();
  }
}

void tick() {
  uint32_t now = millis();
  if (live && state != PLAY) {
    readSensor();
    printLive();
  }

  if (state == REST) {
    // 쉬는 동안 누른 버튼은 기록하지 않는다. 눌린 채로는 다음 진동을 시작하지 않는다
    if (anyButtonDown()) {
      if (now - restStart >= restMs) {
        if (!restWarned && now - restStart > restMs + 2000UL) {
          Log.println("# 버튼이 계속 눌려 있음. 떼면 이어서 한다");
          restWarned = true;
        }
        pressBtn = 4;  // 떼고 나서 0.5초 뒤에 시작하게 표시
      }
    } else if (pressBtn == 4) {
      pressBtn = 0;
      restStart = now;
      restMs = 500;
    } else if (now - restStart >= restMs) {
      startStimulus();
    }
  } else if (state == STIM) {
    uint8_t b = buttonEvent();
    if (b) {
      finishTrial(b);
    } else if (now - cur.startMs >= MAX_STIMULUS_MS && pressBtn == 0) {
      finishTrial(0);
    } else if (now - cur.startMs >= MAX_STIMULUS_MS) {
      motorPercent(0);  // 제한 시간 직전에 누르기 시작한 버튼은 끝까지 확인한다
    } else if (checkBlock) {
      driveLive(blockRule);
    } else {
      drive(blockRule, cur.target, now - cur.startMs);
    }
  } else if (state == PLAY) {
    uint8_t b = buttonEvent();
    if (b) {
      Log.print("# 버튼 ");
      Log.println(b);
    }
    if (b || now - playStart >= PLAY_MS) stopAll();
    else drive(playRule, playLevel, now - playStart);
  } else if (state == IDLE) {
    uint8_t b = buttonEvent();
    if (b) {
      Log.print("# 버튼 ");
      Log.println(b);
    }
    if (live && !muted) driveLive(liveRule);
    else motorPercent(0);
  }
}

// ───── 명령 ─────
int parseRule(const char *s) {
  for (int i = 0; s && i < 3; i++) {
    if (strcmp(s, RULE_NAMES[i]) == 0) return i;
  }
  return -1;
}

int parseCond(const char *s) {  // 추가 실험 조건 A / B / C
  if (s && s[0] >= 'A' && s[0] <= 'C' && s[1] == 0) return COND_A + (s[0] - 'A');
  return -1;
}

int parseFollowup(const char *s) {  // S1~S6 → 101~106
  if (s && s[0] == 'S' && s[1] >= '1' && s[1] <= '6' && s[2] == 0) return FOLLOWUP + (s[1] - '0');
  return 0;
}

int parsePerson(const char *s) {
  if (s && s[0] == 'P' && s[1] >= '1' && s[1] <= '4' && s[2] == 0) return s[1] - '0';
  return 0;
}

void beginBlock(int person, int rule, bool check) {
  if (person != participant) {  // 새 참가자: 앞 사람 기록을 비운다
    participant = person;
    trialCount = 0;
  }
  motorPercent(0);
  blockRule = rule;
  checkBlock = check;
  trialIdx = 0;
  // 숫자로 시작하는 줄이 하나도 없으면 예전 데이터받기.command가 파일을 지운다. 그래서 시각을 앞에 쓴다
  Log.print(millis());
  Log.print(",BLOCK START,");
  printPerson();
  Log.print(',');
  Log.println(RULE_NAMES[rule]);
  printBlockSettings(rule);
  printTrialHeader(check);
}

void badCommand() { Log.println("# 못 알아들음. 예: START P1 R / START S2 C / PLAY RI 2 / DUTY 60 80 100 / MODE LIVE / CHECK P1 R 1"); }

void runCommand(char *line) {
  for (char *p = line; *p; p++) *p = toupper(*p);
  char *a[5] = {};
  int n = 0;
  for (char *p = strtok(line, " \t"); p && n < 5; p = strtok(nullptr, " \t")) a[n++] = p;
  if (n == 0) return;
  bool busy = state != IDLE && state != PLAY;

  if (!strcmp(a[0], "STOP")) {
    if (busy) Log.println("# 블록을 그만둠. 위에 나온 줄까지만 기록됨");
    stopAll();
    muted = true;
    if (live) Log.println("# 진동 끔 (UNMUTE로 켠다)");
  } else if (!strcmp(a[0], "ERR")) {
    if (trialCount == 0) {
      Log.println("# 표시할 시행이 없음");
    } else if (state == STIM) {
      Log.println("# 지금 울리는 중. 이 시행이 끝난 뒤 다시 친다");
    } else {
      trials[trialCount - 1].error = true;
      printTrial(trials[trialCount - 1]);
    }
  } else if (!strcmp(a[0], "UNMUTE") && state == WAIT_BOX) {
    if (millis() - lastSensorMs > 500) Log.println("# 센서 값이 안 나옴. 다시 나오면 UNMUTE");
    else if (anyButtonDown()) Log.println("# 버튼이 눌려 있음. 떼고 다시 UNMUTE");
    else startStimulus();
  } else if (busy) {
    Log.println("# 블록 진행 중. 그만두려면 STOP");
  } else if (!strcmp(a[0], "START") && parsePerson(a[1]) && parseRule(a[2]) >= 0) {
    live = false;
    beginBlock(parsePerson(a[1]), parseRule(a[2]), false);
    beginRest();
  } else if (!strcmp(a[0], "START") && parseFollowup(a[1]) && parseCond(a[2]) >= 0) {
    live = false;
    beginBlock(parseFollowup(a[1]), parseCond(a[2]), false);
    beginRest();
  } else if (!strcmp(a[0], "CHECK") && parsePerson(a[1]) && parseRule(a[2]) >= 0 && a[3] &&
             (!strcmp(a[3], "1") || !strcmp(a[3], "2"))) {
    if (!live) {
      Log.println("# 먼저 MODE LIVE");
      return;
    }
    blockSet = a[3][0] - '1';
    beginBlock(parsePerson(a[1]), parseRule(a[2]), true);
    askForBox();
  } else if (!strcmp(a[0], "PLAY") && n >= 2) {
    int rule = n >= 3 ? parseRule(a[1]) : liveRule;
    if (rule < 0) rule = parseCond(a[1]);
    int level = atoi(a[n - 1]);
    if (rule < 0 || level < 1 || level > 3) return badCommand();
    playRule = rule;
    playLevel = level;
    Log.print("# 재생: ");
    Log.print(RULE_NAMES[rule]);
    Log.print(' ');
    Log.println(level);
    resetButtons();
    playStart = millis();
    state = PLAY;
  } else if (!strcmp(a[0], "DUTY") && n == 4) {
    int v[3];
    for (int i = 0; i < 3; i++) {
      v[i] = atoi(a[i + 1]);
      if (v[i] < 1 || v[i] > 100) return badCommand();
    }
    for (int i = 0; i < 3; i++) dutyLevel[i] = v[i];
    printSettings();
  } else if (!strcmp(a[0], "DUTYR") && n == 2 && atoi(a[1]) >= 1 && atoi(a[1]) <= 100) {
    dutyFixedR = atoi(a[1]);
    printSettings();
  } else if (!strcmp(a[0], "SET")) {
    printSettings();
  } else if (!strcmp(a[0], "DUMP")) {
    dump();
  } else if (!strcmp(a[0], "MODE") && a[1] && !strcmp(a[1], "LIVE")) {
    stopAll();
    live = true;
    muted = false;
    if (!startSensor()) {
      lastSensorMs = millis() - 501;
      Log.println("# 가운데 센서를 찾을 수 없음. 다시 찾는 중");
    }
    Log.println("# LIVE. 열: 시간ms,원래mm,필터mm,단계 (-1 = 감지 없음)");
  } else if (!strcmp(a[0], "MODE") && a[1] && !strcmp(a[1], "EXP")) {
    stopAll();
    live = false;
    Log.println("# EXP");
  } else if (!strcmp(a[0], "RULE") && parseRule(a[1]) >= 0) {
    liveRule = parseRule(a[1]);
    Log.print("# 규칙: ");
    Log.println(RULE_NAMES[liveRule]);
  } else if (!strcmp(a[0], "MUTE")) {
    muted = true;
    Log.println("# 진동 끔");
  } else if (!strcmp(a[0], "UNMUTE")) {
    muted = false;
    wantLevel = liveLevel = rawLevel(filteredMm);
    patternStart = millis();
    Log.println("# 진동 켬");
  } else {
    badCommand();
  }
}

void readCommands() {
  static char line[48];
  static uint8_t len = 0;
  while (Log.available()) {
    char c = Log.read();
    if (c == '\n' || c == '\r') {
      line[len] = 0;
      len = 0;
      runCommand(line);
    } else if (len < sizeof(line) - 1) {
      line[len++] = c;
    }
  }
}

void setup() {
  for (uint8_t i = 0; i < 3; i++) {
    pinMode(MOTOR_PINS[i], OUTPUT);
    analogWrite(MOTOR_PINS[i], 0);  // 양쪽 모터는 끝까지 끈 채로 둔다
    pinMode(BUTTON_PINS[i], INPUT_PULLUP);
  }
  Log.begin(115200);
  Wire.begin();
  Log.println("# 07 진동 언어 실험. START P1 R 로 시작, PLAY R 1 로 패턴 확인");
  printSettings();
}

void loop() {
  readCommands();
  tick();
  delay(1);
}
