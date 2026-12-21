"""Space-to-Touch v1 출력 부품 초안 (12/4, Claude가 만든 초안 → 학생이 실측으로 고친다).

만드는 것
  - sensor_bar_v1          : 센서 바 (가운데 센서 받침, 바깥 홀더 자리, MPU-6050 윗판, 고프로 손가락)
  - angle_holder_{L,R}{φ}  : 바깥 센서 각도 홀더 (φ = 0, 15, 20, 25, 30)
  - vib_holder_v1          : 진동 모듈 홀더 (밴드 갈고리 4개)
  - assembly_check_{φ}     : Fusion 360에서 겹쳐 보는 조립본 (참고 부품, 시야 원뿔 포함)

실측하면 아래 "매개변수"의 숫자만 고치고 다시 실행한다.
    python make_parts_v1.py          # STEP·STL을 이 폴더에 쓴다
    python check_parts_v1.py         # 간섭·시야·벽 두께 검사

좌표 (센서 바 조립): 단위 mm. x = 오른쪽, y = 앞(센서가 보는 쪽), z = 위.
바 앞면 y = 0, 바 뒷면 y = -6, 바·홀더 아래 끝 z = 0. 설명은 docs/design-notes.md 4-8, 4-9.
"""

import math
from pathlib import Path

import cadquery as cq

OUT = Path(__file__).parent

# ═══════════════ 매개변수 ═══════════════
# --- VL53L1X 모듈 (판매처 도면 + 가정) ---
VL_W = 20.0            # 기판 폭
VL_LOBE_H = 8.5        # 둥근 윗부분 높이 (기판 윗변 ~ 핀 부분 시작)
VL_HOLE_PITCH = 16.0   # M2 구멍 간격
PCB_T = 1.6            # 기판 두께 (가정)
CHIP_H = 1.56          # 칩 높이 (ST 데이터시트)

# --- 각도 홀더 ---
HOLDER_W = 20.0        # 바닥 폭 (안쪽 끝 ~ 가운데)
HOLDER_OUT_EXTRA = 1.0 # 바깥쪽으로 더 넓힌 폭 (센서를 바깥으로 옮겨서 받침 기둥을 받치려고)
HOLDER_H = VL_LOBE_H   # 높이 = 기판 윗부분 높이 (기판 윗변을 홀더 윗면에 맞춘다)
HOLDER_TC = 11.0       # 가운데 두께 (뒷면 ~ 앞면, 그중 1 mm는 바의 홈 안)
POCKET_D = 1.0         # 바 앞면 홈 깊이
POCKET_CLR = 0.2       # 홈 둘레 틈
GAP = 1.0              # 가운데 블록과 바깥 홀더 사이 틈
PCB_SHIFT = 0.8        # 바깥 센서를 홀더 면 가운데에서 바깥으로 옮긴 거리
ANGLES = [0, 15, 20, 25, 30]

# --- 받침 기둥과 M2 ---
BOSS_D = 4.5
BOSS_H = 3.0           # 기판 뒷면 부품 공간
M2_PILOT = 1.95        # M2를 바로 박는 구멍. 12/21 1차 시험 출력에서 1.75는 M2가 안 들어가서 키움
M2_DEPTH = 7.0         # 기둥 끝에서 깊이 = 기둥 3 + 몸통 안 4  (M2×8: 기판 1.6 + 6.4 나사산)
HOLE_Z = HOLDER_H - VL_LOBE_H / 2   # 기판 구멍 높이 (z = 4.25)

# --- M3 (바 → 홀더) ---
M3_CLR = 3.4
M3_Z = HOLDER_H / 2    # 볼트 높이 (z = 4.25)
M3_X_IN = 2.0          # 볼트를 홀더 가운데에서 안쪽(두꺼운 쪽)으로 옮긴 거리. 30°에서 구멍 끝이 앞면을 뚫지 않게
M3_DEPTH = 10.2        # 홀더 뒷면에서 막힌 구멍 깊이 (M3×16 끝이 9.7 mm 들어온다)
NUT_SLOT_W = 6.5       # 너트 홈 폭 (맞변 5.5 너트를 맞변이 수평이 되게 넣는다)
NUT_SLOT_T = 2.6       # 너트 홈 두께 (너트 2.4)
NUT_BACK = 2.0         # 홀더 뒷면 ~ 너트 홈 사이 살
NUT_SLOT_BOTTOM = M3_Z - 2.75   # 너트 아래 맞변이 닿는 높이 → 너트 중심 = 볼트 축

