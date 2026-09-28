# 이야기 — 구현 명세

「등가의 장부」의 스토리를 **고정 줄거리가 아니라 초기 조건 + 규칙 + 종료 조건**으로
적은 문서. 막(幕)이 없다. 3막 구조를 코드에 넣지 말 것.

선행 문서: [WORLD.md](WORLD.md) 세계 데이터 · [SIMULATION.md](SIMULATION.md) 시뮬레이션 ·
[REPUTATION.md](REPUTATION.md) 카르마와 세력.

---

## 0. 이야기를 코드로 옮기는 방식

| 보통의 RPG | 이 프로젝트 |
|---|---|
| 퀘스트 플래그 | 없음. 월드 상태의 임계값 |
| 막 전환 | `Phase` 를 집계값에서 매 게임일 파생 |
| 결말 분기 선택지 | 결말 조건이 먼저 충족된 것이 결말 |
| 컷신으로 정보 공개 | 플레이어가 보유한 `Fact` 집합에서 파생 |
| 보스전 | **없다.** 셈꾼은 전투 대상이 아니다 |

이야기를 저장하지 않는다. 상태에서 매번 계산한다. REPUTATION.md 0절과 같은 원칙이다.

---

## 1. 전제

죽은 것을 되돌릴 수 있다. 값을 치르면 된다.
값은 **돈이 아니고**, 무엇을 치를지는 **치르는 쪽이 고르지 못한다.**

거래를 받는 쪽을 사람들은 **셈꾼** 이라 부른다. 아무도 본 적이 없다.

---

## 2. 셈꾼 — 미지의 존재

구현 제약으로 읽을 것. 어기면 장르가 무너진다.

| 규칙 | 코드에서의 의미 |
|---|---|
| 인격이 없다 | 대사·협상·분노 없음. `Agent` 가 아니다 |
| 부르면 응답한다 | `GOAL_MAKE_DEAL` 이 성립하면 **무조건** 거래된다. 실패 분기 없음 |
| 대가의 대상을 고르게 하지 않는다 | WORLD.md 6절 가중 랜덤. 의도 개입 경로를 만들지 말 것 |
| 설명하지 않는다 | 로그·UI·대사 어디에도 셈꾼의 의도를 쓰지 말 것 |
| 적대하지 않는다 | 적대 세력 목록에 넣지 말 것. 그래서 더 나쁘다 |
| 죽일 수 없다 | 체력·히트박스·전투 상태를 주지 말 것 |

연출 규칙: 셈꾼이 개입하는 프레임에는 **HUD·음악·후처리 효과를 전부 끈다**
(WORLD.md 8절). 유일한 표식이 "아무것도 없음" 이어야 한다.

```cpp
// 거래 성립 구간에서만 참. 렌더·오디오가 이 값을 본다
bool g_Reckoning = false;
```

---

## 3. 플레이어

### 플레이어는 장부의 한 항목이다

시작 카르마가 `-15` 인 이유(REPUTATION.md 8절). 플레이어 앞으로 **이미 미납 항목이
하나 있다.** 플레이어는 그것을 기억하지 못한다.

```
ledger id=0 debtor=0 gained=? deficit=memory_name target=0 day=-?? hidden=true settled=false
```

- 결손 종류: `memory_name` — **잃은 이름은 플레이어 자신의 것**
- 무엇을 얻었는지(`gained`)는 **끝까지 공개하지 않는다**. 장부를 회수해도 먹칠(`hidden`)이다

### 이게 시스템으로 강제되는 방식

새 machinery 가 필요 없다. `memory_name` 결손의 기존 규칙이 그대로 작동한다.

- 플레이어의 이름을 담은 `Fact` 는 **전파되지 않는다** (SIMULATION.md 8절)
- 따라서 어떤 NPC도 플레이어를 이름으로 부르지 못한다
- 따라서 HUD에 플레이어 이름 칸이 없다
- 따라서 캐릭터 생성에서 이름을 묻지 않는다

> 튜토리얼 촌장의 마지막 대사 `"…자네, 이름이 뭐였지?"` 는 이 설정의 결과다.
> 이미 코드에 들어 있다. 연출이 아니라 **시뮬레이션이 내는 값**으로 만들 것.

### 플레이어에게 주지 않는 것

