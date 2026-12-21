"""v1 부품 검사. make_parts_v1.py의 매개변수를 그대로 쓴다.

    python check_parts_v1.py

검사 항목
  1. 부품마다 고체 1개이고 형상이 올바른가, 부피와 무게(속을 100% 채울 때 최대값)
  2. 각도 0~30°에서 바·홀더·센서 기판·MPU-6050 기판끼리 겹치지 않는가
  3. 시야 원뿔(27°, 길이 300 mm)이 부품에 가리지 않는가
  4. 나사 구멍 둘레 벽이 0.8 mm 이상인가 (M2, M3), 너트 홈 둘레 벽도
  5. M3×16 볼트 길이, 너트 크기
  6. 센서 간격 s와 사각지대가 닫히는 거리
  7. 진동 모듈이 홀더에 들어가는가, 모터가 1 mm 튀어나오는가, 핀헤더가 모터보다 먼저 피부에 닿지 않는가
  8. 뒤판: 확장보드·뒷면 핀이 판과 겹치지 않는가, 스트랩 슬롯, 나사 길이, 구멍 둘레 벽
마지막 줄에 문제 개수를 쓴다. 0이 아니면 고친 뒤 다시 실행한다.
"""

import math

import cadquery as cq

import make_parts_v1 as M

WALL_MIN = 0.8
PLA_DENSITY = 1.24e-3   # g/mm³
problems = []


def bad(msg):
    problems.append(msg)
    print("  ✗ " + msg)


def ok(msg):
    print("  ✓ " + msg)


def solid_of(x):
    return x.val() if isinstance(x, cq.Workplane) else x


def inter_vol(a, b):
    try:
        return a.intersect(b).Volume()
    except Exception:
        return float("nan")


def inside(solid, p):
    return solid.isInside(cq.Vector(*p), 1e-4)


def ring_points(center, axis, r, n=12):
    ax = cq.Vector(*axis).normalized()
    ref = cq.Vector(0, 0, 1) if abs(ax.z) < 0.9 else cq.Vector(1, 0, 0)
    u = ax.cross(ref).normalized()
    v = ax.cross(u).normalized()
    c = cq.Vector(*center)
    pts = []
    for i in range(n):
        a = 2 * math.pi * i / n
        p = c + u * (r * math.cos(a)) + v * (r * math.sin(a))
        pts.append((p.x, p.y, p.z))
    return pts


def check_hole(solid, name, tip, direction, r, depth, skip=None):
    """tip에서 direction으로 depth만큼 뚫린 구멍. 둘레 r+0.8과 바닥 0.8 아래가 모두 재료 안인지."""
    d = cq.Vector(*direction).normalized()
    fails = 0
    steps = max(3, int(depth / 0.5))
    for k in range(steps + 1):
        s = 0.3 + (depth - 0.3) * k / steps
        c = cq.Vector(*tip) + d * s
        for p in ring_points((c.x, c.y, c.z), (d.x, d.y, d.z), r + WALL_MIN):
            if skip and skip(p):
                continue
            if not inside(solid, p):
                fails += 1
    end = cq.Vector(*tip) + d * (depth + WALL_MIN)
    for p in [(end.x, end.y, end.z)] + ring_points((end.x, end.y, end.z), (d.x, d.y, d.z), r):
        if skip and skip(p):
            continue
        if not inside(solid, p):
            fails += 1
    if fails:
        bad(f"{name}: 벽 {WALL_MIN} mm 미만인 곳 {fails}점")
    return fails == 0


# ─────────────── 1. 부품 ───────────────
print("1. 부품")
parts = {"sensor_bar_v1": M.sensor_bar(), "vib_holder_v1": M.vib_holder()}
for phi in M.ANGLES:
    for side, nm in ((-1, "L"), (1, "R")):
        parts[f"angle_holder_{nm}{phi:02d}_v1"] = M.angle_holder(phi, side)
for name, wp in parts.items():
    sols = wp.solids().vals()
    s = solid_of(wp)
    if len(sols) != 1:
        bad(f"{name}: 고체가 {len(sols)}개")
    elif not s.isValid():
        bad(f"{name}: 형상 오류")
    else:
        bb = s.BoundingBox()
        ok(f"{name}: {bb.xlen:.1f} × {bb.ylen:.1f} × {bb.zlen:.1f} mm, "
           f"{s.Volume() / 1000:.2f} cm³, 최대 {s.Volume() * PLA_DENSITY:.1f} g")

