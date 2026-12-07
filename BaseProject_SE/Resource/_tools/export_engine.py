# 엔진용 모델 묶음 만들기 — glb 를 SimpleGame 이 바로 올릴 수 있는 정점 배열로 굳힌다.
# Blender 없이 표준 라이브러리만 쓴다. 실행: python export_engine.py  [출력 경로]
#
# 출력 (리틀 엔디언):
#   "GSMP" u32 버전 u32 모델 수
#   모델마다: name[32] u32 정점 수, f32 bounds[6] (최소 xyz, 최대 xyz), 정점[정점 수] (24바이트)
#   정점 = f32 위치 xyz | s8 법선 xyz, 0 | u8 색 rgb (sRGB), 발광×32 | u8 바람 가중×255, 틴트 슬롯, 0, 0
#
# 좌표: 엔진 월드 타일 단위 (1타일 = 2m = Housing/Nature 격자), +z 위.
#   glTF (x, y 위, z 앞) → 엔진 (x, z, y).   Blender (x, y, z 위) → 엔진 (x, -y, z)
#   두 경우 모두 앞(glTF +Z, Blender -Y)이 엔진 +y — 쿼터뷰 화면의 왼쪽 아래, 문이 있는 쪽이다.
import json, math, os, struct, sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
RES = os.path.dirname(TOOLS)
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RES, "..", "SimpleGame", "Models", "models.gpk")
VERSION = 2
TILE_M = 2.0

# 엔진에서 색만 바꿔 쓰는 재질 — 사람·짐승 단계에서 쓴다. 정적 모델은 0
TINT_SLOTS = {"M_skin": 1, "M_hair": 2, "M_cloth_main": 3, "M_cloth_trim": 4, "M_cloth_accent": 5,
              "M_fur_main": 6, "M_fur_second": 7, "M_fur_mark": 8, "M_eye": 9,
              # 물고기 — 같은 열 칸을 나눠 쓴다 (몸·배·무늬·눈은 털 칸, 지느러미·포인트는 옷 칸)
              "M_fish_main": 6, "M_fish_belly": 7, "M_fish_mark": 8, "M_fish_eye": 9, "M_fish_fin": 4,
              "M_fish_accent": 5}

# ---------------------------------------------------------------- glb 읽기

_cache = {}


def load_glb(rel):
    if rel in _cache:
        return _cache[rel]

    data = open(os.path.join(RES, rel), "rb").read()
    magic, ver, length = struct.unpack_from("<III", data, 0)
    assert magic == 0x46546C67, rel
    off, js, bin_ = 12, None, b""
    while off < length:
        clen, ctype = struct.unpack_from("<II", data, off)
        body = data[off + 8: off + 8 + clen]
        if ctype == 0x4E4F534A:
            js = json.loads(body)
        elif ctype == 0x004E4942:
            bin_ = body
        off += 8 + clen

    _cache[rel] = (js, bin_)
    return js, bin_


COMP = {5120: ("b", 1), 5121: ("B", 1), 5122: ("h", 2), 5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}
NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def accessor(js, bin_, idx):
    a = js["accessors"][idx]
    bv = js["bufferViews"][a["bufferView"]]
    fmt, size = COMP[a["componentType"]]
    n = NCOMP[a["type"]]
    stride = bv.get("byteStride", size * n)
    base = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    out = []
    for i in range(a["count"]):
        out.append(struct.unpack_from("<" + fmt * n, bin_, base + i * stride))
    return out


