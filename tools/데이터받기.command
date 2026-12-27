#!/bin/bash
# Space-to-Touch 데이터 받기 (맥북용)
# ESP32가 Wi-Fi로 보내는 데이터를 받아서 날짜별 폴더에 CSV 파일로 저장한다.
#
# 쓰는 법 (자세한 내용: docs/esp32.md 3장)
#   1. ESP32를 켜고, 맥북 Wi-Fi를 SpaceToTouch에 연결한다 (비밀번호 touch1234).
#   2. 이 파일을 두 번 클릭한다.
#   3. 실험 이름을 치고 Enter → 받기 시작. 명령(c, q, d, z 등)은 글자를 치고 Enter.
#   4. 실험이 끝나면 Ctrl + C → 다음 실험 이름을 묻는다. 끝내려면 이름 없이 Enter.

HOST=192.168.4.1
PORT=2323
BASE="$HOME/Desktop/STT데이터"

# Ctrl + C는 지금 받는 실험만 끝낸다 (창은 닫히지 않는다)
trap 'echo' INT

echo "=== Space-to-Touch 데이터 받기 ==="
echo "맥북 Wi-Fi가 SpaceToTouch에 연결되어 있어야 한다."

while true; do
  DIR="$BASE/$(date +%Y-%m-%d)"
  mkdir -p "$DIR"
  echo
  echo "저장 폴더: $DIR"
  printf "실험 이름 (예: approach_fast_1 / 끝내려면 그냥 Enter): "
  read -r NAME || break
  [ -z "$NAME" ] && break

  if ! [[ "$NAME" =~ ^[A-Za-z0-9_-]+$ ]]; then
    echo "→ 영어, 숫자, _, - 만 쓴다. 다시 입력하세요."
    continue
  fi
  FILE="$DIR/$NAME.csv"
  if [ -e "$FILE" ]; then
    echo "→ 오늘 같은 이름의 파일이 이미 있다. 회차 번호를 바꾸세요 (예: _2)."
    continue
  fi

  {
    echo "# 실험: $NAME"
    echo "# 받기 시작: $(date '+%Y-%m-%d %H:%M:%S')"
  } > "$FILE"

  echo "연결하는 중... (끝낼 때는 Ctrl + C)"
  nc -G 5 "$HOST" "$PORT" | tee -ai "$FILE"

  # 받은 결과 요약: 데이터 줄 수와 시간 간격이 가장 크게 빈 곳 (무선 끊김 확인)
  read -r LINES GAP <<< "$(awk -F, '/^[PS][0-9]/ { n++ }
                                     /^[0-9]/ && !/BLOCK START/ { n++; if (p != "" && $1 - p > m) m = $1 - p; p = $1 }
                                     END { print n + 0, m + 0 }' "$FILE")"
  echo
  if [ "$LINES" -eq 0 ] && grep -qv '^#' "$FILE"; then
    echo "→ 저장: $FILE (모르는 형식이라 줄 수는 세지 못했다. 파일은 남겨 둔다)"
  elif [ "$LINES" -eq 0 ]; then
    rm -f "$FILE"
    echo "→ 받은 데이터가 없어서 파일을 지웠다."
    echo "  Wi-Fi가 SpaceToTouch인지, ESP32에 전원이 들어왔는지, 02·03·04·06·07 스케치인지 확인한다."
  else
    echo "→ 저장: $FILE"
    echo "  데이터 $LINES 줄, 가장 크게 빈 시간 간격 $GAP ms"
    [ "$GAP" -gt 500 ] && echo "  ⚠️ 0.5초 넘게 끊긴 곳이 있다. 일지에 적는다 (맥북과 너무 멀었는지 확인)."
  fi
done

echo "끝. 원래 Wi-Fi로 돌아간 뒤 오늘 폴더를 Google 드라이브에 올린다."
open "$BASE"