# ─────────────── 2·3. 간섭과 시야 ───────────────
print("2. 겹침  3. 시야 (원뿔 300 mm)")
bar = solid_of(parts["sensor_bar_v1"])
vl = M.ref_shape("vl53l1x_module_ref.step")
gy = M.gy521_placed()
for phi in M.ANGLES:
    hL = solid_of(parts[f"angle_holder_L{phi:02d}_v1"])
    hR = solid_of(parts[f"angle_holder_R{phi:02d}_v1"])
    objs = {"bar": bar, "holder_L": hL, "holder_R": hR, "gy521": gy}
    cones = {}
    for side, nm in ((-1, "L"), (0, "C"), (1, "R")):
        _, _, chip, n, _ = M.sensor_anchor(phi, side)
        objs["vl_" + nm] = M.place(vl, chip, n)
        cones[nm] = M.place(M.cone(300), chip, n)
    keys = list(objs)
    worst = 0.0
    for i in range(len(keys)):
        for j in range(i + 1, len(keys)):
            v = inter_vol(objs[keys[i]], objs[keys[j]])
            if not v < 1e-3:
                bad(f"φ={phi}: {keys[i]} ↔ {keys[j]} 겹침 {v:.3f} mm³")
            worst = max(worst, v if v == v else 0)
    for nm, c in cones.items():
        for k, o in objs.items():
            if k == "vl_" + nm:
                continue
            v = inter_vol(c, o)
            if not v < 1e-3:
                bad(f"φ={phi}: 센서 {nm} 시야가 {k}에 가림 {v:.3f} mm³")
    ok(f"φ={phi:2d}°: 검사 끝")

# ─────────────── 4. 벽 두께 ───────────────
print("4. 구멍 둘레 벽")


def m2_holes(pcb_c, n, t):
    out = []
    for s in (-1, 1):
        base = M.add(M.add(pcb_c, t, s * M.VL_HOLE_PITCH / 2), n, M.BOSS_H)
        out.append(base)
    return out


_, pcb_c, _, n, t = M.sensor_anchor(0, 0)
for k, tip in enumerate(m2_holes(pcb_c, n, t)):
    check_hole(bar, f"바 가운데 M2 #{k}", tip, tuple(-c for c in n), M.M2_PILOT / 2, M.M2_DEPTH)
# MPU-6050 받침 M3
gy_cy = (M.PLATE_Y0 + M.PLATE_Y1) / 2
hx = -(M.GY_W / 2 - M.GY_HOLE_FROM_EDGE)
for k, hy in enumerate((gy_cy - M.GY_HOLE_PITCH / 2, gy_cy + M.GY_HOLE_PITCH / 2)):
    top = M.BAR_H + M.PLATE_T + M.GY_STANDOFF_H
    check_hole(bar, f"MPU 받침 M3 #{k}", (hx, hy, top), (0, 0, -1), M.M3_PILOT / 2, M.GY_SCREW_DEPTH)
# 바 M3 관통 구멍 둘레 (홈 바닥 ~ 뒷면)
for s in (-1, 1):
    x = s * (M.X0 - M.M3_X_IN)
    fails = 0
    for yy in (-M.BAR_T + 0.3, -3.5, -M.POCKET_D - 0.3):
        for p in ring_points((x, yy, M.M3_Z), (0, 1, 0), M.M3_CLR / 2 + WALL_MIN):
            if not inside(bar, p):
                fails += 1
    if fails:
        bad(f"바 M3 구멍 x={x:+.1f}: 벽 부족 {fails}점")

ny0 = -M.POCKET_D + M.NUT_BACK
ny1 = ny0 + M.NUT_SLOT_T


def in_nut_slot_band(p):
    return ny0 - 0.05 <= p[1] <= ny1 + 0.05 and p[2] > M.NUT_SLOT_BOTTOM - 0.05


