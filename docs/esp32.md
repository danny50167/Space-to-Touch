# ESP32 사용법

## 왜 ESP32로 바꿨나 (11/10 결정)
- 학생이 제안했다. 처음에는 가진 Arduino Mega로 개발하려고 했다.
- **걸으면서 하는 실험이 많다**: 접근 실험(3단계), 걸을 때 고개 각도(7단계), 사용자 실험(8단계). USB 선을 노트북에 꽂은 채 걸으면 걸음이 자연스럽지 않다.
  ESP32는 Wi-Fi로 데이터를 맥북에 바로 보낸다.
- Mega보다 훨씬 작고 가벼워서 착용형(v2)에 맞다. 메모리도 넉넉하다.
- 처음 쓰는 보드라서, 센서를 연결하기 **전에** 이 문서 1~3장을 먼저 해 본다.
- Mega·Uno는 예비로 둔다. 펌웨어는 세 보드에서 모두 돌아간다 (보드를 알아서 구분해 핀 번호를 바꾼다).
- 블루투스 대신 Wi-Fi를 쓰는 이유: 맥에서는 블루투스 시리얼 연결이 불안정하다는 보고가 있다. Wi-Fi는 맥 기본 프로그램(터미널)만으로 받을 수 있다.

## Mega와 다른 점
| | ESP32 | Mega |
|---|---|---|
| 신호 전압 (HIGH) | **3.3V** | 5V |
| I2C 부품 전원 | **3.3V 핀** | 5V 핀 |
| SDA / SCL | GPIO 21 / 22 | 20 / 21 |
| 진동 모터 핀 (0·1·2) | GPIO 25 / 26 / 27 | 2 / 3 / 5 |
| 데이터 받기 | USB 또는 **Wi-Fi** | USB만 |

⚠️ ESP32 핀에 5V를 넣으면 고장 날 수 있다. 배선은 `docs/wiring.md`를 따른다.

**산 보드 (11/11):** 디바이스마트 ESP32 DevKitC WROOM-32D V4 **CP2102** (38핀, 마이크로 USB) 2개 + 확장보드(터미널 쉴드) 1개. 호환 보드라서 칩이나 기판이 조금 다를 수 있다. 받으면 USB 칩 이름을 확인해 기록한다.

**전원은 한 곳만:** ESP32의 마이크로 USB 하나로만 전원을 넣는다 (맥북 또는 보조배터리). 확장보드의 USB-C·DC 잭에 다른 전원을 함께 꽂지 않는다 (`docs/wiring.md` 0장).

## 1. 설치할 것
**맥북**
| 프로그램 | 쓰는 곳 | 비고 |
|---|---|---|
| Arduino IDE 2 | 업로드, 짧은 확인, `01`·`03` 결과 복사 | arduino.cc에서 받는다 |
| └ ESP32 보드 패키지 | ESP32에 업로드 | IDE 안에서 설치 (아래 2) |
| └ VL53L1X 라이브러리 (Pololu) | 센서 | IDE 안에서 설치 (아래 3). MPU-6050은 라이브러리 없이 직접 읽는다 |
| CP210x VCP Driver | USB 포트 | **포트가 안 보일 때만** 설치 (2장) |
| `tools/데이터받기.command` | 무선 데이터를 CSV로 저장 | 설치 없음. 바탕화면에 복사한다 (3장) |
| Fusion 360 | 3D 모델 다듬기 | 교육용 무료 라이선스. 이미 있으면 된다 |
| 3D 프린터 슬라이서 | 출력 | 학교 프린터 기종에 맞는 것. 학교 PC에 있으면 설치하지 않는다 |
- 터미널과 `nc`는 맥에 원래 있다. Google 드라이브와 시트는 브라우저로 쓴다. Git은 필요 없다.

