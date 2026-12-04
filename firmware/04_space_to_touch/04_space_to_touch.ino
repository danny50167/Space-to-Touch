/*
 * 04_space_to_touch
 * 통합 펌웨어: 센서 3개 → 필터 → 거리 단계 → 진동 패턴
 *
 * 번호 규칙 (센서 = 멀티플렉서 채널 = 모터, 가로 한 줄)
 *   왼쪽  가운데  오른쪽
 *    0      1      2
 *
 * 출력 (115200 baud, ESP32는 무선으로도 나간다: docs/esp32.md)
 *   CSV 한 줄 (측정 한 번마다, 약 20줄/초):
 *     시간(ms),원래0,원래1,원래2,필터0,필터1,필터2,단계0,단계1,단계2
 *     원래 = 센서가 준 값, 필터 = 중앙값 필터를 거친 값 (-1 = 감지 없음)
 *     단계 = 0 없음 / 1 먼 경고 / 2 가까운 경고 / 3 연속 진동 (히스테리시스 포함)
 *   10초마다: # 열 이름 (어느 때 받기 시작해도 파일에 남도록)
 *   → 한 번 측정한 데이터로 필터 전과 후를 같이 비교할 수 있다 (원래값으로 단계를 다시 계산).
 *
 * 시리얼 명령
 *   d : CSV 출력 켜기/끄기 (처음에는 켜져 있다)
 *
 * 조정할 값은 아래 "설정" 부분에 모여 있다. 바꿀 때마다 이유를 일지에 남길 것.
 */

#include <Wire.h>
#include "wifi_log.h"  // ESP32: 무선 기록 (docs/esp32.md)
#include <VL53L1X.h>

// ───────── 설정 ─────────
const uint8_t NUM_ZONES = 3;
const uint8_t MUX_ADDR = 0x70;
const uint32_t TIMING_BUDGET_US = 50000;

// 단계 경계 (mm). LEVEL_MM[k] 보다 가까우면 k+1 단계 이상
const uint16_t LEVEL_MM[3] = {2000, 1000, 500};
const uint16_t HYSTERESIS_MM = 50;

// 단계별 진동 패턴: 켜짐 시간 / 주기 (ms). 3단계는 계속 진동
const uint16_t PULSE_ON_MS[4] = {0, 80, 80, 1};
const uint16_t PULSE_PERIOD_MS[4] = {1, 700, 300, 1};

const uint8_t MAX_DUTY = 150;          // 출발점. 3V 모터에 5V 전원이면 약 2.9V. 세기와 발열을 보고 실험으로 정한다
const uint16_t STALE_MS = 500;         // 이 시간 동안 새 값이 없으면 센서 고장으로 판단
const uint16_t ERROR_PERIOD_MS = 2000; // 고장 알림 주기

#if defined(ARDUINO_ARCH_ESP32)
const uint8_t MOTOR_PINS[NUM_ZONES] = {25, 26, 27};
#elif defined(ARDUINO_AVR_MEGA2560)
const uint8_t MOTOR_PINS[NUM_ZONES] = {2, 3, 5};
#else  // Uno
const uint8_t MOTOR_PINS[NUM_ZONES] = {3, 5, 6};
#endif
// ────────────────────────

const uint16_t NO_TARGET = 0xFFFF;  // 감지 없음 = 무한히 멀다고 취급

VL53L1X sensors[NUM_ZONES];
uint16_t raw[NUM_ZONES];            // 센서가 준 값 (필터 전)
uint16_t history[NUM_ZONES][3];     // 중앙값 필터용 최근 3개 값
uint8_t historyIdx[NUM_ZONES];
uint16_t filtered[NUM_ZONES];
uint8_t level[NUM_ZONES];
uint32_t patternStart[NUM_ZONES];
uint32_t lastUpdate[NUM_ZONES];
bool logging = true;
uint8_t fresh = 0;                  // 이번 줄을 쓴 뒤 새 값이 들어온 센서 (비트 표시)

bool selectChannel(uint8_t ch) {
  Wire.beginTransmission(MUX_ADDR);
  Wire.write(1 << ch);
  return Wire.endTransmission() == 0;
}

uint16_t median3(uint16_t a, uint16_t b, uint16_t c) {
  if (a > b) { uint16_t t = a; a = b; b = t; }
  if (b > c) { b = c; }
  return a > b ? a : b;
}

uint8_t rawLevel(uint16_t mm) {
  uint8_t lv = 0;
  for (uint8_t k = 0; k < 3; k++) {
    if (mm < LEVEL_MM[k]) lv = k + 1;
  }
  return lv;
}

// 가까워질 때는 즉시 단계를 올리고, 멀어질 때는 HYSTERESIS_MM 만큼 더 멀어져야 내린다
uint8_t nextLevel(uint16_t mm, uint8_t prev) {
  uint8_t raw = rawLevel(mm);
  if (raw >= prev) return raw;
  uint16_t shifted = (mm == NO_TARGET || mm <= HYSTERESIS_MM) ? mm : mm - HYSTERESIS_MM;
  uint8_t held = rawLevel(shifted);
  return held < prev ? held : prev;
}

void allMotors(uint8_t duty) {
  for (uint8_t i = 0; i < NUM_ZONES; i++) analogWrite(MOTOR_PINS[i], duty);
}