def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def node_matrix(n):
    if "matrix" in n:
        m = n["matrix"]
        return [[m[c * 4 + r] for c in range(4)] for r in range(4)]
    t = n.get("translation", [0, 0, 0])
    q = n.get("rotation", [0, 0, 0, 1])
    s = n.get("scale", [1, 1, 1])
    x, y, z, w = q
    r = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
         [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
    return [[r[0][0] * s[0], r[0][1] * s[1], r[0][2] * s[2], t[0]],
            [r[1][0] * s[0], r[1][1] * s[1], r[1][2] * s[2], t[1]],
            [r[2][0] * s[0], r[2][1] * s[1], r[2][2] * s[2], t[2]],
            [0, 0, 0, 1]]


def material_info(js, mi):
    if mi is None:
        return (0.5, 0.5, 0.5), 0.0, 0
    m = js["materials"][mi]
    pbr = m.get("pbrMetallicRoughness", {})
    c = pbr.get("baseColorFactor", [1, 1, 1, 1])
    e = m.get("emissiveFactor", [0, 0, 0])
    strength = m.get("extensions", {}).get("KHR_materials_emissive_strength", {}).get("emissiveStrength", 1.0)
    emis = max(e) * strength
    # 발광색이 바탕색과 다르면 발광색 쪽을 쓴다 — 불꽃·문양은 빛나는 색이 곧 보이는 색이다
    col = (c[0], c[1], c[2])
    if emis > 0 and max(e) > 0:
        col = (e[0] / max(e), e[1] / max(e), e[2] / max(e))
        col = tuple(v * max(c[0], c[1], c[2], 0.2) for v in col)
    return col, emis, TINT_SLOTS.get(m.get("name", ""), 0)


def glb_triangles(rel):
    """glb 한 개 → 삼각형 목록 [(정점3개, 색, 발광, 슬롯)] — 정점은 glTF 공간 (위치, 법선)"""
    js, bin_ = load_glb(rel)
    tris = []
    scene = js["scenes"][js.get("scene", 0)]
    ident = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]

    def walk(ni, parent):
        n = js["nodes"][ni]
        m = mat_mul(parent, node_matrix(n))
        if "mesh" in n:
            # 스킨이 걸린 메시는 노드 변환을 무시한다 (glTF 규약) — 바인드 포즈 그대로
            mm = ident if "skin" in n else m
            for pr in js["meshes"][n["mesh"]]["primitives"]:
                if pr.get("mode", 4) != 4:
                    continue
                pos = accessor(js, bin_, pr["attributes"]["POSITION"])
                nor = accessor(js, bin_, pr["attributes"]["NORMAL"]) if "NORMAL" in pr["attributes"] else None
                idx = [i[0] for i in accessor(js, bin_, pr["indices"])] if "indices" in pr else list(range(len(pos)))
                col, emis, slot = material_info(js, pr.get("material"))
                for t in range(0, len(idx) - 2, 3):
                    vs = []
                    for k in idx[t:t + 3]:
                        p = pos[k]
                        q = [sum(mm[r][c] * (p[c] if c < 3 else 1) for c in range(4)) for r in range(3)]
                        if nor:
                            nn = nor[k]
                            w = [sum(mm[r][c] * nn[c] for c in range(3)) for r in range(3)]
                        else:
                            w = [0, 1, 0]
                        vs.append((q, w))
                    tris.append((vs, col, emis, slot))
        for c in n.get("children", []):
            walk(c, m)

    for ni in scene["nodes"]:
        walk(ni, ident)
    return tris


# ---------------------------------------------------------------- 좌표 변환

def gltf_to_blender(p):
    return (p[0], -p[2], p[1])


def blender_to_engine(p):
    return (p[0] / TILE_M, -p[1] / TILE_M, p[2] / TILE_M)


def norm(v):
    l = math.sqrt(v[0] ** 2 + v[1] ** 2 + v[2] ** 2) or 1.0
    return (v[0] / l, v[1] / l, v[2] / l)


def rot_xyz(p, rx, ry, rz):
    x, y, z = p
    if rx:
        c, s = math.cos(rx), math.sin(rx)
        y, z = y * c - z * s, y * s + z * c
    if ry:
        c, s = math.cos(ry), math.sin(ry)
        x, z = x * c + z * s, -x * s + z * c
    if rz:
        c, s = math.cos(rz), math.sin(rz)
        x, y = x * c - y * s, x * s + y * c
    return (x, y, z)