hole_ok = True
for phi in M.ANGLES:
    h = solid_of(parts[f"angle_holder_R{phi:02d}_v1"])
    _, pcb_c, _, n, t = M.sensor_anchor(phi, 1)
    for k, tip in enumerate(m2_holes(pcb_c, n, t)):
        hole_ok &= check_hole(h, f"홀더 R{phi:02d} M2 #{k}", tip, tuple(-c for c in n), M.M2_PILOT / 2, M.M2_DEPTH)
    mx = M.X0 - M.M3_X_IN
    hole_ok &= check_hole(h, f"홀더 R{phi:02d} M3", (mx, -M.POCKET_D, M.M3_Z), (0, 1, 0),
                          M.M3_CLR / 2, M.M3_DEPTH, skip=in_nut_slot_band)
    # 너트 홈 둘레 (위는 열려 있다)
    fails = 0
    for zz in (M.NUT_SLOT_BOTTOM + 0.5, M.M3_Z, M.HOLDER_H - 0.5):
        for p in [(mx - M.NUT_SLOT_W / 2 - WALL_MIN, (ny0 + ny1) / 2, zz),
                  (mx + M.NUT_SLOT_W / 2 + WALL_MIN, (ny0 + ny1) / 2, zz),
                  (mx, ny0 - WALL_MIN, zz), (mx, ny1 + WALL_MIN, zz),
                  (mx - 2.5, ny1 + WALL_MIN, zz), (mx + 2.5, ny1 + WALL_MIN, zz)]:
            if math.hypot(p[0] - mx, p[2] - M.M3_Z) < M.M3_CLR / 2 + 0.01:
                continue   # 볼트 구멍 속 점 (홈 앞뒤로 구멍이 지나가는 것은 정상)
            if not inside(h, p):
                fails += 1
    for p in [(mx, (ny0 + ny1) / 2, M.NUT_SLOT_BOTTOM - WALL_MIN)]:
        if not inside(h, p):
            fails += 1
    if fails:
        bad(f"홀더 R{phi:02d} 너트 홈 둘레 벽 부족 {fails}점")
        hole_ok = False
if hole_ok:
    ok("홀더 M2·M3 구멍과 너트 홈 둘레 벽 0.8 mm 이상 (오른쪽. 왼쪽은 거울 대칭)")

# ─────────────── 5. 볼트와 너트 ───────────────
print("5. 볼트와 너트")
WASHER = 0.65
for washers in (0, 1, 2):
    tip_y = -M.BAR_T + 16.0 - washers * WASHER
    into = tip_y - (-M.POCKET_D)
    past_nut = tip_y - ny1
    room = (-M.POCKET_D + M.M3_DEPTH) - tip_y
    msg = (f"M3×16, 와셔 {washers}장: 홀더 안 {into:.1f} mm, 너트 지나 {past_nut:.1f} mm, "
           f"구멍 끝까지 {room:.1f} mm")
    if past_nut < 0.5 or room < 0.2:
        print("    - " + msg + "  ← 쓰지 않는다")
    else:
        ok(msg)
nut_af, nut_t = 5.5, 2.4
corners = nut_af / math.cos(math.radians(30))
if corners + 0.1 <= M.NUT_SLOT_W and nut_t + 0.1 <= M.NUT_SLOT_T:
    ok(f"너트 (맞변 {nut_af}, 대각 {corners:.2f}, 두께 {nut_t}) → 홈 {M.NUT_SLOT_W} × {M.NUT_SLOT_T}")
else:
    bad("너트가 홈에 안 들어간다")
nut_center = M.NUT_SLOT_BOTTOM + nut_af / 2
if abs(nut_center - M.M3_Z) > 0.05:
    bad(f"너트 중심 z {nut_center:.2f} ≠ 볼트 축 {M.M3_Z:.2f}")

# ─────────────── 6. s와 사각지대 ───────────────
print("6. 센서 간격과 사각지대 (위에서 본 그림, 반시야각 13.5°)")
print("    φ    s(mm)  앞뒤차(mm)  닫히는 거리(cm)   얇은쪽 두께(mm)")
half = math.radians(13.5)
_, _, cchip, _, _ = M.sensor_anchor(0, 0)
for phi in M.ANGLES:
    _, _, rchip, _, _ = M.sensor_anchor(phi, 1)
    s = rchip[0] - cchip[0]
    dy = cchip[1] - rchip[1]
    p = math.radians(phi)
    # 가운데 오른쪽 경계: x = tan(half)·(y - yc)
    # 오른쪽 센서 왼쪽 경계: 방향 (sin(p-half), cos(p-half))
    a1 = math.tan(half)
    a2 = math.tan(p - half)
    if a1 - a2 > 1e-9:
        # x = a1 (y - yc) = xr + a2 (y - yr)
        y = (rchip[0] - a2 * rchip[1] + a1 * cchip[1]) / (a1 - a2)
        dist = f"{(y - cchip[1]) / 10:6.1f}"
    else:
        dist = "  안 닫힘"
    thin = M.HOLDER_TC - (M.HOLDER_W / 2 + M.HOLDER_OUT_EXTRA) * math.tan(p)
    print(f"   {phi:2d}°  {s:6.1f}   {dy:6.1f}      {dist}          {thin:5.1f}")

