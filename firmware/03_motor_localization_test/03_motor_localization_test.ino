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
 *   실험 중:
 *     1~3 : 참가자의 답 입력 (실험자가 대신 입력)
 *     r   : 같은 자극 다시 주기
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
  Log.begin(115200);
#if !defined(ARDUINO_ARCH_ESP32)
  randomSeed(analogRead(A0));  // 연결하지 않은 핀의 잡음으로 매번 다른 순서
#endif                         // ESP32는 하드웨어 난수 발생기를 쓰므로 필요 없다
  Log.println(F("# 1~3: 모터 확인, +/-: 세기, v: 계속 진동, t: 실험 시작, p: 결과 다시 보기"));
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
    else Log.println(F("# 아직 끝난 실험이 없음"));
  } else if (c == 't') {
    stopContinuous();
    runTest();
  }
}
