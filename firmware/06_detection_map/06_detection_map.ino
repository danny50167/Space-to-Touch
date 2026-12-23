/*
 * 06_detection_map
 * 감지 영역 지도: 막대를 옮겨 가며, 센서가 막대를 어디까지 보는지 잰다 (docs/decisions.md 4장).
 *
 * 배선: 02, 04와 같다 (docs/wiring.md 1장). 모터는 쓰지 않는다.
 *   버튼 2개는 있으면 편하다. 막대를 옮기는 사람이 맥북에 가지 않고 잴 수 있다.
 *     18: 다음 위치 재기 (그냥 Enter와 같다), 19: 같은 위치 다시 재기 (r과 같다). 다른 쪽 다리는 G.
 *
 * 명령 (치고 Enter)
 *   a / a0 / a1 / a2 : 센서 1개 (번호를 안 쓰면 1번 = 가운데). ROI 4x4, 8x8, 16x16을 20번씩
 *   b0 / b25 ...     : 센서 3개, ROI 16x16을 20번씩. 숫자는 좌우로 벌린 각도 (조건 이름에 적는다)
 *   d100             : 센서에서 막대까지 거리 (cm). 재기 전에 꼭 넣는다
 *   -15, 0, 20 ...   : 막대 위치 (cm, 가운데 0, 왼쪽 -). 넣으면 바로 잰다
 *   그냥 Enter       : 다음 위치 (간격만큼 옮긴 곳)를 잰다
 *   s5 / s-5         : 간격 (cm, 처음 5)
 *   r                : 같은 위치 다시 재기
 *   e                : 막대 없이 재기 (위치 칸에 none). 조건마다 처음에 한 번 한다
 *   t                : 센서 3개를 재는 방식 바꾸기 (하나씩 seq ↔ 동시에 all)
 *   n이름            : 조건 이름 바꾸기 (예: nsingle_v = 센서를 90도 돌려 상하를 잴 때)
 *   ?                : 지금 설정 보기
 *
 * 하나씩(seq)과 동시에(all)
 *   seq는 센서 0이 20번을 다 재고 멈춘 뒤 센서 1, 센서 2가 잰다. 나머지가 빛을 쏘지 않으므로 서로 간섭하지 않는다. 지도는 이것으로 만든다.
 *   실제 장치(04)는 셋이 동시에 잰다. 몇 군데만 all로도 재서 결과가 같은지 확인한다.
 *
 * CSV: run,condition,bar_cm,pos_cm,sensor,roi,method,n,dist_mm,status
 *   run    측정 번호. 같은 위치를 다시 재면 번호가 큰 것을 쓴다
 *   status 0 = 정상, 1 = 흔들림 큼, 2 = 신호 약함, 4 = 범위 밖, 7 = 먼 물체의 겹침, -1 = 센서 응답 없음.
 *          0이 아니어도 거리 값을 그대로 적는다 (응답 없음만 -1)
 */
#include <stdlib.h>
#include <Wire.h>
#include <VL53L1X.h>
#include "wifi_log.h"

#if defined(ARDUINO_ARCH_ESP32)
const uint8_t MOTOR_PINS[] = {25, 26, 27};
const uint8_t NEXT_BUTTON = 18, REDO_BUTTON = 19;
#elif defined(ARDUINO_AVR_MEGA2560)
const uint8_t MOTOR_PINS[] = {2, 3, 5};
const uint8_t NEXT_BUTTON = 22, REDO_BUTTON = 23;
#else  // Uno
const uint8_t MOTOR_PINS[] = {3, 5, 6};
const uint8_t NEXT_BUTTON = 7, REDO_BUTTON = 8;
#endif

