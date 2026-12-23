/*
 * 03_motor_localization_test
 * 진동 위치 인식 실험: 무작위 모터를 울리고, 참가자가 몇 번 모터였는지 답한다.
 * 착용 부위(이마 / 팔뚝 / 복부)마다 실험해서 정확도를 비교한다.
 *
 * 모터 번호 (참가자가 답하는 번호는 1~3)
 *   왼쪽  가운데  오른쪽
 *    1      2      3
 *
 * 배선: docs/wiring.md 2장. 모터 0~2 → ESP32 25, 26, 27 (Mega 2, 3, 5 / Uno 3, 5, 6)
 *   맥북과는 Wi-Fi(SpaceToTouch)로 연결한다. USB(115200 baud)로도 똑같이 된다 (docs/esp32.md 3장).
 *
 * 명령 (글자를 치고 Enter)
 *   대기 상태:
 *     1~3 : 해당 모터를 1초 진동 (배선 확인용)
 *     + / - : 진동 세기(듀티) 조절 (계속 진동 중이면 바로 바뀐다)
 *     v   : 마지막으로 고른 모터(처음엔 1번)를 계속 진동 / 다시 v → 멈춤
 *           phyphox 진동수 측정, 진동 격리 측정용 (docs/experiments.md)
 *     p   : 마지막 실험 결과 다시 보기 (Wi-Fi가 끊겨 결과를 놓쳤을 때)
 *     t   : 실험 시작 (모터마다 TRIALS_PER_MOTOR번, 무작위 순서)
 *     m   : 의대 친구 실험 (아래 "거리 경고 읽기 실험")
 *   실험 중:
 *     1~3 : 참가자의 답 입력 (실험자가 대신 입력)
 *     r   : 같은 자극 다시 주기
 *
 * 거리 경고 읽기 실험 (m, 12/23 추가)
 *   질문: 거리 경고를 리듬 / 세기 / 리듬+세기로 줄 때 어느 쪽을 더 빠르고 정확하게 읽을까?
 *   가운데 모터 하나로 1 멀다 / 2 가깝다 / 3 아주 가깝다를 무작위로 울린다 (방식마다 15번).
 *   참가자가 버튼을 누르는 순간 답과 반응 시간을 적는다.
 *     버튼 3개: ESP32 18 (1 멀다), 19 (2 가깝다), 23 (3 아주 가깝다). 다른 쪽 다리는 G. 저항은 필요 없다.
 *   맥북에서 1~3을 쳐도 답이 되지만, 사람이 옮겨 치는 시간이 섞이므로 반응 시간으로 쓰지 않는다
 *     (입력 칸에 key로 적힌다).
 *   순서: m → 참가자 번호 1~6 → 방식마다 [연습: 1~3으로 들려주기 → g → 15번] × 3
 *   실험 중: x 답 없음(0으로 적는다), q 그만두기
 *
 * 결과: 정확도, 혼동 행렬, 시행별 CSV → 엑셀에 붙여넣어 분석
 *
 * 주의: 코인 모터는 소리가 나므로 참가자가 소리로 위치를 맞힐 수 있다.
 *       참가자는 안대와 함께 이어폰으로 백색소음을 듣게 한다 (실험 설계의 통제 변인).
 */

#include "wifi_log.h"

#if defined(ARDUINO_ARCH_ESP32)
const uint8_t MOTOR_PINS[] = {25, 26, 27};
#elif defined(ARDUINO_AVR_MEGA2560)
const uint8_t MOTOR_PINS[] = {2, 3, 5};
#else  // Uno
const uint8_t MOTOR_PINS[] = {3, 5, 6};
#endif

const uint8_t NUM_MOTORS = sizeof(MOTOR_PINS);
const uint8_t TRIALS_PER_MOTOR = 10;  // 모터 3개 × 10번 = 부위마다 30회
const uint8_t NUM_TRIALS = NUM_MOTORS * TRIALS_PER_MOTOR;
const uint16_t STIMULUS_MS = 400;

uint8_t duty = 150;  // 0~255. 모듈의 모터가 3V 정격이면 5V 전원에서 약 150 이하 권장 (보드가 달라도 같다)

uint8_t lastMotor = 0;      // 1~3으로 마지막에 고른 모터 (v 명령이 쓴다)
bool continuous = false;    // v 명령으로 계속 진동 중인지

uint8_t order[NUM_TRIALS];
uint8_t answers[NUM_TRIALS];
bool hasResults = false;    // p 명령으로 다시 보여 줄 결과가 있는지

