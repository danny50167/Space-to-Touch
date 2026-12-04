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
 *   실험자가 노트북 옆에서 답을 입력하므로 USB로 연결해서 쓴다.
 *
 * 시리얼 명령 (115200 baud, 줄 끝: 새 줄)
 *   대기 상태:
 *     1~3 : 해당 모터를 1초 진동 (배선 확인용)
 *     + / - : 진동 세기(듀티) 조절 (계속 진동 중이면 바로 바뀐다)
 *     v   : 마지막으로 고른 모터(처음엔 1번)를 계속 진동 / 다시 v → 멈춤
 *           phyphox 진동수 측정, 진동 격리 측정용 (docs/experiments.md)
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

void vibrate(uint8_t motor, uint16_t ms) {
  analogWrite(MOTOR_PINS[motor], duty);
  delay(ms);
  analogWrite(MOTOR_PINS[motor], 0);
}

// 1~NUM_MOTORS 입력을 기다린다. 'r'이 오면 자극을 다시 준다.
uint8_t waitAnswer(uint8_t motor) {
  while (true) {
    if (!Serial.available()) continue;
    char c = Serial.read();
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

  Serial.print(F("# 정확도: "));
  Serial.print(correct);
  Serial.print('/');
  Serial.print(NUM_TRIALS);
  Serial.print(F(" = "));
  Serial.print(100.0 * correct / NUM_TRIALS, 1);
  Serial.print(F("%   (듀티 "));
  Serial.print(duty);
  Serial.println(')');

  Serial.println(F("# 혼동 행렬 (행: 실제 모터, 열: 참가자 답)"));
  Serial.println(F("#     1  2  3"));
  for (uint8_t i = 0; i < NUM_MOTORS; i++) {
    Serial.print(F("#  "));
    Serial.print(i + 1);
    for (uint8_t j = 0; j < NUM_MOTORS; j++) {
      Serial.print(confusion[i][j] < 10 ? F("  ") : F(" "));
      Serial.print(confusion[i][j]);
    }
    Serial.println();
  }

  Serial.println(F("trial,actual,answer"));
  for (uint8_t t = 0; t < NUM_TRIALS; t++) {
    Serial.print(t + 1);
    Serial.print(',');
    Serial.print(order[t] + 1);
    Serial.print(',');
    Serial.println(answers[t] + 1);
  }
}

void runTest() {
  shuffleOrder();
  Serial.println(F("# 실험 시작. 참가자의 답(1~3)을 입력하세요."));

  for (uint8_t t = 0; t < NUM_TRIALS; t++) {
    delay(1000);
    Serial.print(F("# 시행 "));
    Serial.print(t + 1);
    Serial.print('/');
    Serial.println(NUM_TRIALS);
    vibrate(order[t], STIMULUS_MS);
    answers[t] = waitAnswer(order[t]);
  }

  printResults();
}

void stopContinuous() {
  if (!continuous) return;
  continuous = false;
  analogWrite(MOTOR_PINS[lastMotor], 0);
  Serial.println(F("# 진동 멈춤"));
}

void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < NUM_MOTORS; i++) {
    pinMode(MOTOR_PINS[i], OUTPUT);
    analogWrite(MOTOR_PINS[i], 0);
  }
#if !defined(ARDUINO_ARCH_ESP32)
  randomSeed(analogRead(A0));  // 연결하지 않은 핀의 잡음으로 매번 다른 순서
#endif                         // ESP32는 하드웨어 난수 발생기를 쓰므로 필요 없다
  Serial.println(F("# 1~3: 모터 확인, +/-: 세기, v: 계속 진동, t: 실험 시작"));
}

void loop() {
  if (!Serial.available()) return;
  char c = Serial.read();

  if (c >= '1' && c < '1' + NUM_MOTORS) {
    stopContinuous();
    lastMotor = c - '1';
    vibrate(lastMotor, 1000);
  } else if (c == '+' || c == '-') {
    duty = (c == '+') ? min(255, duty + 15) : max(0, duty - 15);
    if (continuous) analogWrite(MOTOR_PINS[lastMotor], duty);
    Serial.print(F("# 듀티: "));
    Serial.println(duty);
  } else if (c == 'v') {
    if (continuous) {
      stopContinuous();
    } else {
      continuous = true;
      analogWrite(MOTOR_PINS[lastMotor], duty);
      Serial.print(F("# 계속 진동: 모터 "));
      Serial.print(lastMotor + 1);
      Serial.print(F(", 듀티 "));
      Serial.println(duty);
    }
  } else if (c == 't') {
    stopContinuous();
    runTest();
  }
}