const uint8_t MUX_ADDR = 0x70;
const uint8_t NUM_SENSORS = 3;
const uint32_t TIMING_BUDGET_US = 50000;  // 04와 같다
const uint16_t PERIOD_MS = 55;            // 측정 간격. 재는 시간 50 ms보다 조금 길게 둔다
const uint8_t SAMPLES = 20;
const uint8_t WARMUP = 3;                 // ROI를 바꾼 직후의 값은 버린다 (센서가 새 ROI에 맞추는 중)
const uint16_t SENSOR_TIMEOUT_MS = 300;
const uint8_t ROI_SIZES[3] = {4, 8, 16};
const uint16_t DETECT_MM = 100;           // 막대 거리 ±10 cm면 "막대를 봤다"

VL53L1X sensors[NUM_SENSORS];
struct Sample { int16_t mm, status; };
Sample samples[NUM_SENSORS][SAMPLES];

bool three = false;       // 센서 3개를 재는지
uint8_t single = 1;       // 센서 1개일 때 쓰는 번호
bool together = false;    // 3개를 동시에 재는지
char condition[20] = "single";
int barCm = 0;            // 0 = 아직 안 넣음
int posCm = 0, stepCm = 5;
bool hasPos = false;      // 위치를 한 번이라도 넣었는지
uint16_t run = 0;

char line[24];
uint8_t len = 0;

bool selectChannel(uint8_t ch) {
  Wire.beginTransmission(MUX_ADDR);
  Wire.write(1 << ch);
  return Wire.endTransmission() == 0;
}

bool startSensor(uint8_t i) {
  if (!selectChannel(i)) return false;
  sensors[i] = VL53L1X();
  sensors[i].setTimeout(SENSOR_TIMEOUT_MS);
  if (!sensors[i].init()) return false;
  sensors[i].setDistanceMode(VL53L1X::Long);
  sensors[i].setMeasurementTimingBudget(TIMING_BUDGET_US);
  return sensors[i].last_status == 0;
}

void setROI(uint8_t i, uint8_t size) {
  selectChannel(i);
  sensors[i].stopContinuous();  // 예전 ROI로 맞춘 보정을 지운다
  sensors[i].setROISize(size, size);
  sensors[i].setROICenter(199);  // 가운데
}

// 방금 읽은 값을 정리한다. 통신이 안 됐으면 -1, -1
Sample toSample(uint8_t i, uint16_t mm) {
  if (sensors[i].last_status != 0) return {-1, -1};
  return {(int16_t)mm, (int16_t)sensors[i].ranging_data.range_status};
}

// 센서 first~last를 04와 같은 연속 측정으로 동시에 재고, 끝나면 멈춘다.
// 한 번만 재는 방식(readSingle)은 쓰지 않는다. 먼 물체의 겹침 검사(상태 7)를 매번 건너뛰기 때문이다
void measureGroup(uint8_t first, uint8_t last) {
  uint8_t count[NUM_SENSORS] = {};
  uint32_t lastTime[NUM_SENSORS];
  for (uint8_t i = first; i <= last; i++) {
    selectChannel(i);
    sensors[i].startContinuous(PERIOD_MS);
    lastTime[i] = millis();
  }
  bool busy = true;
  while (busy) {
    busy = false;
    for (uint8_t i = first; i <= last; i++) {
      if (count[i] == WARMUP + SAMPLES) continue;
      busy = true;
      Sample s = {-1, -1};
      if (selectChannel(i) && sensors[i].dataReady()) {
        uint16_t mm = sensors[i].read(false);
        s = toSample(i, mm);
      } else if (millis() - lastTime[i] < SENSOR_TIMEOUT_MS) {
        continue;
      }
      lastTime[i] = millis();
      if (count[i] >= WARMUP) samples[i][count[i] - WARMUP] = s;
      count[i]++;
    }
    delay(1);
  }
  for (uint8_t i = first; i <= last; i++) {
    selectChannel(i);
    sensors[i].stopContinuous();
  }
}