# --- 센서 바 ---
BAR_T = 6.0
BAR_H = 16.0
CENTER_HALF = 10.0     # 가운데 블록 x = ±10
CENTER_FACE_Y = HOLDER_TC - POCKET_D   # 가운데 블록 앞면 y = 10 (바깥 0° 홀더 앞면과 같은 평면)
X0 = CENTER_HALF + GAP + HOLDER_W / 2  # 바깥 홀더 중심 x = 21
BAR_HALF = X0 + HOLDER_W / 2 + HOLDER_OUT_EXTRA + POCKET_CLR + 1.8   # 바 끝 벽 1.8 mm

# --- MPU-6050 (GY-521) 윗판 ---
GY_W, GY_L = 16.4, 21.2       # x(좌우) × y(앞뒤): X 화살표(긴 변)가 앞을 향한다
GY_HOLE_PITCH = 15.5          # 실측 확인
GY_HOLE_FROM_EDGE = 2.6       # 실측 확인
PLATE_T = 2.0
PLATE_Y0, PLATE_Y1 = -BAR_T, -BAR_T + GY_L   # y = -6 ~ 15.2
VISOR_Z_AT_FACE = 6.5         # 차양 45° 아랫면이 가운데 블록 앞면(y = 10)과 만나는 높이
GY_STANDOFF_D, GY_STANDOFF_H = 6.0, 2.0
M3_PILOT = 2.7                # M3를 바로 박는 구멍
BP_M3_DEPTH = 8.6             # 뒤판 기둥 끝에서 깊이 (M3×10: 보드 1.6 + 8.4)
GY_SCREW_DEPTH = 7.6          # 받침 끝에서 깊이 (M3×10: 기판 1.6 + 7.1 나사산 + 여유)

# --- 고프로 손가락 (인터넷 실측값: 두께 3.02, 틈 3.12, 구멍 5.09 → 스트랩에 끼워 보고 고친다) ---
GP_T = 3.0
GP_GAP = 3.2
GP_HOLE = 5.3
GP_R = 7.5
GP_AXIS_Z = BAR_H / 2
GP_AXIS_BACK = 8.5            # 바 뒷면에서 축까지 (스트랩 손가락 끝 반지름 7.5 + 1)

# --- 진동 모듈 홀더 (4-9) ---
MOD_W, MOD_L = 24.5, 21.0     # 모듈: x(밴드를 가로지름) × y(밴드 방향)
MOTOR_D = 10.0
MOD_MOTOR_TOP = 4.8           # 12/15 실측: 기판 아랫면 ~ 모터 꼭대기
# 12/15 실측: 핀헤더 꼭대기 8.0 (모터보다 3.2 높아 피부에 먼저 닿음) → 12/16 핀헤더를 떼고 전선을 직접 납땜했다
MOD_HEADER_TOP = PCB_T + 1.6  # 전선(지름 약 1.6)이 기판에 누운 높이 (가정, 납땜 뒤 높이 확인)
WIRE_GROOVE_W, WIRE_GROOVE_D = 4.0, 1.0   # 덱 아랫면 전선 홈: 전선이 기판 뒤쪽으로 나와도 들어가게
MOTOR_H = MOD_MOTOR_TOP - PCB_T   # 기판 윗면 ~ 모터 꼭대기 (모듈 기판 두께는 1.6 가정)
MOTOR_X = -MOD_W / 2 + 2.0 + MOTOR_D / 2   # 모터 중심 (핀헤더 반대쪽, 사진으로 어림)
FOAM_T = 1.0                  # 폼 양면테이프 두께
POCKET_CLR_V = 0.5
WALL_T = 1.2
WALL_H = PCB_T + MOTOR_H      # 폼 1 + 기판 + 모터 − 1(모터가 튀어나오는 양)
DECK_T = 2.0
DECK_X = 56.0                 # 밴드를 가로지르는 길이
DECK_Y = 25.0                 # 밴드 방향 길이
BAND_W = 50.0                 # 12/15 실측
BAND_T = 2.7                  # 12/15 실측 (약)
HOOK_T, HOOK_L, HOOK_LIP, HOOK_LIP_T = 2.0, 4.0, 2.5, 1.2
NOTCH_W = 12.0                # 핀헤더 쪽 벽 홈 (밴드 방향 폭)
FOOT_T = 2.0                  # 날개 끝 발 두께