// ---- 거리 경고 읽기 실험 (m) ----
#if defined(ARDUINO_ARCH_ESP32)
const uint8_t BUTTON_PINS[3] = {18, 19, 23};  // 1 멀다, 2 가깝다, 3 아주 가깝다
#elif defined(ARDUINO_AVR_MEGA2560)
const uint8_t BUTTON_PINS[3] = {22, 23, 24};
#else  // Uno
const uint8_t BUTTON_PINS[3] = {7, 8, 9};
#endif

const uint8_t READ_MOTOR = 1;           // 가운데 모터
const uint8_t REPEATS_PER_LEVEL = 5;    // 단계 3개 × 5번 = 방식마다 15번
const uint8_t READ_TRIALS = 3 * REPEATS_PER_LEVEL;
const uint16_t MAX_STIMULUS_MS = 5000;  // 답이 없으면 여기까지만 울린다
const uint16_t WAIT_MIN_MS = 1000;      // 다음 진동까지 무작위로 기다린다 (미리 맞춰 누르지 못하게)
const uint16_t WAIT_MAX_MS = 2500;
const uint8_t FULL_DUTY = 150;                      // 리듬 방식의 세기 (04의 MAX_DUTY와 같다)
const uint8_t LEVEL_DUTY[3] = {70, 110, 150};       // 세기 방식의 단계 값. 먼저 느껴 보고 고친다
const uint16_t LEVEL_ON_MS[3] = {80, 80, 1};        // 리듬은 04와 같다
const uint16_t LEVEL_PERIOD_MS[3] = {700, 300, 1};  // 3단계는 쉬지 않고 울린다

const char *const MODE_NAMES[3] = {"rhythm", "intensity", "both"};
// 참가자마다 방식 순서를 바꿔 순서 효과를 나눈다 (0 리듬, 1 세기, 2 리듬+세기)
const uint8_t MODE_ORDER[6][3] = {{0, 1, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}, {0, 2, 1}, {1, 0, 2}};

struct ReadTrial {
  uint8_t mode, actual, answer;  // answer 0 = 답 없음
  bool button;                   // 버튼으로 답했는지
  uint32_t rtMs;
};
ReadTrial readTrials[3 * READ_TRIALS];
uint8_t readCount = 0;
uint8_t participant = 0;

void vibrate(uint8_t motor, uint16_t ms) {
  analogWrite(MOTOR_PINS[motor], duty);
  delay(ms);
  analogWrite(MOTOR_PINS[motor], 0);
}

// 1~NUM_MOTORS 입력을 기다린다. 'r'이 오면 자극을 다시 준다.
uint8_t waitAnswer(uint8_t motor) {
  while (true) {
    if (!Log.available()) continue;
    char c = Log.read();
    if (c >= '1' && c < '1' + NUM_MOTORS) return c - '1';
    if (c == 'r') vibrate(motor, STIMULUS_MS);
  }
}

void shuffleOrder() {
  for (uint8_t i = 0; i < NUM_TRIALS; i++) order[i] = i % NUM_MOTORS;
  for (uint8_t i = NUM_TRIALS - 1; i > 0; i--) {
    uint8_t j = random(i + 1);
    uint8_t tmp = order[i];
    order[i] = order[j];
    order[j] = tmp;
  }
}

void printResults() {
  uint8_t confusion[NUM_MOTORS][NUM_MOTORS] = {};
  uint8_t correct = 0;
  for (uint8_t t = 0; t < NUM_TRIALS; t++) {
    confusion[order[t]][answers[t]]++;
    if (order[t] == answers[t]) correct++;
  }

  Log.print(F("# 정확도: "));
  Log.print(correct);
  Log.print('/');
  Log.print(NUM_TRIALS);
  Log.print(F(" = "));
  Log.print(100.0 * correct / NUM_TRIALS, 1);
  Log.print(F("%   (듀티 "));
  Log.print(duty);
  Log.println(')');

  Log.println(F("# 혼동 행렬 (행: 실제 모터, 열: 참가자 답)"));
  Log.println(F("#     1  2  3"));
  for (uint8_t i = 0; i < NUM_MOTORS; i++) {
    Log.print(F("#  "));
    Log.print(i + 1);
    for (uint8_t j = 0; j < NUM_MOTORS; j++) {
      Log.print(confusion[i][j] < 10 ? F("  ") : F(" "));
      Log.print(confusion[i][j]);
    }
    Log.println();
  }

  Log.println(F("trial,actual,answer"));
  for (uint8_t t = 0; t < NUM_TRIALS; t++) {
    Log.print(t + 1);
    Log.print(',');
    Log.print(order[t] + 1);
    Log.print(',');
    Log.println(answers[t] + 1);
  }
}