class Model:
    def __init__(self, name):
        self.name = name
        self.tris = []     # [(3 × (pos, nor) Blender 공간, col, emis, slot)]
        self.sway = False  # 바람에 흔들리는가 (나무·풀)
        self.sway_ref = None  # 바람 가중의 기준 높이를 빌려 올 모델 — 나무에 다는 열매는 그 나무

    def add(self, rel, loc=(0, 0, 0), rot=(0, 0, 0), scale=1.0):
        """loc 은 Blender 미터, rot 은 도 (x, y, z). 회전 → 배율 → 이동 순서"""
        rx, ry, rz = (math.radians(a) for a in rot)
        for vs, col, emis, slot in glb_triangles(rel):
            out = []
            for p, n in vs:
                bp = gltf_to_blender(p)
                bn = gltf_to_blender(n)
                q = rot_xyz(bp, rx, ry, rz)
                q = (q[0] * scale + loc[0], q[1] * scale + loc[1], q[2] * scale + loc[2])
                out.append((q, norm(rot_xyz(bn, rx, ry, rz))))
            self.tris.append((out, col, emis, slot))
        return self

    def box(self, center, size, color, emis=0.0):
        """Blender 공간 축 정렬 상자 — 조립에 필요한 막대 같은 것"""
        cx, cy, cz = center
        hx, hy, hz = size[0] / 2, size[1] / 2, size[2] / 2
        faces = [((1, 0, 0), [(hx, -hy, -hz), (hx, hy, -hz), (hx, hy, hz), (hx, -hy, hz)]),
                 ((-1, 0, 0), [(-hx, hy, -hz), (-hx, -hy, -hz), (-hx, -hy, hz), (-hx, hy, hz)]),
                 ((0, 1, 0), [(hx, hy, -hz), (-hx, hy, -hz), (-hx, hy, hz), (hx, hy, hz)]),
                 ((0, -1, 0), [(-hx, -hy, -hz), (hx, -hy, -hz), (hx, -hy, hz), (-hx, -hy, hz)]),
                 ((0, 0, 1), [(-hx, -hy, hz), (hx, -hy, hz), (hx, hy, hz), (-hx, hy, hz)]),
                 ((0, 0, -1), [(-hx, hy, -hz), (hx, hy, -hz), (hx, -hy, -hz), (-hx, -hy, -hz)])]
        for n, q in faces:
            pts = [(cx + a, cy + b, cz + c) for a, b, c in q]
            for t in ((0, 1, 2), (0, 2, 3)):
                self.tris.append(([(pts[i], n) for i in t], color, emis, 0))
        return self

    def recenter(self, cx, cy):
        """바닥 중심을 (cx, cy) 미터로 옮긴다 — 2×2 칸 집을 건물 한가운데에 놓기 위해"""
        self.tris = [([((p[0] - cx, p[1] - cy, p[2]), n) for p, n in vs], c, e, s) for vs, c, e, s in self.tris]
        return self

    def top(self):
        zs = [p[2] for vs, *_ in self.tris for p, n in vs] or [0]
        return max(max(zs), 0.01)

    def vertices(self):
        top = self.sway_ref.top() if self.sway_ref else self.top()
        out = []
        for vs, col, emis, slot in self.tris:
            for p, n in vs:
                e = blender_to_engine(p)
                en = norm((n[0], -n[1], n[2]))
                # 바람 가중 — 높이의 제곱. 밑동은 움직이지 않는다
                w = (max(p[2], 0) / top) ** 2 if self.sway else 0.0
                out.append(e + en + tuple(col) + (emis, w, float(slot)))
        return out


# ---------------------------------------------------------------- 모델 목록

H = "Housing/"
N = "Nature/"
models = []


def single(name, rel, sway=False):
    m = Model(name).add(rel)
    m.sway = sway
    models.append(m)
    return m


for t in ("tree_oak", "tree_birch", "tree_pine", "tree_dead"):
    single(t, N + f"Trees/{t}.glb", sway=True)
for p in ("bush_01", "bush_berry", "fern", "grass_01", "grass_02", "flowers_01", "mushrooms_01", "mushrooms_02",
          "reeds"):
    single(p, N + f"Plants/{p}.glb", sway=True)
for s in ("rock_01", "rock_02", "rock_03", "rock_cluster", "log_01", "stump_01", "branch_01"):
    single(s, N + f"Static/{s}.glb")

housing = json.load(open(os.path.join(RES, "Housing", "housing.json"), encoding="utf-8"))
for group in ("props", "tools"):
    for name, v in housing[group].items():
        single(name, H + v["file"])
for name, v in housing["animated"].items():
    single(name, H + v["file"])   # 닫힌 자세 (바인드 포즈)
single("fence_wood", H + "Modules/fence_wood.glb")

# ----- 농사 (농사에셋_요청.txt) — 파일이 있을 때만 묶는다. 없으면 게임이 대신 그린다
def optional(folder, names=None, sway=False, still=()):
    d = os.path.join(RES, folder)
    if not os.path.isdir(d):
        return
    for f in sorted(os.listdir(d)):
        stem, ext = os.path.splitext(f)
        if ext.lower() != ".glb" or (names and stem not in names):
            continue
        if any(m.name == stem for m in models):
            continue
        single(stem, folder + "/" + f, sway=sway and stem not in still)


optional("Nature/Crops", sway=True)
optional("Nature/Trees", sway=True)	# 과일나무·계절판 나무 (기본 넷은 위에서 이미 넣었다)
optional("Housing/Items")
# 추가 기능 (추가기능에셋_요청.txt — Housing/extras.json) — 목록(json)에 없는 새 파일도 폴더째 묶는다
optional("Housing/Props")
optional("Nature/Static")
optional("Nature/Plants", sway=True, still=("snow_patch", "crop_frozen"))

# 열매는 나무와 같은 높이 기준으로 흔들려야 가지에 붙어 움직인다
for t in ("tree_apple", "tree_pear"):
    tree = next((m for m in models if m.name == t), None)
    fruit = next((m for m in models if m.name == t + "_fruit"), None)
    if tree and fruit:
        fruit.sway_ref = tree