- 셈꾼과 대화하는 선택지
- 자기 결손을 고르는 기능
- 결말을 고르는 선택지

---

## 4. 씨앗 — 시작 시 이미 존재하는 것

`Data/world_seed.txt` 에 authoring. **플레이 전에 이미 벌어진 일**이다.

| id | 거래자 | 얻은 것 | 결손 | 대상 | 경과일 | 먹칠 |
|---|---|---|---|---|---|---|
| 0 | 플레이어 | `?` | `memory_name` | 플레이어 | `?` | O |
| 1 | 어부 | 아들의 생환 | `sense` | 어부 | -120 | X |
| 2 | 나무꾼 | 겨울을 넘김 | `skill` | 나무꾼 | -96 | X |
| 3 | 우물가 아이의 어머니 | 아이의 생환 | `shadow` | 아이 | -88 | O |
| 4 | 촌장 | 마을의 역병 소멸 | `memory_person` | **마을 전체** | -88 | O |

4번이 이야기의 뿌리다. 마을 전원이 **같은 날 같은 사람을 잊었다.** 그게 누구인지
아무도 모르고, 코드에도 그 사람의 `Agent` 가 남아 있지 않다 —
`m_Taken` 처럼 **지워진 흔적만** 남긴다.

```cpp
// 관계 그래프에 끊어진 간선의 잔해만 남는다. 상대 id 는 없다
struct SeveredBond { AgentId a; int day; int kind; };
```

1~3번은 튜토리얼에서 이미 수집하는 세 건과 같은 것이다. 새로 만들지 말 것.

---

## 5. 국면 (Phase)

게임일마다 집계값에서 파생. 저장하지 않는다.

```cpp
enum { PH_QUIET, PH_NOTICE, PH_CASCADE, PH_RECKONING };

int WorldPhase(const SimWorld& w)
{
	int unsettled = w.UnsettledCount();       // 미납 건수
	int cascade   = w.MaxCascadeDepth();      // 결손이 부른 결손의 최대 깊이
	int dead      = w.DeathsSinceStart();

	if (unsettled >= 12 || cascade >= 4 || dead >= 5) return PH_RECKONING;
	if (unsettled >= 8  || cascade >= 3 || dead >= 3) return PH_CASCADE;
	if (unsettled >= 6  || cascade >= 2)              return PH_NOTICE;

	return PH_QUIET;
}
```

| 국면 | 세계가 달라지는 점 |
|---|---|
| `PH_QUIET` | 기본. 일과가 돈다 |
| `PH_NOTICE` | 소문 전파 속도 1.4배, `suspicion` 전반 상승, 교회 순찰 시작 |
| `PH_CASCADE` | 거래 시도 빈도 1.8배, 야간 통행 금지, 세력 관계 감쇠 가속 |
| `PH_RECKONING` | 신규 거래 성립 시 `g_Reckoning` 연출 상시화, NPC 이주·도주 목표 활성 |

**국면은 내려갈 수도 있다.** 플레이어가 대납으로 미납을 줄이면 `PH_QUIET` 로 돌아온다.
한 방향으로만 가는 진행도를 만들지 말 것.

---

## 6. 계시 — 플레이어가 알아가는 것

퀘스트 단계가 아니라 **플레이어가 보유한 `Fact` 집합에서 파생**한다.

```cpp
enum {
	INS_DEFICIT_EXISTS,     // 누군가 무언가를 잃었다
	INS_DEFICIT_PAIRED,     // 잃음은 얻음과 짝이다
	INS_TARGET_NOT_CHOSEN,  // 대가의 대상은 거래자가 고르지 못한다
	INS_VILLAGE_ENTRY,      // 마을 전체가 한 건의 대가였다
	INS_SELF_ENTRY,         // 나도 장부에 있다
	INS_COUNT
};
```

| 통찰 | 성립 조건 (전부 `Fact` 조회로 판정) |
|---|---|
| `DEFICIT_EXISTS` | 결손 사실 2건 보유 |
| `DEFICIT_PAIRED` | 같은 `LedgerEntry.id` 의 얻음·잃음 사실을 모두 보유 |
| `TARGET_NOT_CHOSEN` | 거래자 ≠ 결손대상 인 항목 2건 보유 |
| `VILLAGE_ENTRY` | 같은 날짜의 `SeveredBond` 를 3인 이상에게서 확인 |
| `SELF_ENTRY` | 자기 이름을 말하려 시도 → 실패 + 장부 0번 열람 |

