#!/bin/bash
# 감지 영역 지도: 빠진 자리 확인 (맥북용, 인터넷 없이 된다)
# 두 번 클릭 → 파일 이름을 치고 Enter (그냥 Enter = 오늘 map_ 파일 전부) → 나온 글을 채팅에 붙인다.
# 격자와 기준은 docs/experiments.md 2장과 같다. 판정: 위치마다 계산한 직선거리 ±10 cm, 20번 중 16번 이상.

DIR="${STT_DIR:-$HOME/Desktop/STT데이터/$(date +%Y-%m-%d)}"
echo "폴더: $DIR"
printf "파일 이름 (예: pre_single / 그냥 Enter = 오늘 map_ 파일 전부): "
read -r NAME
if [ -n "$NAME" ]; then
  set -- "$DIR/${NAME%.csv}.csv"
else
  set -- "$DIR"/map_*.csv
fi
if [ ! -e "$1" ]; then
  echo "→ 파일이 없다: $1"
  exit 1
fi

# 먼저 잰 파일부터 읽는다 (같은 자리를 다시 재면 나중 것을 쓴다)
echo "===== 여기부터 복사 ====="
ls -tr "$@" | while IFS= read -r f; do
  echo "@FILE ${f##*/}"
  cat "$f"
  echo
done | tr -d '\r' | awk -F, '
  function grid(cond, bar) {          # 재야 할 범위와 간격
    lim = 0; step = 0
    if (cond ~ /^three/) {
      if (bar == 50)  { lim = 50;  step = 10 }
      if (bar == 100) { lim = 100; step = 10 }
      if (bar == 150) { lim = 140; step = 20 }
    } else {
      if (bar == 50)  { lim = 20; step = 5 }
      if (bar == 100) { lim = 35; step = 5 }
      if (bar == 150) { lim = 50; step = 5 }
    }
  }
  /^@FILE/ { file++; print "파일: " substr($0, 7); next }
  $1 ~ /^[0-9]+$/ && NF == 10 {
    col = ($2 ~ /^three/) ? $5 : ($6 == "4x4" ? 0 : ($6 == "8x8" ? 1 : 2))
    g = $2 SUBSEP $3 SUBSEP $7
    if (!($2 in conds)) { conds[$2] = 1; cname[++nc] = $2 }
    if ($4 == "none") {
      if (bgid[$2] != file "/" $1) { bgid[$2] = file "/" $1; bgmin[$2] = 99999 }
      if ($10 == 0 && $9 < bgmin[$2]) bgmin[$2] = $9
      next
    }
    k = g SUBSEP ($4 + 0) SUBSEP col
    if (id[k] != file "/" $1) { id[k] = file "/" $1; n[k] = 0; seen[k] = 0; lost[k] = 0 }
    n[k]++
    if ($10 == -1) lost[k]++
    d = $9 - 10 * sqrt($3 * $3 + $4 * $4)
    if ($10 == 0 && d <= 100 && d >= -100) seen[k]++
    pos[g, $4 + 0] = 1
    has[g] = 1
  }
  END {
    if (nc == 0) { print "측정한 줄이 없다"; exit }
    for (c = 1; c <= nc; c++) {
      cond = cname[c]; three = (cond ~ /^three/)
      print ""
      print "[" cond "] 한 자리 = " (three ? "센서 0/1/2" : "ROI 4/8/16") "가 막대를 본 횟수 (20번 중)"
      if (!(cond in bgid)) print "  빈 방(e): 안 쟀음"
      else if (bgmin[cond] == 99999) print "  빈 방(e): 잡힌 것 없음"
      else print "  빈 방(e): 가장 가까운 값 " int(bgmin[cond] / 10) " cm" (bgmin[cond] < 2300 ? "  ⚠ 230 cm보다 가깝다" : "")
      for (m = 1; m <= 2; m++) for (bar = 10; bar <= 400; bar++) {
        method = (m == 1) ? "seq" : "all"
        g = cond SUBSEP bar SUBSEP method
        if (!(g in has)) continue
        grid(cond, bar); row = ""; miss = ""; bad = ""; cnt = 0; first = ""; last = ""
        for (p = -400; p <= 400; p++) {
          if (!((g, p) in pos)) {
            if (step && p >= -lim && p <= lim && (p + lim) % step == 0) miss = miss " " p
            continue
          }
          cnt++; cell = ""; any = 0; ok = 1
          for (q = 0; q < 3; q++) {
            k = g SUBSEP p SUBSEP q
            cell = cell (q ? "/" : "") (k in n ? seen[k] : "x")
            if (!(k in n) || n[k] != 20 || lost[k] > 0) ok = 0
            if (k in n && seen[k] >= 16) any = 1
          }
          row = row "  " p ":" cell
          if (!ok) bad = bad " " p
          if (first == "") first = any
          last = any
        }
        print "  " bar " cm 줄 (" method "): " cnt "자리"
        print "   " row
        if (method == "all") continue
        if (!step) print "    (정한 줄이 아니라서 빠진 자리는 보지 않음)"
        else if (miss == "") print "    빠진 자리 없음"
        else print "    ⚠ 빠진 자리:" miss
        if (bad != "") print "    ⚠ 다시 잴 자리 (20번이 안 되거나 응답 없음):" bad
        if (step && miss == "" && (first || last)) print "    ⚠ 끝 자리에서 막대가 보인다. 안 보일 때까지 더 넓힌다"
        done[cond, bar] = 1
      }
      need = ""
      for (bar = 50; bar <= 150; bar += 50)
        if (!((cond, bar) in done) && (cond !~ /^single_/ || bar == 100)) need = need " " bar
      if (need != "") print "  아직 안 잰 줄(cm):" need
    }
  }'
echo "===== 여기까지 복사 ====="