# ----- 물고기 그림자 (낚시) — 수면 아래에 반투명으로 깐다. 크기 1~5
# 원본은 보기 좋게 옆으로 늘어놓은 자리(translation)에 있어 바닥 중심으로 되돌린다
for i in range(1, 6):
    m = single(f"fish_shadow_{i}", f"Creatures/Fish/shadows/shadow_{i}.glb")
    ps = [p for vs, *_ in m.tris for p, n in vs]
    m.recenter((min(p[0] for p in ps) + max(p[0] for p in ps)) / 2, (min(p[1] for p in ps) + max(p[1] for p in ps)) / 2)

# ----- 집 — 2×2 칸 (4m) = 엔진 2×2 타일. Blender 규약은 housing.py house_layout 과 같다
EDGE = {"S": (0, -1), "N": (0, 1), "W": (-1, 0), "E": (1, 0)}
SIDE_ROT = {"S": 0, "N": 180, "W": 270, "E": 90}


def house_exact(name, walls, roof="thatch", pillar="pillar_wood", floor="floor_wood", extras=()):
    # 바닥은 지붕에 가려 보이지 않으므로 넣지 않는다 (floor 인자는 남겨 둔다 — 실내를 열게 되면 쓴다)
    m = Model(name)
    for side, mods in walls.items():
        for k, mod in enumerate(mods):
            if side in ("S", "N"):
                cx, cy = k, (0 if side == "S" else 1)
            else:
                cx, cy = (0 if side == "W" else 1), k
            ex, ey = EDGE[side]
            loc = (cx * 2 + ex, cy * 2 + ey, 0)
            m.add(H + f"Modules/{mod}.glb", loc, (0, 0, SIDE_ROT[side]))
            if mod == "wall_door":
                m.add(H + "Animated/door_01.glb", loc, (0, 0, SIDE_ROT[side]))
    # 박공 — housing.py 예시와 같은 자리·회전
    for cx, cy, rot, side in ((0, 0, 90, "W"), (0, 1, 270, "W"), (1, 0, 90, "E"), (1, 1, 270, "E")):
        ex, ey = EDGE[side]
        m.add(H + "Modules/gable_half.glb", (cx * 2 + ex, cy * 2 + ey, 0), (0, 0, rot))
    ridge = "roof_ridge" if roof == "thatch" else "roof_ridge_slate"
    for cx in (0, 1):
        m.add(H + f"Modules/roof_{roof}.glb", (cx * 2, 0, 0))
        m.add(H + f"Modules/roof_{roof}.glb", (cx * 2, 2, 0), (0, 0, 180))
        m.add(H + f"Modules/{ridge}.glb", (cx * 2, 0, 0))
    for px, py in ((-.5, -.5), (1.5, -.5), (-.5, 1.5), (1.5, 1.5)):
        m.add(H + f"Modules/{pillar}.glb", (px * 2, py * 2, 0))
    for e in extras:
        if e[0] == "box":
            m.box(*e[1:])
        else:
            rel, loc = e[0], e[1]
            rot = e[2] if len(e) > 2 else (0, 0, 0)
            sc = e[3] if len(e) > 3 else 1.0
            m.add(rel, loc, rot, sc)
    # 2×2 칸의 바닥 중심 (1, 1) 을 원점으로
    m.recenter(1.0, 1.0)
    models.append(m)
    return m


PL = H + "Props/"
# 앞(S) 벽의 오른쪽 칸(cx 1)에 문 — 엔진 문 앞 칸 (bx+1, by+2) 과 맞춘다
house_exact("house_home_a", {"S": ("wall_window", "wall_door"), "N": ("wall_plain", "wall_window"),
                             "W": ("wall_plain", "wall_window"), "E": ("wall_plain", "wall_plain")})
house_exact("house_home_b", {"S": ("wall_plank", "wall_door"), "N": ("wall_plank", "wall_plank"),
                             "W": ("wall_window", "wall_plank"), "E": ("wall_plank", "wall_window")},
            extras=[(H + "Modules/chimney.glb", (3.2, 3.0, 2.6))])
house_exact("house_home_c", {"S": ("wall_window", "wall_door"), "N": ("wall_plain", "wall_plain"),
                             "W": ("wall_plain", "wall_plain"), "E": ("wall_window", "wall_plain")},
            roof="slate", extras=[(H + "Modules/chimney.glb", (0.6, 3.0, 2.6))])