**휴대폰**
- **phyphox** (무료, iOS·Android): 진동 모터 진동수 측정 (4·5단계). 측정률(Hz)을 1단계에서 미리 확인한다.
- 생명 실험의 백색소음은 휴대폰으로 틀면 된다 (유튜브 등).

**Arduino IDE 안에서 설치하기**
1. Arduino IDE 2를 설치한다.
2. 왼쪽 **보드 매니저**(위에서 두 번째, 보드 모양 아이콘. 또는 도구 → 보드 → 보드 매니저)에서 `esp32`를 검색해 **esp32 by Espressif Systems**를 설치한다.
   - 세 번째 아이콘(책 모양)은 **라이브러리 매니저**다. 거기서 `esp32`를 검색하면 `Arduino_ESP32_OTA` 같은 라이브러리가 나오는데, 설치하지 않는다 (12/15 맥북 설치 때 헷갈렸다).
   - "Arduino ESP32 Boards (by Arduino)"는 다른 보드용이다. **Espressif** 것을 고른다.
   - 맥북이 Apple 칩(M1~M4)이면 Arduino IDE는 **macOS Apple Silicon**용을 받는다. 학생 맥북은 M4 맥북 에어다.
   - 목록에 없으면 Arduino IDE → 설정 → "추가 보드 관리자 URL"에 아래 주소를 넣고 다시 검색한다.
     `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. **라이브러리 매니저**에서 `VL53L1X` (by Pololu)를 설치한다.

## 2. 첫 업로드 (아무것도 연결하지 않고)
1. ESP32를 **데이터용** USB-C ↔ 마이크로 USB 케이블로 맥북에 꽂는다. 처음에는 확장보드에 꽂지 않은 ESP32만 연결한다.
2. 도구 → 보드 → esp32 → **ESP32 Dev Module**을 고른다.
3. 도구 → 포트에서 `/dev/cu.usbserial-…` 또는 `/dev/cu.wchusbserial-…`을 고른다.
   - 포트가 안 보이면: 케이블이 충전 전용인지 확인한다 → 보드의 USB 칩 드라이버를 설치한다. CP2102는 Silicon Labs 홈페이지의 "CP210x VCP Driver"(macOS용)다.
4. `firmware/00_i2c_scan`을 업로드한다. 시리얼 모니터(115200 baud)나 Wi-Fi(아래)에 "장치 없음"이 나오면 성공이다. 아무것도 연결하지 않았으니 정상이다.
   - 업로드 중 `Connecting....`에서 멈추면 보드의 **BOOT 버튼**을 누른 채로 기다리다가, 업로드가 시작되면 뗀다.
   - DevKitC는 보드에 깜빡이는 LED가 없는 제품이 많다. 그래서 Blink 대신 이 방법으로 확인한다.

### IDE가 하얗게 멈추거나 USB 글자가 깨질 때 (12/22 실제로 겪음)
학생 맥북(M4, macOS 27, IDE 2.3.11)에서 IDE가 여러 번 흰 화면으로 멈췄고, USB를 다시 꽂으면 시리얼 글자가 깨졌다. ESP32만 꽂아도 깨져서 배선 탓은 아니다. 정확한 원인은 모른다. **업로드는 터미널로, 결과는 Wi-Fi로** 받으면 된다.
1. 스케치 폴더는 홈 폴더의 `SpaceToTouch`에 둔다 (iCloud와 동기화되는 문서·데스크탑은 피한다).
2. IDE를 끄고 터미널에 넣는다. 첫 줄은 터미널 창을 열 때마다 한 번 넣는다.
   ```bash
   CLI=$(find "/Applications/Arduino IDE.app" -name arduino-cli -type f | head -1)
   "$CLI" compile --upload -b esp32:esp32:esp32 -p /dev/cu.usbserial-0001 ~/SpaceToTouch/00_i2c_scan
   ```
   `Hard resetting`이 나오면 성공이다. 다른 스케치는 끝의 폴더 이름만 바꾼다.
3. 맥북을 Wi-Fi SpaceToTouch(`touch1234`)에 연결하고 `nc 192.168.4.1 2323`을 넣는다. `00`은 5초마다 결과가 나온다.

### 코드가 바뀌었을 때 (12/27, 파일을 내려받지 않는다)
Claude가 채팅에 주는 명령을 터미널에 그대로 붙여 넣는다. ESP32는 USB로 꽂아 둔다.
- **숫자 몇 개만 바뀔 때:** `sed`로 맥북의 파일을 바로 고치고 올린다. 인터넷이 없어도 된다.
- **많이 바뀔 때:** `curl`로 저장소의 새 파일을 덮어쓰고 올린다. 인터넷이 되는 Wi-Fi에서 한다.
  ```bash
  N=07_vibration_language
  curl -fsSL -o ~/SpaceToTouch/$N/$N.ino https://raw.githubusercontent.com/danny50167/Space-to-Touch/claude/tactile-feedback-device-f7zkgq/firmware/$N/$N.ino &&
  CLI=$(find "/Applications/Arduino IDE.app" -name arduino-cli -type f | head -1) &&
  "$CLI" compile --upload -b esp32:esp32:esp32 -p /dev/cu.usbserial-0001 ~/SpaceToTouch/$N
  ```

## 3. 데이터 받기와 분석 (12/4 정함)
**흐름:** ESP32 → (Wi-Fi) → 맥북 `데이터받기.command` → CSV 파일 → Google 드라이브 → Google 시트에서 분석

**도구를 이렇게 나눈다.** Arduino IDE 시리얼 모니터는 파일로 저장할 수 없고, 긴 출력은 복사도 잘 안 된다. Wi-Fi로 오는 데이터는 받지도 못한다.
| 스케치 | 받는 방법 | 저장 |
|---|---|---|
| `00` 부품 확인 | Wi-Fi (`데이터받기.command` 창에서 본다) | 결과는 일지에 적는다 |
| `01` 센서 1개 | Arduino IDE (USB) | `STATS,평균,표준편차,유효` 줄만 복사해 시트에 붙인다. 조건(모드·거리·표면)은 시트에 직접 적는다 |
| `03` 위치 인식 | **Wi-Fi + `데이터받기.command`** | 자동으로 CSV 파일. 끝에 나오는 `trial,actual,answer` 표를 복사해 시트에 붙인다. |
| `07` 진동 언어 (의대 친구) | **Wi-Fi + `데이터받기.command`** | 자동으로 CSV 파일. 명령은 `experiments.md` 8-1 |
| `02`·`04`·`06` | **Wi-Fi + `데이터받기.command`** | 자동으로 CSV 파일. 책상 실험도 이 방법으로 받는다 |

### 처음 한 번: 준비
1. 저장소의 `tools/데이터받기.command`를 바탕화면에 복사한다.
2. 두 번 클릭한다. 맥이 "확인할 수 없는 개발자"라며 막으면, **시스템 설정 → 개인정보 보호 및 보안** 아래쪽의 **"그래도 열기"** 를 누른다 (한 번만).
   - "권한이 없어서 열 수 없다"고 나오면 터미널에 아래를 한 번 친다.
     ```bash
     chmod +x ~/Desktop/데이터받기.command
     ```

### 실험할 때
1. 쓸 스케치(`02`·`03`·`04`·`06`)를 업로드한다. 걸으면서 하는 실험이면 USB 선을 빼고 ESP32를 보조배터리에 꽂는다 (USB-A ↔ 마이크로 USB 짧은 선, 보조배터리에 USB-C 단자만 있으면 C ↔ 마이크로 선).
2. 맥북 Wi-Fi 목록에서 **SpaceToTouch**에 연결한다. 비밀번호는 `touch1234`다.
   - 이 Wi-Fi에 연결된 동안 맥북은 인터넷이 안 된다. "인터넷 연결 없음"이라고 떠도 정상이다.
3. 바탕화면의 `데이터받기.command`를 두 번 클릭한다.
4. 실험 이름을 치고 Enter를 누르면 받기 시작한다. 화면에 데이터가 나오면서 `바탕화면/STT데이터/날짜/이름.csv`에 저장된다.
   - 그 창에 `c`, `q`, `z`, `d` 같은 명령을 치고 Enter를 누르면 ESP32에 보내진다.
5. 실험이 끝나면 `Ctrl + C`. 데이터 줄 수와 **가장 크게 빈 시간 간격**이 나온다. 0.5초가 넘으면 경고가 뜨니 일지에 적는다.
6. 다음 실험 이름을 치면 이어서 받는다. 끝내려면 이름 없이 Enter.

**파일 이름 규칙:** `실험_조건_회차` (예: `approach_fast_3`, `map_three_25`, `floor_down_1`). 영어, 숫자, `_`, `-`만 쓴다. 같은 날 같은 이름은 만들 수 없다.

### 실험이 끝나면
1. 원래 Wi-Fi로 돌아간다.
2. Google 드라이브 [Space-to-Touch 데이터](https://drive.google.com/drive/folders/1RzpUMH4tn4oBpupZifj63Fkh7wapM1Of)의 `원본 CSV` 폴더에 그날 날짜 폴더를 통째로 올린다. **원본 CSV는 고치지 않는다.** `#` 줄도 지우지 않는다 (실험 이름, 시각, 모드 변경이 남아 있다).
3. 분석은 실험별 Google 시트에서 한다. 시트에서 **파일 → 가져오기 → '새 시트 삽입'** 으로 CSV를 가져오고, 새로 생긴 탭 이름을 `정리` 탭 B2에 쓰면 `#` 줄과 -1(감지 없음)을 뺀 값, 통계, 그래프가 나온다. 자세한 방법은 각 시트의 `안내` 탭에 있다.
   - 칸 색: 노란 칸은 직접 쓰는 칸, 파란 머리글 아래는 자동 계산, **초록 칸은 학생이 직접 수식을 쓰는 칸**이다.
   - 교과 탐구(⭐) 실험의 핵심 계산(평균변화율, TTC, 진동수, 정확도)은 학생이 직접 수식을 쓴다. 그래서 초록 칸은 비워 두었다.