void runTest() {
  hasResults = false;
  shuffleOrder();
  Log.println(F("# 실험 시작. 참가자의 답(1~3)을 입력하세요."));

  for (uint8_t t = 0; t < NUM_TRIALS; t++) {
    delay(1000);
    Log.print(F("# 시행 "));
    Log.print(t + 1);
    Log.print('/');
    Log.println(NUM_TRIALS);
    vibrate(order[t], STIMULUS_MS);
    answers[t] = waitAnswer(order[t]);
  }

  hasResults = true;
  printResults();
}

// 거리 단계(0~2)를 방식에 맞게 울린다. elapsed는 진동을 시작한 뒤 지난 시간
void driveLevel(uint8_t mode, uint8_t level, uint32_t elapsed) {
  bool on = mode == 1 || elapsed % LEVEL_PERIOD_MS[level] < LEVEL_ON_MS[level];
  uint8_t strength = mode == 0 ? FULL_DUTY : LEVEL_DUTY[level];
  analogWrite(MOTOR_PINS[READ_MOTOR], on ? strength : 0);
}

void motorOff() { analogWrite(MOTOR_PINS[READ_MOTOR], 0); }

// 눌린 버튼 번호 0~2, 없으면 -1
int8_t pressedButton() {
  for (uint8_t i = 0; i < 3; i++) {
    if (digitalRead(BUTTON_PINS[i]) == LOW) return i;
  }
  return -1;
}

void printReadHeader() {
  Log.println(F("trial,participant,mode,actual,answer,rt_ms,input"));
}

void printReadTrial(uint8_t n) {
  const ReadTrial &r = readTrials[n];
  Log.print(n + 1);
  Log.print(F(",P"));
  Log.print(participant);
  Log.print(',');
  Log.print(MODE_NAMES[r.mode]);
  Log.print(',');
  Log.print(r.actual);
  Log.print(',');
  Log.print(r.answer);
  Log.print(',');
  if (r.answer == 0) Log.print(-1);
  else Log.print(r.rtMs);
  Log.print(',');
  Log.println(r.answer == 0 ? "none" : r.button ? "button" : "key");
}

// 무작위로 기다린다. 버튼을 미리 누르면 떼고 나서 처음부터 다시 기다린다. q면 false
bool waitBeforeTrial() {
  uint32_t start = millis();
  uint32_t firstLook = start;
  uint16_t wait = random(WAIT_MIN_MS, WAIT_MAX_MS + 1);
  bool warned = false;
  while (millis() - start < wait) {
    if (Log.available() && Log.read() == 'q') return false;
    if (pressedButton() >= 0) {
      // 답한 뒤 손을 떼는 시간은 봐주고, 오래 눌려 있을 때만 알린다
      if (!warned && millis() - firstLook > 1500) {
        Log.println(F("# 버튼이 계속 눌려 있음. 떼면 이어서 한다"));
        warned = true;
      }
      start = millis();
    }
    delay(1);
  }
  return true;
}

// 한 번 울리고 답을 받는다. q면 false
bool runReadTrial(uint8_t mode, uint8_t level) {
  if (!waitBeforeTrial()) return false;
  ReadTrial r = {mode, (uint8_t)(level + 1), 0, false, 0};
  uint32_t start = millis();
  bool done = false;
  while (!done) {
    uint32_t elapsed = millis() - start;
    if (elapsed < MAX_STIMULUS_MS) driveLevel(mode, level, elapsed);
    else motorOff();

    int8_t b = pressedButton();
    if (b >= 0) {
      r.rtMs = millis() - start;
      delay(5);  // 전기 잡음이 아닌지 한 번 더 본다
      if (pressedButton() == b) {
        r.answer = b + 1;
        r.button = true;
        done = true;
      }
    } else if (Log.available()) {
      char c = Log.read();
      if (c >= '1' && c <= '3') {
        r.rtMs = millis() - start;
        r.answer = c - '0';
        done = true;
      } else if (c == 'x') {
        done = true;
      } else if (c == 'q') {
        motorOff();
        return false;
      }
    }
  }
  motorOff();
  readTrials[readCount] = r;
  printReadTrial(readCount++);  // 바로 보내서 중간에 끊겨도 남게 한다
  return true;
}

// 연습: 1~3을 치면 그 단계를 2초 들려준다. g면 true, q면 false
bool practice(uint8_t mode) {
  Log.print(F("# 연습 ("));
  Log.print(mode == 0 ? F("리듬") : mode == 1 ? F("세기") : F("리듬+세기"));
  Log.println(F("): 1 멀다, 2 가깝다, 3 아주 가깝다 들려주기 / g 시작 / q 그만두기"));
  while (true) {
    if (!Log.available()) continue;
    char c = Log.read();
    if (c >= '1' && c <= '3') {
      uint32_t start = millis();
      while (millis() - start < 2000) {
        driveLevel(mode, c - '1', millis() - start);
        delay(1);
      }
      motorOff();
    } else if (c == 'g') {
      return true;
    } else if (c == 'q') {
      return false;
    }
  }
}