house_exact("house_inn", {"S": ("wall_window", "wall_door"), "N": ("wall_window", "wall_window"),
                          "W": ("wall_window", "wall_plain"), "E": ("wall_plain", "wall_window")},
            roof="slate", extras=[(H + "Modules/chimney.glb", (0.4, 3.1, 2.6)),
                                  (PL + "lantern_hanging.glb", (1.0, -1.35, 2.25)),
                                  ("box", (1.0, -1.2, 2.3), (0.06, 0.4, 0.06), (0.04, 0.022, 0.012))])
house_exact("house_church", {"S": ("wall_stone", "wall_door"), "N": ("wall_stone", "wall_stone"),
                             "W": ("wall_stone", "wall_window"), "E": ("wall_window", "wall_stone")},
            roof="slate", pillar="pillar_stone", floor="floor_stone",
            extras=[(PL + "banner.glb", (0.0, -1.16, 2.35)), (PL + "candle.glb", (3.4, -1.3, 0.0))])
house_exact("house_smithy", {"S": ("wall_plank", "wall_door"), "N": ("wall_stone", "wall_stone"),
                             "W": ("wall_stone", "wall_stone"), "E": ("wall_plank", "wall_plank")},
            pillar="pillar_stone", floor="floor_dirt", extras=[(H + "Modules/chimney.glb", (0.5, 3.0, 2.6))])
house_exact("house_jail", {"S": ("wall_stone", "wall_door"), "N": ("wall_stone", "wall_stone"),
                           "W": ("wall_stone", "wall_stone"), "E": ("wall_stone", "wall_stone")},
            roof="slate", pillar="pillar_stone", floor="floor_stone",
            extras=[(PL + "banner.glb", (0.0, -1.16, 2.35)), (PL + "lantern_hanging.glb", (3.0, -1.35, 2.25))])
house_exact("house_guild", {"S": ("wall_window", "wall_door"), "N": ("wall_window", "wall_plain"),
                            "W": ("wall_window", "wall_window"), "E": ("wall_window", "wall_window")},
            roof="slate", pillar="pillar_stone", floor="floor_stone",
            extras=[(PL + "banner.glb", (0.0, -1.16, 2.35))])
house_exact("house_mill", {"S": ("wall_plank", "wall_door"), "N": ("wall_plank", "wall_plank"),
                           "W": ("wall_plank", "wall_window"), "E": ("wall_plank", "wall_plank")},
            floor="floor_dirt", extras=[(PL + "sack.glb", (4.35, 0.2, 0)), (PL + "sack.glb", (4.4, 0.75, 0), (0, 0, 40))])
house_exact("house_elder", {"S": ("wall_window", "wall_door"), "N": ("wall_window", "wall_window"),
                            "W": ("wall_window", "wall_plain"), "E": ("wall_plain", "wall_window")},
            roof="slate", extras=[(H + "Modules/chimney.glb", (3.4, 3.0, 2.6)), (PL + "banner.glb", (0.0, -1.16, 2.35))])

# ----- 조립 소품
m = Model("lamp_post")
m.add(H + "Modules/pillar_wood.glb")
m.box((0.28, 0, 2.42), (0.62, 0.08, 0.08), (0.04, 0.022, 0.012))
m.add(PL + "lantern_hanging.glb", (0.52, 0, 2.38))
models.append(m)

m = Model("ruin")
m.add(H + "Modules/pillar_stone.glb", (0.55, 0.2, 0), (0, 0, 0), 0.55)
m.add(H + "Modules/pillar_stone.glb", (-0.45, -0.1, 0.18), (78, 0, 30), 0.5)
m.add(N + "Static/rock_02.glb", (-0.3, 0.55, 0), (0, 0, 40), 0.8)
m.add(N + "Static/rock_01.glb", (0.6, -0.55, 0), (0, 0, 10))
models.append(m)

m = Model("gate_level")
m.add(H + "Animated/gate_01.glb")
m.add(H + "Modules/pillar_stone.glb", (-1.15, 0, 0))
m.add(H + "Modules/pillar_stone.glb", (1.15, 0, 0))
models.append(m)

# ---------------------------------------------------------------- 쓰기

def to_srgb(c):
    c = max(0.0, min(1.0, c))
    return c * 12.92 if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055


def pack_vertex(v):
    x, y, z, nx, ny, nz, r, g, b, emis, sway, slot = v
    sn = lambda a: max(-127, min(127, int(round(a * 127))))
    u8 = lambda a: max(0, min(255, int(round(a))))
    return struct.pack("<3f3bx4B4B", x, y, z, sn(nx), sn(ny), sn(nz),
                       u8(to_srgb(r) * 255), u8(to_srgb(g) * 255), u8(to_srgb(b) * 255), u8(emis * 32),
                       u8(sway * 255), u8(slot), 0, 0)