**UI에 진행도를 그리지 말 것.** 통찰은 대사 가능 범위와 NPC 반응만 바꾼다.
플레이어가 자기가 어디쯤 왔는지 모르는 게 정상이다.

---

## 7. 결말

매 게임일 판정. **먼저 충족된 것이 결말이다.** 우선순위 순서가 곧 판정 순서다.

| id | 조건 | 무엇으로 끝나는가 |
|---|---|---|
| `END_SETTLED` | 장부 0번 `settled=true` | 누군가 대신 치렀다. **그 대상은 플레이어가 고르지 못했다** |
| `END_SUCCESSION` | `INS_SELF_ENTRY` 보유 + 플레이어 발기 거래 3건 이상 | 플레이어가 셈꾼의 자리로 간다 |
| `END_COLLAPSE` | 마을 생존자 ≤ 6 | 마을이 끝난다. 플레이어 생존 여부와 무관 |
| `END_DEPARTURE` | 플레이어가 마을 경계 밖 60타일에서 3게임일 체류 | 방관. 뒤에서 세계는 계속 돈다 |
| `END_IGNORANCE` | 게임일 120 경과, 위 어느 것도 아님 | 끝까지 모른 채 끝난다 |

`END_IGNORANCE` 를 실패로 취급하지 말 것. 점수·평가 화면을 띄우지 않는다.
모든 결말은 **장부의 마지막 페이지**로만 보여 준다 — 형식이 동일해야 한다.

---

## 8. 톤

- 유머는 인간 쪽에만. 행상인의 환산표, 길드의 규정, 서류 — 관료제가 웃음을 담당한다
- 셈꾼 쪽에는 유머가 한 줄도 없다
- 슬픔을 설명하지 않는다. 어부는 호수를 못 볼 뿐이고, 그걸 불평하지 않는다
- 공포는 규모가 아니라 **거절할 수 없음**에서 온다

---

## 9. 데이터 파일

`world_seed.txt` 에 다음 레코드를 추가한다 (SIMULATION.md 9절 형식 그대로).

```
ledger id=0 debtor=0 gained=unknown deficit=memory_name target=0 day=-999 hidden=true
ledger id=4 debtor=1 gained=plague_end deficit=memory_person target=-1 day=-88 hidden=true
severed agent=1 day=-88 kind=family
severed agent=2 day=-88 kind=friend
severed agent=7 day=-88 kind=family

phase quiet=0 notice=6,2 cascade=8,3,3 reckoning=12,4,5
ending collapse_survivors=6 departure_tiles=60 departure_days=3 ignorance_day=120
```

`target=-1` 은 **대상이 마을 전체**라는 뜻이다. 특수 대상 id 를 하나 예약한다.

---

## 10. 구현 순서

| 단계 | 내용 | 검증 |
|---|---|---|
| S1 | `LedgerEntry` 씨앗 5건 로드, 장부 UI(Tab)에 표시 | 먹칠 항목이 `?` 로 보인다 |
| S2 | `memory_name` 결손이 `Fact` 전파를 막는 규칙 | 어떤 NPC도 플레이어를 이름으로 부르지 않는다 |
| S3 | `SeveredBond` 잔해 + `INS_VILLAGE_ENTRY` 판정 | 3인 확인 시 촌장 대사 분기 변경 |
| S4 | `WorldPhase` 파생 + 국면별 파라미터 적용 | 미납 늘렸다 줄이면 국면이 오르내린다 |
| S5 | 결말 5종 판정 + 장부 마지막 페이지 | 5종 모두 도달 가능(디버그 강제 포함) |
| S6 | `g_Reckoning` 연출 (HUD·음악·후처리 소거) | 거래 성립 프레임에만 참 |

---

## 11. 하지 말 것

- 퀘스트 플래그, 막 번호, 진행도 바를 만들지 말 것
- 셈꾼에게 대사·체력·전투를 주지 말 것
- 플레이어가 결손 대상이나 결말을 고르게 하지 말 것
- 장부 0번의 `gained` 를 공개하지 말 것 — 코드에도 값을 넣지 않는다
- 결말에 점수나 등급을 매기지 말 것