// 시작할 때 모터를 0번부터 차례로 울려서 사용자가 위치를 익히고, 배선도 확인한다
void startupSequence() {
  for (uint8_t i = 0; i < NUM_ZONES; i++) {
    analogWrite(MOTOR_PINS[i], MAX_DUTY);
    delay(200);
    analogWrite(MOTOR_PINS[i], 0);
    delay(100);
  }
}

void readSensors(uint32_t now) {
  for (uint8_t i = 0; i < NUM_ZONES; i++) {
    selectChannel(i);
    if (!sensors[i].dataReady()) continue;

    uint16_t mm = sensors[i].read(false);
    if (sensors[i].ranging_data.range_status != VL53L1X::RangeValid) mm = NO_TARGET;

    raw[i] = mm;
    fresh |= 1 << i;
    history[i][historyIdx[i]] = mm;
    historyIdx[i] = (historyIdx[i] + 1) % 3;
    filtered[i] = median3(history[i][0], history[i][1], history[i][2]);
    lastUpdate[i] = now;

    uint8_t lv = nextLevel(filtered[i], level[i]);
    if (lv != level[i]) {
      level[i] = lv;
      patternStart[i] = now;  // 단계가 바뀌면 새 패턴을 바로 시작
    }
  }
}

bool anySensorStale(uint32_t now) {
  for (uint8_t i = 0; i < NUM_ZONES; i++) {
    if (now - lastUpdate[i] > STALE_MS) return true;
  }
  return false;
}

// 고장 알림: 전체 모터를 짧게 두 번 ("드르륵 드르륵")
void driveErrorPattern(uint32_t now) {
  uint16_t phase = now % ERROR_PERIOD_MS;
  bool on = phase < 100 || (phase >= 200 && phase < 300);
  allMotors(on ? MAX_DUTY : 0);
}

void driveMotors(uint32_t now) {
  for (uint8_t i = 0; i < NUM_ZONES; i++) {
    uint8_t lv = level[i];
    bool on;
    if (lv == 0) on = false;
    else if (lv == 3) on = true;
    else on = (now - patternStart[i]) % PULSE_PERIOD_MS[lv] < PULSE_ON_MS[lv];
    analogWrite(MOTOR_PINS[i], on ? MAX_DUTY : 0);
  }
}

void printMm(uint16_t mm) {
  Log.print(',');
  if (mm == NO_TARGET) Log.print(-1);
  else Log.print(mm);
}

// 세 센서가 모두 새 값을 낸 뒤 한 줄을 쓴다 (센서 하나가 멈춰도 100 ms마다는 쓴다)
void printLog(uint32_t now) {
  static uint32_t lastLine = 0;
  static uint32_t lastHeader = 0;
  static bool headerDone = false;
  const uint8_t ALL = (1 << NUM_ZONES) - 1;
  if (!logging) return;
  if (fresh != ALL && now - lastLine < 100) return;
  if (fresh == 0) return;

  if (!headerDone || now - lastHeader >= 10000) {
    Log.println(F("# 열: 시간(ms),원래0,원래1,원래2,필터0,필터1,필터2,단계0,단계1,단계2 (-1 = 감지 없음)"));
    lastHeader = now;
    headerDone = true;
  }
  Log.print(now);
  for (uint8_t i = 0; i < NUM_ZONES; i++) printMm(raw[i]);
  for (uint8_t i = 0; i < NUM_ZONES; i++) printMm(filtered[i]);
  for (uint8_t i = 0; i < NUM_ZONES; i++) {
    Log.print(',');
    Log.print(level[i]);
  }
  Log.println();
  lastLine = now;
  fresh = 0;
}

void setup() {
  Log.begin(115200);
  Wire.begin();

  for (uint8_t i = 0; i < NUM_ZONES; i++) {
    pinMode(MOTOR_PINS[i], OUTPUT);
    analogWrite(MOTOR_PINS[i], 0);
  }

  bool ok = selectChannel(0);
  for (uint8_t i = 0; ok && i < NUM_ZONES; i++) {
    selectChannel(i);
    sensors[i].setTimeout(500);
    if (!sensors[i].init()) {
      Log.print(F("# 센서 "));
      Log.print(i);
      Log.println(F(" 초기화 실패"));
      ok = false;
      break;
    }
    sensors[i].setDistanceMode(VL53L1X::Long);
    sensors[i].setMeasurementTimingBudget(TIMING_BUDGET_US);
    sensors[i].startContinuous(TIMING_BUDGET_US / 1000);

    for (uint8_t k = 0; k < 3; k++) history[i][k] = NO_TARGET;
    raw[i] = NO_TARGET;
    filtered[i] = NO_TARGET;
  }

  if (!ok) {
    // 초기화 실패도 진동으로 알린다 (사용자는 화면을 볼 수 없다)
    Log.println(F("# 초기화 실패: 배선을 확인하세요."));
    while (true) driveErrorPattern(millis());
  }

  startupSequence();
  uint32_t now = millis();
  for (uint8_t i = 0; i < NUM_ZONES; i++) lastUpdate[i] = now;
}

void loop() {
  if (Log.available() && Log.read() == 'd') {
    logging = !logging;
    Log.println(logging ? F("# CSV 출력 켬") : F("# CSV 출력 끔"));
  }

  uint32_t now = millis();
  readSensors(now);

  if (anySensorStale(now)) driveErrorPattern(now);
  else driveMotors(now);

  printLog(now);
}