def write(path):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    total = 0
    with open(path, "wb") as f:
        f.write(b"GSMP")
        f.write(struct.pack("<II", VERSION, len(models)))
        for m in models:
            vs = m.vertices()
            xs = [v[0] for v in vs] or [0]
            ys = [v[1] for v in vs] or [0]
            zs = [v[2] for v in vs] or [0]
            nm = m.name.encode("ascii")[:31].ljust(32, b"\0")
            f.write(nm)
            f.write(struct.pack("<I", len(vs)))
            f.write(struct.pack("<6f", min(xs), min(ys), min(zs), max(xs), max(ys), max(zs)))
            for v in vs:
                f.write(pack_vertex(v))
            total += len(vs)
    return total


if __name__ == "__main__":
    n = write(OUT)
    print(f"모델 {len(models)}개, 정점 {n}개 → {os.path.normpath(OUT)}")
    for m in models:
        vs = m.vertices()
        zs = [v[2] for v in vs] or [0]
        print(f"  {m.name:<18} 삼각형 {len(vs) // 3:>5}  높이 {max(zs):.2f}타일")


# ================================================================ 스킨 모델 (사람·짐승)
#
# Models/<이름>.gsk
#   "GSKN" u32 버전 u32 본 수, 본 이름[32] × 본 수
#   u32 클립 수, 클립마다: name[32] u32 프레임 수 f32 fps u32 반복, f32 [프레임][본][12] (3×4 행렬, glTF 공간 미터)
#   u32 파츠 수, 파츠마다: name[32] u32 정점 수, 정점 32바이트 ×정점 수
#     f32 위치 xyz (glTF 미터) | s8 법선 xyz, 0 | u8 sRGB rgb, 발광×32 | u8 본 ×4 | u8 가중 ×4 | u8 틴트 슬롯, 0, 0, 0
#   u32 종 수, 종마다: name[32] f32 배율 u32 파츠 수 name[32]×파츠 수, f32 틴트[10][4] (선형 rgb + 켜짐)
#     — *_parts.json 의 species / examples 를 그대로 옮긴 것. 엔진이 이름으로 고른다
# 엔진은 행렬로 스킨한 뒤 (x, z, y) / 2 로 바꿔 쿼터뷰에 올린다 — 앞(glTF +Z)이 엔진 +y.

SKIN_VERSION = 2


def quat_nlerp(a, b, t):
    d = sum(x * y for x, y in zip(a, b))
    if d < 0:
        b = [-x for x in b]
    q = [x + (y - x) * t for x, y in zip(a, b)]
    l = math.sqrt(sum(x * x for x in q)) or 1.0
    return [x / l for x in q]


def sample(js, bin_, sampler, t):
    times = [v[0] for v in accessor(js, bin_, sampler["input"])]
    vals = accessor(js, bin_, sampler["output"])
    if t <= times[0]:
        return list(vals[0])
    if t >= times[-1]:
        return list(vals[-1])
    for i in range(len(times) - 1):
        if times[i] <= t <= times[i + 1]:
            k = (t - times[i]) / ((times[i + 1] - times[i]) or 1)
            a, b = vals[i], vals[i + 1]
            if len(a) == 4:
                return quat_nlerp(a, b, k)
            return [x + (y - x) * k for x, y in zip(a, b)]
    return list(vals[-1])


def mat_inv_affine(m):
    # 3×3 역행렬 + 이동
    a = [[m[r][c] for c in range(3)] for r in range(3)]
    det = (a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) +
           a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]))
    inv = [[(a[(c + 1) % 3][(r + 1) % 3] * a[(c + 2) % 3][(r + 2) % 3] -
             a[(c + 1) % 3][(r + 2) % 3] * a[(c + 2) % 3][(r + 1) % 3]) / det for c in range(3)] for r in range(3)]
    t = [-sum(inv[r][k] * m[k][3] for k in range(3)) for r in range(3)]
    return [inv[0] + [t[0]], inv[1] + [t[1]], inv[2] + [t[2]], [0, 0, 0, 1]]