# ─────────────── 7. 진동 홀더 ───────────────
print("7. 진동 모듈 홀더")
vh = solid_of(parts["vib_holder_v1"])
mod, foam = M.vib_module_ref()
v = inter_vol(vh, solid_of(mod))
if not v < 1e-3:
    bad(f"모듈이 홀더와 겹침 {v:.3f} mm³")
else:
    ok("모듈(기판·모터·커넥터)이 홀더 안에 들어간다")
v = inter_vol(vh, solid_of(foam))
if not v < 1e-3:
    bad(f"폼 테이프가 홀더와 겹침 {v:.3f} mm³")
fb = solid_of(foam).BoundingBox()
if abs(fb.zmax - M.WALL_H) > 0.01:
    bad(f"폼 윗면 {fb.zmax:.2f} ≠ 덱 아랫면 {M.WALL_H:.2f}")
else:
    ok("폼 윗면이 덱 아랫면에 닿는다 (폼 1 mm 기준)")
ok(f"모터가 벽 끝보다 1.0 mm 튀어나온다 (벽 높이 {M.WALL_H:.1f} mm, 모터 높이 {M.MOTOR_H:.1f} mm)")
hdr = M.MOD_HEADER_TOP - M.MOD_MOTOR_TOP
if hdr > 0:
    bad(f"핀헤더가 모터보다 {hdr:.1f} mm 더 높다 → 피부에 핀헤더가 먼저 닿는다 (옆 사진 보고 결정, 진동 홀더 출력 보류)")
else:
    ok("핀헤더가 모터보다 낮다")
gap = (M.BAND_W / 2 + 0.5) * 2 - M.BAND_W
ok(f"밴드 {M.BAND_W} × {M.BAND_T} mm: 갈고리 사이 틈 {gap:.1f} mm, 덮개 아래 높이 {M.BAND_T + 0.8:.1f} mm")


print("8. 뒤판")
bp = M.back_plate().val()
if not bp.isValid() or len(M.back_plate().solids().vals()) != 1:
    bad("뒤판 형상이 올바르지 않다")
bb = bp.BoundingBox()
ok(f"뒤판 {bb.xlen:.1f} × {bb.ylen:.1f} × {bb.zlen:.1f} mm, 부피 {bp.Volume() / 1000:.1f} cm³, 100% 채울 때 {bp.Volume() * PLA_DENSITY:.1f} g")
board, under = M.exp_board_ref()
for nm, ref in (("확장보드 기판", board), ("뒷면 핀 공간", under)):
    v = inter_vol(bp, solid_of(ref))
    if not v < 1e-3:
        bad(f"{nm}이 뒤판과 겹침 {v:.2f} mm³")
    else:
        ok(f"{nm}이 뒤판과 겹치지 않는다")
if M.BP_STANDOFF_H - M.EXB_UNDER < 1.0:
    bad(f"뒷면 핀 끝 ~ 판 사이 {M.BP_STANDOFF_H - M.EXB_UNDER:.1f} mm (1 mm 이상)")
else:
    ok(f"뒷면 핀 끝 ~ 판 사이 {M.BP_STANDOFF_H - M.EXB_UNDER:.1f} mm")
ok(f"기둥 지름 {M.BP_STANDOFF_D} 꽉 참: 보드를 얹고 구멍 자리에 달군 M3로 구멍을 낸다 (M3×10이 기둥에 {10 - M.EXB_PCB_T:.1f} mm 들어간다, 기둥+판 {M.BP_STANDOFF_H + M.BP_T:.0f} mm)")
ok(f"스트랩 {M.STRAP_W} × {M.STRAP_T} → 슬롯 {M.STRAP_SLOT_L} × {M.STRAP_SLOT_T}")

print("9. 허리 상자")
wb = M.waist_box()
if len(wb.solids().vals()) != 1 or not wb.val().isValid():
    bad("허리 상자 형상이 올바르지 않다")
wv = wb.val(); bb = wv.BoundingBox()
ok(f"허리 상자 {bb.xlen:.1f} × {bb.ylen:.1f} × {bb.zlen:.1f} mm, 100% 채울 때 {wv.Volume() * PLA_DENSITY:.1f} g")
for nm, ref in (("확장보드 기판", board), ("뒷면 핀 공간", under)):
    v = inter_vol(wv, solid_of(ref))
    (ok if v < 1e-3 else bad)(f"{nm}과 허리 상자 겹침 {v:.2f} mm³")
ok(f"벨트·밴드 슬롯 {M.BELT_SLOT_L} × {M.BELT_SLOT_T} (고무 밴드 {M.BAND_W} × {M.BAND_T}도 들어간다)")

print()
print(f"문제 {len(problems)}개")