### 분석 시트 (12/4 만듦, 감지 영역 지도는 12/23, 모두 `Space-to-Touch 데이터` 폴더 안)
| 단계 | 시트 | 데이터 | 넣는 법 |
|---|---|---|---|
| 2 | [2단계 센서 1개 오차](https://docs.google.com/spreadsheets/d/1YlmtWuUGpO2pgjX_7TOi0N9hneLWkM4dg2qYPYMcCGM/edit) | `01`의 `STATS` 줄 | 붙여넣기 |
| 3 | [3단계 센서 3개 (측정 방식 비교. 평행 배치는 아래 감지 영역 지도로)](https://docs.google.com/spreadsheets/d/1PLZkF-rfO4dlao22Y7U8CdUfFaWZz7d2MVXyjGfVmqs/edit) | `02` CSV | 가져오기 |
| 3·5 | [3·5단계 감지 영역 지도](https://docs.google.com/spreadsheets/d/11ND5hAZ-dtG1byZcnn4FeOPIYa99TG64NO779gsKZPA/edit) | `06` CSV | 가져오기 (`감지` 탭 위쪽 노란 칸에 탭 이름) |
| 3 ⭐ | [3단계 ⭐ 미적분 접근 실험](https://docs.google.com/spreadsheets/d/1nKx9r8SI3HtxFHwiWBe2EJtR-q-4ZmP4rgUQRBXwaQU/edit) | `02` CSV | 가져오기 |
| 4·5 ⭐ | [4·5단계 ⭐ 물리 진동](https://docs.google.com/spreadsheets/d/1xCt4OzIOGKI7pKRgXEISp4-HmaZMXjG3S9gjPDLV9as/edit) | phyphox 측정값 | 안내 탭 참고 |
| 4 ⭐ | [4단계 ⭐ 생명 위치 인식·두 점 역치](https://docs.google.com/spreadsheets/d/1I80i1k2hrZKtGl9Wjltyvb5YhjV2fYJPiz7qM50ESIU/edit) | `03`의 `trial,actual,answer` 표, 컴퍼스 기록 | 붙여넣기·직접 |
| 6 | [6단계 통합 (필터 전후)](https://docs.google.com/spreadsheets/d/1X6zgCkU1fXG5xy_GDNAfgSA8TcaIpYGpcVmhVHY1SOg/edit) | `04` CSV | 가져오기 |
| ~~7~~ | (안 씀, 12/21) [7단계 고개 각도 (MPU-6050)](https://docs.google.com/spreadsheets/d/1WFm87KRbo1dFf7TC5lvoWocvKhsXiS7kDs2k20-JGoE/edit) | `05` CSV | 가져오기 |
| 8·9 | [8·9단계 사용자 실험](https://docs.google.com/spreadsheets/d/15uFclE-jW4tN8YEjdOk0jL1RvvJG4jBCQA00c61LFe0/edit) | 장애물 코스 기록 | 직접 |

- 시트를 고칠 때는 템플릿을 망가뜨리지 않게 `정리` 탭의 파란 칸 수식은 건드리지 않는다. 같은 실험을 여러 번 하면 가져온 탭만 늘어나고, B2의 탭 이름만 바꿔 가며 본다.
- 시트 공유는 선생님이 폴더 단위로 학생에게 한다 (편집 권한).

### 예비: 터미널에서 직접 받기
`데이터받기.command`가 안 될 때만 쓴다.
```bash
cd ~/Desktop
```
```bash
nc 192.168.4.1 2323 | tee approach_slow_1.csv
```

## 4. 실험 전에 확인할 것 (일지에 남긴다)
- [ ] **끊김:** `05_imu_tilt`를 1분 동안 받는다. `데이터받기.command`가 끝에 알려 주는 "가장 크게 빈 시간 간격"이 20 ms 근처인지 본다. 크게 빈 곳이 있으면 얼마나 비었는지 적는다.
- [ ] **거리:** ESP32를 들고 맥북에서 5 m, 10 m 떨어져 걸어 본다. 데이터가 끊기는 거리를 적는다. 접근 실험은 그보다 가까운 곳에서 한다.
- [ ] **USB와 비교:** 같은 측정을 USB로도 받아서 무선과 결과가 같은지 확인한다.

## 문제 해결
| 증상 | 확인할 것 |
|---|---|
| 포트가 안 보인다 | 데이터용 케이블인지, USB 칩 드라이버를 설치했는지 |
| `Connecting....`에서 멈춘다 | BOOT 버튼을 누른 채 업로드 |
| Wi-Fi 목록에 SpaceToTouch가 없다 | 보드에 전원이 들어왔는지, `01`이 아닌 스케치를 올렸는지 (`01`만 Wi-Fi를 켜지 않는다. `00`·`03`은 12/22부터 켠다) |
| `nc`가 아무것도 안 받는다 | 맥북이 SpaceToTouch에 연결돼 있는지. `nc`를 끄고 다시 실행한다 |
| 받다가 멈춘다 | 너무 멀리 갔는지. `nc`를 다시 실행하면 다시 받는다 (ESP32는 새 연결을 기다린다) |
| 모터가 약하게 돈다 | 모듈이 3.3V 신호로 완전히 켜지지 않는 것일 수 있다. IN 선을 ESP32 핀에서 뺀 뒤, ESP32 3.3V 핀에 직접 연결할 때와 보조배터리 5V에 직접 연결할 때 세기를 비교한다 (`docs/wiring.md` 2장) |
