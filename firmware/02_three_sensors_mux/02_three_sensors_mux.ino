/*
 * 02_three_sensors_mux
 * TCA9548A 멀티플렉서로 VL53L1X 3개를 읽고, 측정 방식별 갱신 속도를 비교한다.
 *
 * 센서 번호 = 멀티플렉서 채널 번호 (가로 한 줄, 머리 높이)
 *   왼쪽  가운데  오른쪽
 *    0      1      2
 *
 * 출력 (115200 baud, ESP32는 무선으로도 나간다: docs/esp32.md)
 *   CSV 한 줄: 시간(ms),d0,d1,d2   (-1 = 감지 없음 / 무효)
 *   2초마다:  # 센서별 갱신 속도(Hz)
 *   센서가 0.5초 넘게 새 값을 안 주면 "# 센서 N 멈춤"을 쓰고 거리를 -1로 바꾼 뒤 1초마다 다시 켠다.
 *   (12/23: 센서 0이 멈췄는데 마지막 값 1728이 계속 나와서 정상처럼 보였다)
 *   → 시리얼 플로터로 보면 3개 값을 한 번에 비교할 수 있다 (USB 연결일 때).
 *   → 접근 실험(걸으면서 측정)은 무선으로 받아 파일로 저장한다.
 *
 * 시리얼 명령
 *   c : 연속 측정 (3개가 동시에 측정 → 빠름, 적외선 간섭 가능성 있음)
 *   q : 순차 측정 (한 번에 1개만 측정 → 느림, 간섭 없음)
 */

#include <Wire.h>
#include "wifi_log.h"  // ESP32: 무선 기록 (docs/esp32.md)
#include <VL53L1X.h>

const uint8_t NUM_SENSORS = 3;
const uint8_t MUX_ADDR = 0x70;
const uint32_t TIMING_BUDGET_US = 50000;
const uint16_t PRINT_INTERVAL_MS = 100;
const uint16_t RATE_INTERVAL_MS = 2000;
const uint16_t STALE_MS = 500;   // 이 시간 동안 새 값이 없으면 멈춘 것으로 본다
const uint16_t RETRY_MS = 1000;  // 멈춘 센서를 다시 켜 보는 간격

VL53L1X sensors[NUM_SENSORS];
bool sensorOk[NUM_SENSORS];
int16_t distance[NUM_SENSORS];
uint16_t updates[NUM_SENSORS];
bool continuousMode = true;
uint32_t lastUpdate[NUM_SENSORS];  // 마지막으로 새 값이 온 때
uint32_t lastRetry[NUM_SENSORS];
bool stalled[NUM_SENSORS];

uint32_t lastPrint = 0;
uint32_t lastRate = 0;

bool selectChannel(uint8_t ch) {
  Wire.beginTransmission(MUX_ADDR);
  Wire.write(1 << ch);
  return Wire.endTransmission() == 0;
}

void storeResult(uint8_t i, uint16_t mm) {
  bool valid = !sensors[i].timeoutOccurred() &&
               sensors[i].ranging_data.range_status == VL53L1X::RangeValid;
  distance[i] = valid ? (int16_t)mm : -1;
  updates[i]++;
  lastUpdate[i] = millis();
}

// 센서를 처음 켜거나 다시 켠다
bool startSensor(uint8_t i) {
  selectChannel(i);
  sensors[i] = VL53L1X();  // 라이브러리가 기억하는 예전 보정 상태를 지우고 새로 시작한다
  sensors[i].setTimeout(500);
  if (!sensors[i].init()) return false;
  sensors[i].setDistanceMode(VL53L1X::Long);
  sensors[i].setMeasurementTimingBudget(TIMING_BUDGET_US);
  return true;
}

// 연속 측정 중 멈춘 센서를 알리고 다시 켠다
void checkStalled(uint8_t i) {
  uint32_t now = millis();
  if (now - lastUpdate[i] <= STALE_MS) {
    if (stalled[i]) {
      stalled[i] = false;
      Log.print(F("# 센서 "));
      Log.print(i);
      Log.println(F(" 다시 나옴"));
    }
    return;
  }
  if (!stalled[i]) {
    stalled[i] = true;
    distance[i] = -1;  // 멈춘 값을 진짜 거리로 보지 않게 한다
    Log.print(F("# 센서 "));
    Log.print(i);
    Log.print(F(" 멈춤 "));
    Log.println(now);
  }
  if (now - lastRetry[i] < RETRY_MS) return;
  if (startSensor(i)) sensors[i].startContinuous(TIMING_BUDGET_US / 1000);
  lastRetry[i] = millis();
}

void setContinuous(bool on) {
  continuousMode = on;
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    if (!sensorOk[i]) continue;
    selectChannel(i);
    if (on) sensors[i].startContinuous(TIMING_BUDGET_US / 1000);
    else sensors[i].stopContinuous();
    lastUpdate[i] = millis();
  }
  Log.println(on ? F("# 연속 측정 모드") : F("# 순차 측정 모드"));
}

void setup() {
#if defined(ARDUINO_ARCH_ESP32)
  // 모터 핀을 끈다. 그대로 두면 신호가 떠 있어서 꽂아 둔 진동 모듈이 저절로 돈다 (12/22 확인)
  for (uint8_t pin : {25, 26, 27}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
#endif
  Log.begin(115200);
  Wire.begin();

  // 못 찾으면 2초마다 알리고 기다린다. 배선을 고치면 저절로 이어진다
  while (!selectChannel(0)) {
    Log.println(F("# 멀티플렉서(0x70)를 찾을 수 없음. 배선을 확인하세요."));
    for (uint8_t k = 0; k < 20; k++) {
      Log.available();  // 새로 연결한 맥북을 받아들인다 (안 하면 메시지가 무선으로 안 간다)
      delay(100);
    }
  }

  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    sensorOk[i] = startSensor(i);
    distance[i] = -1;
    if (!sensorOk[i]) {
      Log.print(F("# 센서 "));
      Log.print(i);
      Log.println(F(" 초기화 실패"));
    }
  }

  setContinuous(true);
}

void loop() {
  if (Log.available()) {
    char c = Log.read();
    if (c == 'c' && !continuousMode) setContinuous(true);
    else if (c == 'q' && continuousMode) setContinuous(false);
  }

  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    if (!sensorOk[i]) continue;
    selectChannel(i);
    if (continuousMode) {
      // 측정이 끝난 센서만 읽는다 (기다리지 않음)
      if (sensors[i].dataReady()) storeResult(i, sensors[i].read(false));
      checkStalled(i);
    } else {
      // 이 센서 하나만 측정하고 끝날 때까지 기다린다
      storeResult(i, sensors[i].readSingle(true));
    }
  }

  uint32_t now = millis();

  if (now - lastPrint >= PRINT_INTERVAL_MS) {
    lastPrint = now;
    Log.print(now);
    for (uint8_t i = 0; i < NUM_SENSORS; i++) {
      Log.print(',');
      Log.print(distance[i]);
    }
    Log.println();
  }

  if (now - lastRate >= RATE_INTERVAL_MS) {
    float seconds = (now - lastRate) / 1000.0;
    lastRate = now;
    Log.print(F("# Hz:"));
    for (uint8_t i = 0; i < NUM_SENSORS; i++) {
      Log.print(' ');
      Log.print(updates[i] / seconds, 1);
      updates[i] = 0;
    }
    Log.println();
  }
}