def skin_rig(rel):
    js, bin_ = load_glb(rel)
    skin = js["skins"][0]
    joints = skin["joints"]
    names = [js["nodes"][i].get("name", f"bone{i}") for i in joints]
    ibm = accessor(js, bin_, skin["inverseBindMatrices"])
    ibm = [[[m[c * 4 + r] for c in range(4)] for r in range(4)] for m in ibm]

    parent = {}
    for i, n in enumerate(js["nodes"]):
        for c in n.get("children", []):
            parent[c] = i

    clips = []
    for an in js.get("animations", []):
        tmax = 0.0
        chans = {}
        for ch in an["channels"]:
            s = an["samplers"][ch["sampler"]]
            tm = [v[0] for v in accessor(js, bin_, s["input"])]
            tmax = max(tmax, tm[-1])
            chans[(ch["target"]["node"], ch["target"]["path"])] = s
        frames = max(1, int(round(tmax * 30)) + 1)
        mats = []
        for f in range(frames):
            t = f / 30.0
            local = {}
            for ni, n in enumerate(js["nodes"]):
                nn = dict(n)
                for path in ("translation", "rotation", "scale"):
                    s = chans.get((ni, path))
                    if s:
                        nn[path] = sample(js, bin_, s, t)
                nn.pop("matrix", None)
                local[ni] = node_matrix(nn)
            glob_ = {}

            def g(ni):
                if ni in glob_:
                    return glob_[ni]
                m = local[ni] if ni not in parent else mat_mul(g(parent[ni]), local[ni])
                glob_[ni] = m
                return m

            mats.append([mat_mul(g(j), ibm[k]) for k, j in enumerate(joints)])
        clips.append((an["name"], frames, 30.0, mats))
    return names, clips


def skin_part(rel, names):
    """파츠 glb → 정점 (본 번호는 리그의 본 순서로 맞춘다)"""
    js, bin_ = load_glb(rel)
    skin = js["skins"][0]
    pnames = [js["nodes"][i].get("name") for i in skin["joints"]]
    remap = [names.index(n) for n in pnames]
    out = []
    for n in js["nodes"]:
        if "mesh" not in n:
            continue
        for pr in js["meshes"][n["mesh"]]["primitives"]:
            at = pr["attributes"]
            pos = accessor(js, bin_, at["POSITION"])
            nor = accessor(js, bin_, at["NORMAL"])
            jnt = accessor(js, bin_, at["JOINTS_0"])
            wgt = accessor(js, bin_, at["WEIGHTS_0"])
            if js["accessors"][at["WEIGHTS_0"]]["componentType"] != 5126:
                wgt = [tuple(x / 255.0 for x in w) for w in wgt]
            idx = [i[0] for i in accessor(js, bin_, pr["indices"])]
            col, emis, slot = material_info(js, pr.get("material"))
            for k in idx:
                w = wgt[k]
                s = sum(w) or 1.0
                out.append((pos[k], nor[k], col, emis, [remap[j] for j in jnt[k]], [x / s for x in w], slot))
    return out


def pack_skin_vertex(v):
    p, n, col, emis, jn, w, slot = v
    sn = lambda a: max(-127, min(127, int(round(a * 127))))
    u8 = lambda a: max(0, min(255, int(round(a))))
    wb = [u8(x * 255) for x in w]
    wb[0] += 255 - sum(wb)   # 합이 정확히 255 가 되도록
    return struct.pack("<3f3bx4B4B4B4B", p[0], p[1], p[2], sn(n[0]), sn(n[1]), sn(n[2]),
                       u8(to_srgb(col[0]) * 255), u8(to_srgb(col[1]) * 255), u8(to_srgb(col[2]) * 255),
                       u8(emis * 32), *[u8(j) for j in jn], *[max(0, min(255, x)) for x in wb], u8(slot), 0, 0, 0)


PALETTE = json.load(open(os.path.join(RES, "Palette", "palette.json"), encoding="utf-8"))


def hex_linear(name):
    h = PALETTE.get(name, {}).get("hex", "#808080").lstrip("#")
    c = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    return [x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c]


def anim_loops(rel):
    """*_anims.json 의 클립별 loop — 새 클립이 생겨도 따로 적지 않게"""
    p = os.path.join(RES, rel)
    if not os.path.exists(p):
        return {}
    d = json.load(open(p, encoding="utf-8"))
    return {k: bool(v.get("loop", True)) for k, v in d.get("clips", {}).items()}