// 한 묶음(20번)을 CSV로 보내고 요약을 한 줄 붙인다. 응답 없음이 있었으면 false
bool printSamples(uint8_t i, uint8_t roi, bool noBar) {
  uint8_t seen = 0, lost = 0;
  for (uint8_t n = 0; n < SAMPLES; n++) {
    const Sample &s = samples[i][n];
    if (s.status == -1) lost++;
    if (s.status == 0 && abs(s.mm - barCm * 10) <= (int)DETECT_MM) seen++;
    Log.print(run);
    Log.print(',');
    Log.print(condition);
    Log.print(',');
    Log.print(barCm);
    Log.print(',');
    if (noBar) Log.print(F("none"));
    else Log.print(posCm);
    Log.print(',');
    Log.print(i);
    Log.print(',');
    Log.print(roi);
    Log.print('x');
    Log.print(roi);
    Log.print(three && together ? F(",all,") : F(",seq,"));
    Log.print(n + 1);
    Log.print(',');
    Log.print(s.mm);
    Log.print(',');
    Log.println(s.status);
  }
  Log.print(F("# 센서 "));
  Log.print(i);
  Log.print(F(", ROI "));
  Log.print(roi);
  Log.print(F(": 막대 거리 ±10 cm가 "));
  Log.print(seen);
  Log.print('/');
  Log.print(SAMPLES);
  if (lost > 0) {
    Log.print(F("  ⚠ 응답 없음 "));
    Log.print(lost);
  }
  Log.println();
  return lost == 0;
}

void measure(bool noBar) {
  if (barCm == 0) {
    Log.println(F("# 먼저 막대까지 거리를 넣으세요 (예: d100)"));
    return;
  }
  run++;
  Log.print(F("# 재는 중. 움직이지 마세요: "));
  Log.print(condition);
  if (noBar) {
    Log.println(F(", 막대 없음"));
  } else {
    Log.print(F(", 위치 "));
    Log.print(posCm);
    Log.println(F(" cm"));
  }

  bool good = true;
  uint32_t start = millis();
  if (three) {
    for (uint8_t i = 0; i < NUM_SENSORS; i++) setROI(i, 16);
    if (together) {
      measureGroup(0, NUM_SENSORS - 1);
    } else {
      for (uint8_t i = 0; i < NUM_SENSORS; i++) measureGroup(i, i);
    }
    for (uint8_t i = 0; i < NUM_SENSORS; i++) good = printSamples(i, 16, noBar) && good;
  } else {
    for (uint8_t k = 0; k < 3; k++) {
      setROI(single, ROI_SIZES[k]);
      measureGroup(single, single);
      good = printSamples(single, ROI_SIZES[k], noBar) && good;
    }
  }

  Log.print(F("# 걸린 시간 "));
  Log.print((millis() - start) / 1000.0, 1);
  Log.println(F("초"));

  if (!good) {
    for (uint8_t i = 0; i < NUM_SENSORS; i++) {
      if ((three || i == single) && !startSensor(i)) {
        Log.print(F("# 센서 "));
        Log.print(i);
        Log.println(F("을 찾을 수 없음. 배선을 확인하세요"));
      }
    }
    Log.println(noBar ? F("# 다시 재세요 (e)") : F("# 다시 재세요 (r)"));
  } else if (noBar || !hasPos) {
    Log.println(F("# 끝"));
  } else {
    Log.print(F("# 끝. 그냥 Enter를 치면 다음 위치 "));
    Log.print(posCm + stepCm);
    Log.println(F(" cm를 잰다"));
  }
  while (Log.available()) Log.read();  // 재는 동안 잘못 친 글자로 또 재지 않게 버린다
  len = 0;
}

void printSettings() {
  Log.print(F("# 조건 "));
  Log.print(condition);
  if (three) {
    Log.print(together ? F(", 센서 3개 동시에(all)") : F(", 센서 3개 하나씩(seq)"));
  } else {
    Log.print(F(", 센서 "));
    Log.print(single);
    Log.print(F("번 하나"));
  }
  Log.print(F(", 막대까지 "));
  Log.print(barCm);
  Log.print(F(" cm, 간격 "));
  Log.print(stepCm);
  Log.println(F(" cm"));
  Log.println(F("run,condition,bar_cm,pos_cm,sensor,roi,method,n,dist_mm,status"));
}