# --- 뒤판 (4-7, 12/15) ---
EXB_W, EXB_H = 77.5, 52.5     # 확장보드 외형 (12/15 실측. 판매처 78은 틀림)
EXB_PCB_T = 1.6               # 가정
EXB_UNDER = 4.0               # ★ 확인: 뒷면 핀 끝 길이. 높이 14.5·18.7이 책상에서 잰 값이라면 약 4
# 구멍 중심 (왼쪽 아래 모서리 기준 x 오른쪽, y 위). 사진에서 읽은 값(±0.5) → 캘리퍼스로 확인한다
# 번호는 사용자 사진: 1 왼쪽 위, 2 왼쪽 아래, 3 오른쪽 위(DC 잭 옆), 4 오른쪽 아래
EXB_HOLES = [(2.3, 45.7), (1.9, 19.2), (62.7, 51.2), (61.9, 4.8)]
BP_T = 3.0                    # 판 두께
BP_STANDOFF_H = 6.0           # 판 윗면 ~ 보드 뒷면 (뒷면 핀 4 + 여유 2)
BP_STANDOFF_D = 8.0           # 12/16 결정: 꽉 찬 기둥. 보드 구멍 자리에 달군 M3 나사로 구멍을 낸다 (구멍 위치 오차를 흡수)
BP_CLR = 0.3                  # 보드 외형과 멈춤턱 사이 틈
STOP_L, STOP_T, STOP_UP = 4.0, 2.5, 1.2   # 멈춤턱: 길이, 두께, 보드 윗면보다 높은 양
STRAP_W, STRAP_T = 38.0, 1.8  # 헤드 스트랩 뒤 띠 (12/15 실측)
STRAP_SLOT_L, STRAP_SLOT_T = STRAP_W + 1.5, STRAP_T + 1.2   # 슬롯 39.5 × 3.0
STRAP_GAP = 6.0               # 보드 끝 ~ 슬롯 (오른쪽은 DC 잭·USB가 약 5 mm 튀어나온다)
STRAP_BAR = 5.5               # 슬롯 바깥 살
TIE_STRIP = 8.0               # 보드 아래 케이블타이 띠
TIE_SLOT_W, TIE_SLOT_L, TIE_PITCH = 2.0, 4.5, 8.0   # 케이블타이 구멍 (가로 × 세로), 두 구멍 사이
TIE_X = (12.0, 65.0)          # 왼쪽: I2C·모터 선, 오른쪽: USB 선
# 허리 상자 (12/16·12/20 결정: ESP32를 허리 옆구리에). 뒤판과 같은 판에 슬롯만 크게: 벨트(폭 40 이하) 또는 고무 밴드(50 × 2.7)
BELT_SLOT_L, BELT_SLOT_T = 52.0, 5.0
WB_RIM_H = 4.0                # 보드 윗면보다 높은 테두리 (옷에 걸리지 않게)