bool runReadBlock(uint8_t mode) {
  if (!practice(mode)) return false;
  uint8_t levels[READ_TRIALS];
  for (uint8_t i = 0; i < READ_TRIALS; i++) levels[i] = i % 3;
  for (uint8_t i = READ_TRIALS - 1; i > 0; i--) {
    uint8_t j = random(i + 1);
    uint8_t tmp = levels[i];
    levels[i] = levels[j];
    levels[j] = tmp;
  }
  for (uint8_t i = 0; i < READ_TRIALS; i++) {
    if (!runReadTrial(mode, levels[i])) return false;
  }
  return true;
}

void printReadResults() {
  printReadHeader();
  for (uint8_t i = 0; i < readCount; i++) printReadTrial(i);
}

void runReadTest() {
  Log.println(F("# 거리 경고 읽기 실험. 참가자 번호(1~6)를 입력하세요. q: 그만두기"));
  while (true) {
    if (!Log.available()) continue;
    char c = Log.read();
    if (c == 'q') return;
    if (c >= '1' && c <= '6') {
      participant = c - '0';
      break;
    }
  }
  readCount = 0;
  Log.print(F("# 세기 단계: "));
  for (uint8_t i = 0; i < 3; i++) {
    Log.print(LEVEL_DUTY[i]);
    Log.print(i < 2 ? F(" / ") : F("\n"));
  }
  printReadHeader();

  bool finished = true;
  for (uint8_t b = 0; b < 3 && finished; b++) finished = runReadBlock(MODE_ORDER[participant - 1][b]);
  if (!finished) {
    Log.println(F("# 실험을 그만둠. 위에 나온 줄까지만 기록됨"));
    return;
  }

  // 끝까지 됐는지 확인하는 용도. 평균 반응 시간과 비교는 시트에서 직접 계산한다
  Log.println(F("# 실험 끝. 방식별 맞힌 수"));
  for (uint8_t m = 0; m < 3; m++) {
    uint8_t correct = 0;
    for (uint8_t i = 0; i < readCount; i++) {
      if (readTrials[i].mode == m && readTrials[i].actual == readTrials[i].answer) correct++;
    }
    Log.print(F("#  "));
    Log.print(MODE_NAMES[m]);
    Log.print(' ');
    Log.print(correct);
    Log.print('/');
    Log.println(READ_TRIALS);
  }
}

void stopContinuous() {
  if (!continuous) return;
  continuous = false;
  analogWrite(MOTOR_PINS[lastMotor], 0);
  Log.println(F("# 진동 멈춤"));
}

void setup() {
  for (uint8_t i = 0; i < NUM_MOTORS; i++) {
    pinMode(MOTOR_PINS[i], OUTPUT);
    analogWrite(MOTOR_PINS[i], 0);
  }
  for (uint8_t i = 0; i < 3; i++) pinMode(BUTTON_PINS[i], INPUT_PULLUP);
  Log.begin(115200);
#if !defined(ARDUINO_ARCH_ESP32)
  randomSeed(analogRead(A0));  // 연결하지 않은 핀의 잡음으로 매번 다른 순서
#endif                         // ESP32는 하드웨어 난수 발생기를 쓰므로 필요 없다
  Log.println(F("# 1~3: 모터 확인, +/-: 세기, v: 계속 진동, t: 실험 시작, p: 결과 다시 보기, m: 거리 경고 읽기 실험"));
}

void loop() {
  if (!Log.available()) return;
  char c = Log.read();

  if (c >= '1' && c < '1' + NUM_MOTORS) {
    stopContinuous();
    lastMotor = c - '1';
    vibrate(lastMotor, 1000);
  } else if (c == '+' || c == '-') {
    duty = (c == '+') ? min(255, duty + 15) : max(0, duty - 15);
    if (continuous) analogWrite(MOTOR_PINS[lastMotor], duty);
    Log.print(F("# 듀티: "));
    Log.println(duty);
  } else if (c == 'v') {
    if (continuous) {
      stopContinuous();
    } else {
      continuous = true;
      analogWrite(MOTOR_PINS[lastMotor], duty);
      Log.print(F("# 계속 진동: 모터 "));
      Log.print(lastMotor + 1);
      Log.print(F(", 듀티 "));
      Log.println(duty);
    }
  } else if (c == 'p') {
    if (hasResults) printResults();
    if (readCount > 0) printReadResults();
    if (!hasResults && readCount == 0) Log.println(F("# 아직 끝난 실험이 없음"));
  } else if (c == 't') {
    stopContinuous();
    runTest();
  } else if (c == 'm') {
    stopContinuous();
    runReadTest();
  }
}