// 글자 전체가 정수이고 범위 안이면 true
bool parseInt(const char *text, int low, int high, int &value) {
  char *end;
  long v = strtol(text, &end, 10);
  if (end == text || *end != '\0' || v < low || v > high) return false;
  value = v;
  return true;
}

void measureNext() {
  if (!hasPos) {
    Log.println(F("# 처음 위치를 숫자로 넣으세요 (예: -30)"));
    return;
  }
  if (barCm != 0) posCm += stepCm;
  measure(false);
}

void measureAgain() {
  if (hasPos) measure(false);
  else Log.println(F("# 아직 잰 위치가 없음"));
}

void handleLine() {
  const char *arg = line + 1;
  int v = 0;
  bool ok = true;
  switch (line[0]) {
    case '\0': measureNext(); return;
    case 'r': measureAgain(); return;
    case 'e': measure(true); return;
    case '?': break;
    case 't': together = !together; break;
    case 'd': ok = parseInt(arg, 10, 400, v); if (ok) barCm = v; break;
    case 's': ok = parseInt(arg, -100, 100, v) && v != 0; if (ok) stepCm = v; break;
    case 'a':
      v = 1;
      ok = *arg == '\0' || parseInt(arg, 0, NUM_SENSORS - 1, v);
      if (ok) {
        three = false;
        single = v;
        hasPos = false;
        strcpy(condition, "single");
      }
      break;
    case 'b':
      ok = parseInt(arg, 0, 90, v);
      if (ok) {
        three = true;
        hasPos = false;
        snprintf(condition, sizeof(condition), "three_%d", v);
      }
      break;
    case 'n':
      ok = *arg != '\0' && strlen(arg) < sizeof(condition) && !strchr(arg, ',');
      if (ok) strcpy(condition, arg);
      break;
    default:
      ok = parseInt(line, -400, 400, v);
      if (ok) {
        posCm = v;
        hasPos = true;
        measure(false);
        return;
      }
  }
  if (ok) printSettings();
  else Log.println(F("# 알 수 없는 입력. a, b25, d100, -15, s5, r, e, t, ? 중에서 넣으세요"));
}

// 버튼을 누른 순간 한 번만 true
bool pressed(uint8_t pin, bool &wasDown) {
  bool down = digitalRead(pin) == LOW;
  if (down && !wasDown) {
    delay(20);  // 접점이 튀는 것과 잡음을 거른다
    down = digitalRead(pin) == LOW;
    wasDown = down;
    return down;
  }
  wasDown = down;
  return false;
}

void setup() {
  for (uint8_t i = 0; i < sizeof(MOTOR_PINS); i++) {
    pinMode(MOTOR_PINS[i], OUTPUT);
    digitalWrite(MOTOR_PINS[i], LOW);
  }
  pinMode(NEXT_BUTTON, INPUT_PULLUP);
  pinMode(REDO_BUTTON, INPUT_PULLUP);
  Log.begin(115200);
  Wire.begin();
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    while (!startSensor(i)) {
      Log.print(F("# 센서 "));
      Log.print(i);
      Log.println(F("을 찾을 수 없음. 배선을 확인하세요. 다시 찾는 중"));
      for (uint8_t k = 0; k < 200; k++) {
        Log.available();  // 새로 연결한 맥북을 받아들인다
        delay(10);
      }
    }
  }
  printSettings();
}

void loop() {
  static bool nextDown = false, redoDown = false;
  if (pressed(NEXT_BUTTON, nextDown)) measureNext();
  if (pressed(REDO_BUTTON, redoDown)) measureAgain();

  if (!Log.available()) return;
  char c = Log.read();
  if (c == '\r') return;
  if (c == '\n') {
    line[len] = '\0';
    len = 0;
    handleLine();
  } else if (len < sizeof(line) - 1) {
    line[len++] = c;
  }
}