def write_skin(path, rig_rel, parts, species=(), loops=None):
    """parts: [(이름, glb 상대 경로)], species: [(이름, 배율, [파츠 이름], {슬롯 이름: 팔레트 이름})]"""
    names, clips = skin_rig(rig_rel)
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    nv = 0
    with open(path, "wb") as f:
        f.write(b"GSKN")
        f.write(struct.pack("<II", SKIN_VERSION, len(names)))
        for n in names:
            f.write(n.encode("ascii")[:31].ljust(32, b"\0"))
        f.write(struct.pack("<I", len(clips)))
        for cname, frames, fps, mats in clips:
            f.write(cname.encode("ascii")[:31].ljust(32, b"\0"))
            if loops and cname in loops:
                loop = 1 if loops[cname] else 0
            else:
                loop = 0 if cname in ("pose_base", "attack", "jump", "turn_L90", "turn_R90", "turn_180", "death", "bite") else 1
            f.write(struct.pack("<IfI", frames, fps, loop))
            for fm in mats:
                for m in fm:
                    f.write(struct.pack("<12f", *(m[r][c] for r in range(3) for c in range(4))))
        f.write(struct.pack("<I", len(parts)))
        for pname, rel in parts:
            vs = skin_part(rel, names)
            f.write(pname.encode("ascii")[:31].ljust(32, b"\0"))
            f.write(struct.pack("<I", len(vs)))
            for v in vs:
                f.write(pack_skin_vertex(v))
            nv += len(vs)
        f.write(struct.pack("<I", len(species)))
        slots = {k[2:]: v for k, v in TINT_SLOTS.items()}
        for sname, scale, plist, tints in species:
            f.write(sname.encode("ascii")[:31].ljust(32, b"\0"))
            f.write(struct.pack("<fI", scale, len(plist)))
            for p in plist:
                f.write(p.encode("ascii")[:31].ljust(32, b"\0"))
            tt = [[0.0, 0.0, 0.0, 0.0] for _ in range(10)]
            for slot, pal in tints.items():
                if slot in slots and pal:
                    rgb = list(pal) if isinstance(pal, (list, tuple)) else hex_linear(pal)
                    tt[slots[slot]] = rgb + [1.0]
            for t in tt:
                f.write(struct.pack("<4f", *t))
    print(f"스킨 {os.path.basename(path)}: 본 {len(names)}, 클립 {[c[0] for c in clips]}, 파츠 {len(parts)}, 정점 {nv}")


def creature(family):
    d = json.load(open(os.path.join(RES, "Creatures", family.capitalize(), f"{family}_parts.json"), encoding="utf-8"))
    parts = [(it["name"], f"Creatures/{family.capitalize()}/" + it["file"]) for items in d["slots"].values() for it in items]
    species = [(k, v.get("scale", 1.0), v["parts"], v.get("tints", {})) for k, v in d["species"].items()]
    return parts, species


def fish_sets():
    """물고기 — 헤엄 방식(anim_style)마다 리그가 달라 파일을 나눈다. 종 이름 = fish_data.json 의 key"""
    d = json.load(open(os.path.join(RES, "Creatures", "Fish", "fish_data.json"), encoding="utf-8"))
    out = {}
    for f in d["fish"]:
        parts, species = out.setdefault(f["anim_style"], ([], []))
        pname = os.path.splitext(os.path.basename(f["mesh"]))[0]
        if all(p[0] != pname for p in parts):
            parts.append((pname, "Creatures/Fish/" + f["mesh"]))
        # 종별 색은 완성본(examples)의 재질 색을 그대로 쓴다 — 물고기 색은 palette.json 에 없다
        ejs, _ = load_glb("Creatures/Fish/" + f["example"])
        tints = {}
        for m in ejs.get("materials", []):
            nm = m.get("name", "")
            if nm.startswith("M_fish_") and nm in TINT_SLOTS:
                tints[nm[2:]] = list(m.get("pbrMetallicRoughness", {}).get("baseColorFactor", [0.5, 0.5, 0.5, 1])[:3])
        species.append((f["key"], 1.0, [pname], tints))
    return out


def human_parts():
    d = json.load(open(os.path.join(RES, "Characters", "Humanoid", "humanoid_parts.json"), encoding="utf-8"))
    out = []
    for slot, items in d["slots"].items():
        for it in items:
            out.append((it["name"], "Characters/Humanoid/" + it["file"]))
    return out


if __name__ == "__main__":
    mdir = os.path.dirname(os.path.abspath(OUT))
    write_skin(os.path.join(mdir, "humanoid.gsk"), "Characters/Humanoid/humanoid_rig.glb", human_parts(),
               loops=anim_loops("Characters/Humanoid/humanoid_anims.json"))
    for fam in ("canine", "cervid", "feline"):
        p, sp = creature(fam)
        write_skin(os.path.join(mdir, f"{fam}.gsk"), f"Creatures/{fam.capitalize()}/{fam}_rig.glb", p, sp,
                   loops=anim_loops(f"Creatures/{fam.capitalize()}/{fam}_anims.json"))
    for style, (p, sp) in fish_sets().items():
        write_skin(os.path.join(mdir, f"fish_{style}.gsk"), f"Creatures/Fish/fish_rig_{style}.glb", p, sp,
                   loops=anim_loops("Creatures/Fish/fish_anims.json"))