# ═══════════════ 도우미 ═══════════════
def box(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def cyl_along(p, d, r, length):
    """점 p에서 방향 d로 길이 length인 원기둥."""
    d = cq.Vector(*d).normalized()
    return cq.Workplane("XY").add(cq.Solid.makeCylinder(r, length, cq.Vector(*p), d))


def frame(phi_deg):
    """오른쪽 홀더 앞면의 법선 n과 접선 t (위에서 볼 때)."""
    r = math.radians(phi_deg)
    n = (math.sin(r), math.cos(r), 0.0)
    t = (math.cos(r), -math.sin(r), 0.0)
    return n, t


def add(a, b, k=1.0):
    return tuple(ai + k * bi for ai, bi in zip(a, b))


def sensor_anchor(phi_deg, side):
    """센서(칩 윗면 중심) 위치, 보는 방향 n, 기판 가로 방향 t. side: -1 왼쪽, 0 가운데, +1 오른쪽."""
    if side == 0:
        face = (0.0, CENTER_FACE_Y, HOLE_Z)
        n, t = (0.0, 1.0, 0.0), (1.0, 0.0, 0.0)
        pcb_c = face
    else:
        n, t = frame(phi_deg)
        face = (X0, CENTER_FACE_Y, HOLE_Z)
        pcb_c = add(face, t, PCB_SHIFT)
        if side < 0:
            n, t = (-n[0], n[1], 0.0), (-t[0], t[1], 0.0)
            pcb_c = (-pcb_c[0], pcb_c[1], pcb_c[2])
            face = (-face[0], face[1], face[2])
    chip = add(pcb_c, n, BOSS_H + PCB_T + CHIP_H)
    return face, pcb_c, chip, n, t


def bosses_on_face(solid, pcb_c, n, t):
    """기판 구멍 두 곳에 받침 기둥을 세우고 M2 구멍을 낸다."""
    for s in (-1, 1):
        base = add(pcb_c, t, s * VL_HOLE_PITCH / 2)
        # 기둥은 면 안쪽 0.5 mm부터 시작해 면에 확실히 붙게 한다
        start = add(base, n, -0.5)
        solid = solid.union(cyl_along(start, n, BOSS_D / 2, BOSS_H + 0.5))
    for s in (-1, 1):
        base = add(pcb_c, t, s * VL_HOLE_PITCH / 2)
        tip = add(base, n, BOSS_H)
        start = add(tip, n, 0.01)
        solid = solid.cut(cyl_along(start, tuple(-c for c in n), M2_PILOT / 2, M2_DEPTH + 0.01))
    return solid


# ═══════════════ 각도 홀더 (오른쪽 기준) ═══════════════
def angle_holder_right(phi_deg):
    n, t = frame(phi_deg)
    back_y = -POCKET_D
    body = box(X0 - HOLDER_W / 2, X0 + HOLDER_W / 2 + HOLDER_OUT_EXTRA, back_y, 40, 0, HOLDER_H)
    # 앞면: (X0, CENTER_FACE_Y)를 지나고 법선 n인 평면으로 자른다
    big = 200.0
    cutter = (cq.Workplane(cq.Plane(origin=(X0, CENTER_FACE_Y, 0), xDir=t, normal=n))
              .rect(big, big).extrude(big))
    body = body.cut(cutter)
    _, pcb_c, _, _, _ = sensor_anchor(phi_deg, +1)
    body = bosses_on_face(body, pcb_c, n, t)
    # M3 막힌 구멍 (뒷면에서)
    mx = X0 - M3_X_IN
    body = body.cut(cyl_along((mx, back_y - 0.01, M3_Z), (0, 1, 0), M3_CLR / 2, M3_DEPTH + 0.01))
    # 너트 홈 (윗면에서 아래로)
    ny0 = back_y + NUT_BACK
    body = body.cut(box(mx - NUT_SLOT_W / 2, mx + NUT_SLOT_W / 2, ny0, ny0 + NUT_SLOT_T,
                        NUT_SLOT_BOTTOM, HOLDER_H + 1))
    # 표시: 윗면 뒤쪽 모서리에 각도만큼 홈(5°당 1개가 아니라 읽기 쉬운 숫자 대신 홈 개수: 0°=0, 15°=1, 20°=2, 25°=3, 30°=4)
    marks = {0: 0, 15: 1, 20: 2, 25: 3, 30: 4}[phi_deg]
    for i in range(marks):
        mx = X0 + HOLDER_W / 2 + HOLDER_OUT_EXTRA - 2.0 - i * 1.6
        body = body.cut(box(mx - 0.4, mx + 0.4, back_y - 0.01, back_y + 3.0, HOLDER_H - 0.6, HOLDER_H + 1))
    return body


def angle_holder(phi_deg, side):
    h = angle_holder_right(phi_deg)
    if side < 0:
        h = h.mirror("YZ")
    return h


# ═══════════════ 센서 바 ═══════════════
def sensor_bar():
    bar = box(-BAR_HALF, BAR_HALF, -BAR_T, 0, 0, BAR_H)
    # 가운데 블록 (가운데 센서 받침, 0° 고정)
    center = box(-CENTER_HALF, CENTER_HALF, -0.5, CENTER_FACE_Y, 0, BAR_H)
    bar = bar.union(center)
    # 차양: MPU 앞쪽 나사 받침을 받친다. 아랫면을 45°로 깎아 서포트 없이 출력한다.
    # 경사선은 가운데 센서 기판 윗변(y 13~14.6, z 8.5)에서 1 mm 이상 떨어진다.
    vz = VISOR_Z_AT_FACE
    visor = (cq.Workplane("YZ").polyline([(CENTER_FACE_Y - 0.5, vz - 0.5), (PLATE_Y1, vz + PLATE_Y1 - CENTER_FACE_Y),
                                          (PLATE_Y1, BAR_H + 0.01), (CENTER_FACE_Y - 0.5, BAR_H + 0.01)]).close()
             .extrude(2 * CENTER_HALF).translate((-CENTER_HALF, 0, 0)))
    bar = bar.union(visor)
    # 가운데 센서 받침 기둥
    _, pcb_c, _, n, t = sensor_anchor(0, 0)
    bar = bosses_on_face(bar, pcb_c, n, t)
    # 바깥 홀더 자리 홈 + M3 관통 구멍
    for s in (-1, 1):
        if s > 0:
            x_in, x_out = X0 - HOLDER_W / 2 - POCKET_CLR, X0 + HOLDER_W / 2 + HOLDER_OUT_EXTRA + POCKET_CLR
        else:
            x_in, x_out = -(X0 + HOLDER_W / 2 + HOLDER_OUT_EXTRA + POCKET_CLR), -(X0 - HOLDER_W / 2 - POCKET_CLR)
        bar = bar.cut(box(x_in, x_out, -POCKET_D, 0.01, -1, HOLDER_H + POCKET_CLR))
        bar = bar.cut(cyl_along((s * (X0 - M3_X_IN), -BAR_T - 0.01, M3_Z), (0, 1, 0), M3_CLR / 2, BAR_T + 0.02))
    # 윗판 (MPU-6050)
    plate = box(-CENTER_HALF, CENTER_HALF, PLATE_Y0, PLATE_Y1, BAR_H, BAR_H + PLATE_T)
    bar = bar.union(plate)
    gy_cy = (PLATE_Y0 + PLATE_Y1) / 2
    hole_x = -(GY_W / 2 - GY_HOLE_FROM_EDGE)   # 구멍 줄은 왼쪽, 핀 줄은 오른쪽
    holes = [(hole_x, gy_cy - GY_HOLE_PITCH / 2), (hole_x, gy_cy + GY_HOLE_PITCH / 2)]
    top = BAR_H + PLATE_T
    for hx, hy in holes:
        bar = bar.union(cyl_along((hx, hy, top - 0.5), (0, 0, 1), GY_STANDOFF_D / 2, GY_STANDOFF_H + 0.5))
        bar = bar.cut(cyl_along((hx, hy, top + GY_STANDOFF_H + 0.01), (0, 0, -1), M3_PILOT / 2, GY_SCREW_DEPTH + 0.01))
    # 고프로 손가락 2개
    ay = -BAR_T - GP_AXIS_BACK
    for x0 in (GP_GAP / 2, -GP_GAP / 2 - GP_T):
        f = box(x0, x0 + GP_T, ay, -BAR_T + 0.5, 0, GP_AXIS_Z + GP_R)
        f = f.union(cyl_along((x0, ay, GP_AXIS_Z), (1, 0, 0), GP_R, GP_T))
        # 바닥 쪽 45° 모따기 (원 안쪽만 깎아서 스트랩과 닿을 일이 없다): z = -(y - ay) 아래를 깎는다
        cut = (cq.Workplane("YZ").polyline([(ay, -0.01), (ay - 20, -0.01), (ay - 20, 20 - 0.01)]).close()
               .extrude(GP_T + 0.2).translate((x0 - 0.1, 0, 0)))
        f = f.cut(cut)
        f = f.cut(cyl_along((x0 - 0.1, ay, GP_AXIS_Z), (1, 0, 0), GP_HOLE / 2, GP_T + 0.2))
        bar = bar.union(f)
    return bar


# ═══════════════ 진동 모듈 홀더 ═══════════════
def gopro_test():
    """고프로 손가락 시험 조각: 바 뒤 가운데(폭 20, 두께 3)와 손가락만 잘라 낸다. 스트랩에 끼워 보는 용도."""
    return sensor_bar().intersect(box(-10, 10, -BAR_T - GP_AXIS_BACK - GP_R - 1, -3, 0, BAR_H))


def vib_holder():
    """z = 0 이 벽 끝(피부 쪽). 출력도 이 방향(벽 끝을 바닥에)."""
    ix, iy = MOD_W + 2 * POCKET_CLR_V, MOD_L + 2 * POCKET_CLR_V
    ox, oy = ix + 2 * WALL_T, iy + 2 * WALL_T
    walls = box(-ox / 2, ox / 2, -oy / 2, oy / 2, 0, WALL_H + 0.01).cut(
        box(-ix / 2, ix / 2, -iy / 2, iy / 2, -1, WALL_H + 1))
    # 핀헤더 쪽(+x) 벽 홈
    walls = walls.cut(box(ix / 2 - 0.1, ox / 2 + 0.1, -NOTCH_W / 2, NOTCH_W / 2, -1, WALL_H + 0.02))
    deck = box(-DECK_X / 2, DECK_X / 2, -DECK_Y / 2, DECK_Y / 2, WALL_H, WALL_H + DECK_T)
    h = walls.union(deck)
    # 전선 홈: 납땜 자리(+x 끝) 위 덱 아랫면을 1 mm 파낸다
    h = h.cut(box(ix / 2 - WIRE_GROOVE_W, DECK_X / 2 + 0.1, -NOTCH_W / 2, NOTCH_W / 2, WALL_H - 0.1, WALL_H + WIRE_GROOVE_D))
    # 날개 끝 발: 벽 끝을 바닥에 놓고 출력할 때 날개가 공중에 뜨지 않게 (벽 ~ 발 사이는 브리지)
    for sx in (-1, 1):
        h = h.union(box(min(sx * (DECK_X / 2 - FOOT_T), sx * DECK_X / 2), max(sx * (DECK_X / 2 - FOOT_T), sx * DECK_X / 2),
                        -DECK_Y / 2, DECK_Y / 2, 0, WALL_H + 0.01))
    # 핀헤더 쪽(+x) 발에도 같은 홈: 점퍼선이 지나간다
    h = h.cut(box(DECK_X / 2 - FOOT_T - 0.1, DECK_X / 2 + 0.1, -NOTCH_W / 2, NOTCH_W / 2, -1, WALL_H))
    # 피부에 닿는 모서리(벽 끝, 발 끝) 둥글게
    try:
        h = h.edges(cq.selectors.BoxSelector((-DECK_X, -DECK_Y, -0.1), (DECK_X, DECK_Y, 0.1))).fillet(0.5)
    except Exception:
        print("경고: 진동 홀더 모서리를 둥글게 하지 못했다 (출력 뒤 사포로 다듬는다)")
    # 갈고리
    z0 = WALL_H + DECK_T
    lip_z = z0 + BAND_T + 0.8
    for sx in (-1, 1):
        for sy in (-1, 1):
            xi = sx * (BAND_W / 2 + 0.5)
            xo = sx * (BAND_W / 2 + 0.5 + HOOK_T)
            y0 = sy * (DECK_Y / 2 - HOOK_L) if sy > 0 else -DECK_Y / 2
            y1 = DECK_Y / 2 if sy > 0 else -DECK_Y / 2 + HOOK_L
            post = box(min(xi, xo), max(xi, xo), y0, y1, z0 - 0.01, lip_z + HOOK_LIP_T)
            # 덮개: 아래면이 기둥에서 안쪽으로 45° 올라간다
            xt = xi - sx * HOOK_LIP
            lip = (cq.Workplane("XZ").polyline([(xi, lip_z), (xt, lip_z + HOOK_LIP),
                                                (xt, lip_z + HOOK_LIP + HOOK_LIP_T),
                                                (xi, lip_z + HOOK_LIP + HOOK_LIP_T)]).close()
                   .extrude(-(y1 - y0)).translate((0, y0, 0)))
            post = box(min(xi, xo), max(xi, xo), y0, y1, z0 - 0.01, lip_z + HOOK_LIP + HOOK_LIP_T)
            h = h.union(post).union(lip)
    # 핀헤더 쪽 표시: 덱 윗면 +x 쪽에 화살표 홈
    tri = (cq.Workplane("XY").polyline([(8, -2.5), (13, 0), (8, 2.5)]).close()
           .extrude(0.6).translate((0, 0, z0 - 0.6)))
    h = h.cut(tri)
    return h


def back_plate(slot_l=None, slot_t=None):
    """z = 0 이 몸 쪽(바닥에 놓고 출력). 보드 왼쪽 아래 모서리가 (0, 0), 보드 뒷면 z = BP_T + BP_STANDOFF_H."""
    slot_l = STRAP_SLOT_L if slot_l is None else slot_l
    slot_t = STRAP_SLOT_T if slot_t is None else slot_t
    side = STRAP_GAP + slot_t + STRAP_BAR
    x0, x1 = -side, EXB_W + side
    y0, y1 = -BP_CLR - STOP_T - TIE_STRIP, EXB_H + BP_CLR + STOP_T
    yc = EXB_H / 2
    y0, y1 = min(y0, yc - slot_l / 2 - 3), max(y1, yc + slot_l / 2 + 3)
    p = box(x0, x1, y0, y1, 0, BP_T).edges("|Z").fillet(4.0)
    # 스트랩 슬롯 (띠가 판 뒤, 머리 쪽을 지나고 양 끝 슬롯으로 나온다)
    for xs in (-STRAP_GAP - slot_t, EXB_W + STRAP_GAP):
        p = p.cut(box(xs, xs + slot_t, yc - slot_l / 2, yc + slot_l / 2, -1, BP_T + 1))
    # 케이블타이 구멍 2쌍
    ty = -BP_CLR - STOP_T - TIE_STRIP / 2
    for tx in TIE_X:
        for dx in (-TIE_PITCH / 2, TIE_PITCH / 2):
            p = p.cut(box(tx + dx - TIE_SLOT_W / 2, tx + dx + TIE_SLOT_W / 2, ty - TIE_SLOT_L / 2, ty + TIE_SLOT_L / 2, -1, BP_T + 1))
    zb = BP_T + BP_STANDOFF_H                     # 보드 뒷면
    # 받침 기둥 4개 (꽉 찬 원기둥. 보드를 얹고 구멍 자리에 달군 M3 나사로 구멍을 낸 뒤 M3×10을 박는다)
    for hx, hy in EXB_HOLES:
        p = p.union(cyl_along((hx, hy, BP_T - 0.01), (0, 0, 1), BP_STANDOFF_D / 2, BP_STANDOFF_H + 0.01))
    # 멈춤턱: 위·아래·왼쪽 변. 오른쪽은 DC 잭·USB 단자가 튀어나와서 비운다
    zt = zb + EXB_PCB_T + STOP_UP
    for cx in (22.0, 45.0):
        p = p.union(box(cx - STOP_L / 2, cx + STOP_L / 2, EXB_H + BP_CLR, EXB_H + BP_CLR + STOP_T, BP_T - 0.01, zt))
        p = p.union(box(cx - STOP_L / 2, cx + STOP_L / 2, -BP_CLR - STOP_T, -BP_CLR, BP_T - 0.01, zt))
    for cy in (28.0, 36.0):
        p = p.union(box(-BP_CLR - STOP_T, -BP_CLR, cy - STOP_L / 2, cy + STOP_L / 2, BP_T - 0.01, zt))
    return p


def waist_box():
    """허리 상자: 뒤판과 같은 구조 + 벨트·밴드 슬롯 + 보드 둘레 테두리(오른쪽은 단자 때문에 연다)."""
    p = back_plate(BELT_SLOT_L, BELT_SLOT_T)
    zt = BP_T + BP_STANDOFF_H + EXB_PCB_T + WB_RIM_H
    t, c = 1.6, BP_CLR + STOP_T          # 테두리 두께, 보드에서 떨어진 거리 (멈춤턱 바깥)
    rim = (box(-c - t, EXB_W + 1.0, -c - t, EXB_H + c + t, BP_T - 0.01, zt)
           .cut(box(-c, EXB_W + 2.0, -c, EXB_H + c, 0, zt + 1)))
    return p.union(rim)


def exp_board_ref():
    """확인용 확장보드: 기판 + 뒷면 핀 끝이 차지하는 공간 (기둥 자리는 뺀다)."""
    zb = BP_T + BP_STANDOFF_H
    board = box(0, EXB_W, 0, EXB_H, zb, zb + EXB_PCB_T)
    under = box(0, EXB_W, 0, EXB_H, zb - EXB_UNDER, zb)
    for hx, hy in EXB_HOLES:
        under = under.cut(cyl_along((hx, hy, zb - EXB_UNDER - 1), (0, 0, 1), BP_STANDOFF_D / 2 + 1.0, EXB_UNDER + 2))
    return board, under


def vib_module_ref():
    """확인용 진동 모듈 (모터 면이 아래). 벽 끝보다 1 mm 튀어나온다."""
    zb = -1.0 + MOTOR_H                 # 기판 윗면(모터 쪽) 높이
    board = box(-MOD_W / 2, MOD_W / 2, -MOD_L / 2, MOD_L / 2, zb, zb + PCB_T)
    motor = cyl_along((MOTOR_X, 0, zb), (0, 0, -1), MOTOR_D / 2, MOTOR_H)
    conn = box(MOD_W / 2 - 1.0, MOD_W / 2 + 16.0, -3.8, 3.8, zb - (MOD_HEADER_TOP - PCB_T), zb)   # 납땜한 전선 (모터 쪽으로 누움)
    foam = box(-MOD_W / 2 + 1, MOD_W / 2 - 4, -MOD_L / 2 + 1, MOD_L / 2 - 1, zb + PCB_T, zb + PCB_T + FOAM_T)
    return board.union(motor).union(conn), foam


# ═══════════════ 참고 부품 배치 ═══════════════
def ref_shape(name):
    return cq.importers.importStep(str(OUT.parent / "reference" / name)).val()


def place(shape, chip, n):
    """참고 모델(칩 윗면 중심이 원점, +Z가 보는 방향)을 chip 위치·n 방향으로 옮긴다."""
    xdir = cq.Vector(-n[1], n[0], 0)   # 기판 가로 방향. 이렇게 잡으면 참고 모델의 +Y(기판 윗변)가 위(+z)로 간다
    pl = cq.Plane(origin=cq.Vector(*chip), xDir=xdir, normal=cq.Vector(*n))
    return shape.moved(cq.Location(pl))


def cone(length):
    r = length * math.tan(math.radians(13.5))
    return cq.Solid.makeCone(0.01, r, length)


def gy521_placed():
    s = ref_shape("gy521_mpu6050_ref.step")
    # 참고 모델: 21.2(x) × 16.4(y), 칩 윗면 z = 0, 기판 아래 z = -(0.9 + 1.6)
    # 바 좌표: 참고 x → 앞(+y), 참고 y → 왼쪽(-x), 참고 z → 위
    gy_cy = (PLATE_Y0 + PLATE_Y1) / 2
    z_bottom = BAR_H + PLATE_T + GY_STANDOFF_H
    pl = cq.Plane(origin=cq.Vector(0, gy_cy, z_bottom + 0.9 + PCB_T), xDir=cq.Vector(0, 1, 0),
                  normal=cq.Vector(0, 0, 1))
    return s.moved(cq.Location(pl))


def assembly(phi):
    parts = {"sensor_bar": sensor_bar().val(),
             "holder_L": angle_holder(phi, -1).val(),
             "holder_R": angle_holder(phi, +1).val()}
    vl = ref_shape("vl53l1x_module_ref.step")
    refs, cones = {}, {}
    for side, nm in ((-1, "L"), (0, "C"), (1, "R")):
        _, _, chip, n, _ = sensor_anchor(phi, side)
        refs["vl53l1x_" + nm] = place(vl, chip, n)
        cones["fov_" + nm] = place(cone(60), chip, n)
    refs["gy521"] = gy521_placed()
    return parts, refs, cones


# ═══════════════ 내보내기 ═══════════════
def export_print_stl(wp, name, rot=None):
    s = wp.val()
    if rot is not None:
        s = s.rotate(cq.Vector(0, 0, 0), cq.Vector(*rot[0]), rot[1])
    bb = s.BoundingBox()
    s = s.translate(cq.Vector(-bb.center.x, -bb.center.y, -bb.zmin))
    cq.exporters.export(cq.Workplane().add(s), str(OUT / f"{name}.stl"), tolerance=0.02, angularTolerance=0.1)


def main():
    bar = sensor_bar()
    cq.exporters.export(bar, str(OUT / "sensor_bar_v1.step"))
    export_print_stl(bar, "sensor_bar_v1")                       # 아래 끝을 바닥에
    export_print_stl(gopro_test(), "gopro_test_v1")              # 바와 같은 방향
    for phi in ANGLES:
        for side, nm in ((-1, "L"), (1, "R")):
            h = angle_holder(phi, side)
            cq.exporters.export(h, str(OUT / f"angle_holder_{nm}{phi:02d}_v1.step"))
            export_print_stl(h, f"angle_holder_{nm}{phi:02d}_v1", rot=((1, 0, 0), 90))   # 뒷면을 바닥에
    v = vib_holder()
    cq.exporters.export(v, str(OUT / "vib_holder_v1.step"))
    export_print_stl(v, "vib_holder_v1")                          # 벽 끝을 바닥에
    b = back_plate()
    cq.exporters.export(b, str(OUT / "back_plate_v1.step"))
    export_print_stl(b, "back_plate_v1")                          # 머리 쪽을 바닥에
    w = waist_box()
    cq.exporters.export(w, str(OUT / "waist_box_v1.step"))
    export_print_stl(w, "waist_box_v1")                           # 몸 쪽을 바닥에
    for phi in (0, 25):
        parts, refs, cones = assembly(phi)
        asm = cq.Assembly(name=f"assembly_{phi:02d}")
        for k, s in {**parts, **refs, **cones}.items():
            asm.add(s, name=k)
        asm.save(str(OUT / f"assembly_check_{phi:02d}.step"))
    print("done")


if __name__ == "__main__":
    main()
