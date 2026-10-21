# 오픈월드 시뮬레이션 설계

**목표**: 정해진 줄거리 없이, 월드 시간에 따라 NPC들이 스스로 판단해 행동하고,
플레이어의 개입이 결과를 바꿀 수도 바꾸지 않을 수도 있는 상태.

세계관 데이터는 [WORLD.md](WORLD.md), 코드 규약은 [../CLAUDE.md](../CLAUDE.md).

---

## 0. 설계 원칙

1. **스크립트를 두지 않는다.** "3막에서 왕이 죽는다" 같은 예약된 사건이 없다.
   모든 사건은 에이전트의 판단과 월드 상태에서 나온다.
2. **작가는 초기 조건만 쓴다.** 누가 무엇을 원하고 누구와 이어져 있는지까지만 정한다.
3. **플레이어는 특권이 없다.** 플레이어의 행동도 다른 에이전트와 같은 입력으로 들어간다.
   플레이어가 아무것도 안 해도 월드는 굴러간다.
4. **결과는 기록된다.** 사건 로그가 곧 스토리다. 따로 스토리를 쓰지 않는다.
5. **재현 가능해야 한다.** 같은 시드 + 같은 입력 = 같은 결과. 안 그러면 디버깅이 불가능하다.

---

## 1. 파일 구성

```
Sim/
  SimTypes.h      공용 id, 열거형, 상수
  SimWorld.h/.cpp 월드 상태, 시계, 자원, 세력, 장부
  SimAgent.h/.cpp 에이전트 상태와 결정
  SimAction.h/.cpp 행동 정의와 실행
  SimLedger.h/.cpp 거래와 결손
  SimKnowledge.h/.cpp 사실, 소문, 전파
  Chronicle.h/.cpp 사건 로그
```

`Game` 은 `SimWorld` 를 하나 들고, 기존 `CharacterActor` 가 `SimAgent` 의 위치를 따라간다.
그리기와 시뮬레이션은 분리한다 — 화면 밖 에이전트도 계속 산다.

---

## 2. 시간

```cpp
struct WorldClock
{
	int   day = 1;
	int   minute = 6 * 60;      // 하루 중 분 (0..1439). 아침 6시 시작
	float carry = 0.f;          // 프레임 잔여
	float minutesPerSecond = 2.f;   // 실시간 1초 = 게임 2분 -> 하루 12분
};
```

- `Advance(dt)` 가 분 단위로 진행하며, 분이 넘어갈 때만 시뮬레이션이 돈다
- **프레임률과 무관해야 한다.** 렌더 프레임이 아니라 게임 분이 틱의 단위다

---

## 3. 에이전트

```cpp
typedef int AgentId;

struct Agent
{
	AgentId id;
	char    name[32];
	int     role;                  // WORLD.md 3절
	int     faction;

	float   trait[TRAIT_COUNT];    // 0..100, 시작 시 고정
	float   need[NEED_COUNT];      // 0..100, 시간에 따라 변함

	float   x, y;                  // 월드 좌표
	int     homeX, homeY;
	int     workX, workY;

	int     goal;                  // 현재 목표
	int     action;                // 현재 행동
	float   actionTimer;           // 남은 수행 시간 (게임 분)
	AgentId target;                // 행동 대상 (없으면 -1)

	int     wealth;
	int     health;
	bool    alive;

	unsigned int seed;             // 에이전트별 난수. 재현성의 핵심
	int     lod;                   // 0 근접 / 1 로드됨 / 2 추상
	int     tickSlot;              // 0..7. 결정 틱을 분산시킨다
};
```

관계는 에이전트 안에 두지 않고 별도 그래프에 둔다 — 결손이 간선을 지워야 하기 때문이다.

```cpp
struct Bond
{
	AgentId a, b;
	float   affinity;   // -100..100
	float   trust;      // 0..100
	int     kind;       // 가족 / 친구 / 고용 / 채권
};
```

---

## 4. 결정 — 효용 기반 선택

계층형 유한 상태 기계 대신 **효용(utility) 점수**를 쓴다. 이유: 스크립트 없이도
상황에 따라 다른 선택이 나와야 하고, 성향이 같은 상황에 다른 답을 내야 한다.

```cpp
// 목표마다 점수를 매기고 가장 높은 것을 고른다.
// 점수는 0..1 로 정규화한 뒤 성향 가중치를 곱한다.
float ScoreGoal(const Agent& a, const SimWorld& w, int goal);
```

### 점수 함수의 형태

```
score = need_term * trait_weight * feasibility * (1 - recent_penalty)
```

- `need_term` — 해당 목표가 해소하는 욕구의 현재 값을 곡선에 통과시킨 값
  (선형이 아니라 임계 부근에서 급상승하는 곡선. 그래야 평소엔 조용하다가 갑자기 움직인다)
- `trait_weight` — WORLD.md 4절 표대로
- `feasibility` — 수단이 있는가 (돈, 거리, 시간대, 대상 생존 여부)
- `recent_penalty` — 방금 한 행동을 또 고르지 않게 하는 감쇠

### 목표 목록 (초기)

| goal | 해소 욕구 | 주 성향 |
|---|---|---|
| `GOAL_EAT` | hunger | — |
| `GOAL_SLEEP` | fatigue | discipline |
| `GOAL_WORK` | money | discipline |
| `GOAL_SOCIALIZE` | belonging | compassion |
| `GOAL_TRADE_GOODS` | money | greed |
| `GOAL_SEEK_HELP` | safety | — |
| `GOAL_FLEE` | safety | courage(역) |
| `GOAL_INVESTIGATE` | meaning | curiosity |
| `GOAL_REPORT` | meaning | piety, suspicion |
| `GOAL_STEAL` | money | greed, discipline(역) |
| `GOAL_MAKE_DEAL` | (치명 욕구) | greed, piety(역) |
| `GOAL_MOURN` | meaning | compassion |

`GOAL_MAKE_DEAL` 은 **욕구가 치명 임계를 넘고, 다른 수단이 모두 불가능할 때만**
후보에 오른다. 이 조건이 무너지면 모두가 거래를 남발해 세계가 붕괴한다.

### 계획

목표가 정해지면 행동 사슬을 만든다. 완전한 플래너는 과하다 — **깊이 3의 사전조건 해결**로 충분하다.

```
GOAL_EAT -> 음식 있나? -> 없다 -> 살 돈 있나? -> 없다 -> GOAL_WORK 로 대체
```

---

## 5. 틱

| 계층 | 대상 | 주기 | 하는 일 |
|---|---|---|---|
| 프레임 | LOD 0 | 매 프레임 | 이동 보간, 애니메이션 |
| 결정 틱 | 전원 | 게임 5분 | 욕구 진행, 목표 재평가, 행동 시작/종료 |
| 시간 틱 | 월드 | 게임 1시간 | 자원 소비/생산, 세력 관계 감쇠, 소문 감쇠 |
| 일 틱 | 월드 | 게임 1일 | 추심(미납 항목 이자), 사망 판정, 출생/이주 |

결정 틱은 `tickSlot` 으로 8등분해 분산한다. 200명이 같은 프레임에 판단하면 튄다.

```cpp
// 게임 분이 넘어갈 때만
if (clock.minute % 5 == 0)
{
	int slot = (clock.minute / 5) % 8;
	for (each agent with agent.tickSlot == slot) Decide(agent);
}
```

### LOD

| lod | 조건 | 처리 |
|---|---|---|
| 0 | 화면 + 여유 40타일 | 실제 이동, 충돌, 애니메이션 |
| 1 | 로드된 청크 안 | 결정은 그대로, 이동은 목적지로 순간 보간 |
| 2 | 그 밖 | **추상 틱** — 욕구만 진행하고 행동 결과는 확률로 해결 |

추상 틱이 핵심이다. 멀리 있는 마을에서도 시간이 흐르고 사건이 생겨야 오픈월드다.
다만 그 사건은 시뮬레이션이 아니라 통계로 해결한다.

---

## 6. 행동

```cpp
struct ActionDef
{
	const char* id;
	int   duration;        // 게임 분
	int   needRelief[NEED_COUNT];
	bool  requiresTarget;
	bool  requiresPlace;
};

bool CanStart(const Agent& a, const SimWorld& w, int action);
void OnStart(Agent& a, SimWorld& w, int action);
void OnFinish(Agent& a, SimWorld& w, int action);   // 여기서 사건이 기록된다
```

행동은 **실패할 수 있다.** 성공률은 직책 숙련 × 결손 여부 × 무작위.
실패도 사건으로 기록된다 — 실패가 쌓이면 다음 판단이 달라진다.

---

## 7. 장부와 결손

```cpp
struct LedgerEntry
{
	int     id;
	AgentId debtor;        // 거래를 건 자
	int     gained;        // 무엇을 얻었나 (열거형)
	int     deficitKind;   // WORLD.md 6절
	AgentId deficitTarget; // 대가를 치른 쪽 — 거래자가 고르지 못한다
	int     day;
	bool    settled;
	bool    hidden;        // 먹칠 — 추심이 지연된다
};
```

### 거래 절차

```
1. 에이전트가 GOAL_MAKE_DEAL 을 고른다
2. 대상 후보를 관계 그래프에서 모은다 (WORLD.md 6절 가중치)
3. 가중 랜덤으로 대가 대상을 정한다   <- 의도 개입 금지
4. 결손 종류를 가중 랜덤으로 정한다
5. 결손을 적용한다 (관계 간선 삭제 / 숙련 하락 / 자원 0 / 인지 차단)
6. LedgerEntry 를 만들고 Chronicle 에 기록한다
7. 목격자가 있으면 Fact 를 생성한다 — 여기서 소문이 시작된다
```

결손은 **연쇄한다.** 관계 간선이 끊기면 그 사람을 돕던 에이전트가 더 이상 돕지 않고,
그러면 그 사람의 욕구가 치명으로 가고, 그러면 또 거래를 시도한다.
이 고리가 이야기를 만든다. 별도의 사건 테이블이 필요 없다.

---

## 8. 지식과 소문

```cpp
struct Fact
{
	int     id;
	int     kind;        // 사망 / 거래 / 결손 / 범죄 / 목격
	AgentId subject;
	AgentId object;
	int     day;
	float   truth;       // 0..1. 전파될수록 떨어진다
};

struct Knows { AgentId who; int factId; float confidence; };
```

- `GOAL_SOCIALIZE` 수행 시 두 에이전트가 사실을 교환한다
- 수용 확률 = `상대 trust × (1 - 내 suspicion/100)`
- 전파 시 `truth *= 0.92`, 낮은 확률로 `subject` 나 `object` 가 뒤바뀐다 (왜곡)
- 플레이어의 발언도 같은 경로를 탄다 — **거짓 정보를 퍼뜨릴 수 있다**

플레이어가 모르는 사건도 월드에서는 일어난다. 플레이어는 소문으로만 알게 된다.
이것이 "미래가 정해지지 않았다"는 느낌의 대부분을 만든다.

### 8-1. 구현 (현재) — 소문은 걸어서 간다

위 설계에서 왜곡·신뢰도는 아직 없다. 들어간 것은 **전파 경로**다.

| 항목 | 규칙 |
|---|---|
| 소문 | `Fact` 64칸 고리. 도둑질·주먹다짐·체포·짐승에게 쓰러짐·플레이어의 폭행/살해/탈옥 |
| 아는 사람 | 주민마다 64비트 `knows`. 목격자(8~10타일)와 당사자가 처음 안다 |
| 마을에 닿음 | 아는 사람이 **그 마을 안에 있으면** 마을 비트가 선다. 길 위(at = −1)에서는 닿지 않는다 |
| 마을 안 번짐 | 한 시간마다 그 마을에 닿은 소문을 확률로 알게 된다 — 기본 0.2, 여관 주인·행상인·빨래꾼·노파 0.5, 이야기·여관 식사 중 +0.2, 의심이 높으면 덜 믿는다 |
| 마주 이야기 | `GOAL_SOCIALIZE` 상대에게 분마다 하나하나 0.25 |
| 마을 사이 | **여정(`GOAL_JOURNEY`)** 하는 사람만 나른다. 도착하는 순간 들고 온 소문이 그 마을에 닿는다 |
| 수명 | 나흘 지난 소문은 더 퍼지지 않는다 |

여정:

- 행상인·떠돌이는 하루에 한 번, 호기심 55 넘는 어른은 사흘에 한 번까지. 순찰병·간수·여관 주인·사제·촌장은 떠나지 않는다
- 이야기에 나오는 시작 마을 사람은 행상인과 떠돌이만 떠난다 — 단서를 줄 사람이 자리를 비우지 않도록
- 아침 6~11시에 떠난다. 시작 마을 사람은 바깥 마을 아무 데나, 바깥 마을 사람은 시작 마을로 (큰길이 거기서 모인다)
- 경로 = 출발 마을 격자 A* → 큰길 한 칸씩 → 도착 마을 격자 A*. 마을마다 `SimNav` 격자(±44)가 하나씩 있다
- 도착하면 200~340분 머물며 광장·여관·우물을 옮겨 다니고 둘레 5타일 사람과 소문을 주고받는다. 그 뒤 집으로
- 길 위에서는 짐승을 봐도 숨지 않고 걸음을 재촉한다. 쓰러졌다 깨면 집으로 돌아간다

악명(REPUTATION.md 12절)과 플레이어 수배(LAW.md)가 이 소문을 따른다.

---

## 9. 초기 상태 데이터

`Data/world_seed.txt`. 한 줄 한 레코드, `#` 주석.

```
seed 20260923

agent id=1 name=촌장 role=elder faction=village home=0,-3 work=0,-2 \
      traits greed=20 piety=55 courage=60 compassion=70 discipline=80 curiosity=30 suspicion=45
agent id=2 name=어부 role=fisher faction=village home=-11,10 work=-14,12 \
      traits greed=35 piety=40 courage=45 compassion=55 discipline=50 curiosity=25 suspicion=30

bond a=1 b=2 affinity=40 trust=60 kind=friend

ledger debtor=2 gained=revive_son deficit=sense target=2 day=-120 hidden=true

resource grain=400 water=900 wood=250 livestock=12
faction guild=-40 church=35
```

파서는 단순 토큰 분할로 충분하다. **형식을 복잡하게 만들지 말 것** — 작가가 손으로 쓴다.

---

## 10. 사건 로그 (Chronicle)

```cpp
struct Event
{
	int     day, minute;
	int     kind;
	AgentId actor, target;
	int     data;
	bool    witnessedByPlayer;
};
```

- 모든 의미 있는 행동이 여기 들어간다
- 플레이어의 장부 UI가 이 로그를 읽는다 — **시스템이 만든 사건과 수작업 사건이 구분되지 않는다**
- 디버깅 용도로도 쓴다. "왜 저 사람이 죽었지" 를 로그로 역추적한다

---

## 11. 플레이어 개입

플레이어는 특별한 API를 쓰지 않는다. 같은 월드 함수를 호출한다.

| 행동 | 월드에 미치는 영향 |
|---|---|
| 대화 | Fact 주입 (참이든 거짓이든) |
| 도움 / 치유 | 대상 욕구 감소, bond affinity 상승 |
| 살해 | agent.alive=false, 미납 항목 정산, 목격자 Fact |
| 절도 | wealth 이동, 목격 시 범죄 Fact |
| 빚 대납 | LedgerEntry.settled=true |
| 방관 | **아무것도 하지 않음. 이것도 선택이다** |

**플레이어가 개입하지 않아도 이야기가 끝난다.** 다른 결말로.

---

## 12. 성능 예산

| 항목 | 목표 |
|---|---|
| 에이전트 수 | 200 (마을 24 + 주변 정착지) |
| 결정 틱 | 초당 약 40회 (8슬롯 분산) |
| 결정 1회 비용 | 0.05ms 이하 |
| 시뮬레이션 전체 | 프레임당 1.5ms 이하 |
| 관계 간선 | 2000 이하 |
| 사실(Fact) | 1000 이하, 오래된 것부터 폐기 |

계측 구간을 반드시 추가한다 (CLAUDE.md 4-3 참조).

```
PROF_SIM_AGENTS     결정 틱
PROF_SIM_LEDGER     거래와 결손
PROF_SIM_RUMOR      사실 전파
PROF_SIM_ABSTRACT   LOD 2 추상 틱
```

---

## 13. 재현성

- 월드 시드 하나 + 에이전트별 시드
- 난수는 `rand()` 를 쓰지 않는다. 에이전트의 `seed` 를 전진시키는 LCG 를 쓴다
- 저장은 월드 상태 전부 + 시드. 로드하면 같은 지점에서 같은 미래가 이어진다
- 디버그 모드에서 특정 시드를 고정해 같은 사건을 반복 재현할 수 있어야 한다

---

## 13-1. 구현 현황

| 단계 | 상태 | 비고 |
|---|---|---|
| M1 | 완료 | `WorldClock`, 욕구 6종, 결정 틱 8등분, 히스테리시스 1.25배 |
| M2 | 완료 | `SimNav` 정적 격자 + A*, 문 앞 도착 후 건물 안(`ST_INSIDE`)으로 사라짐 |
| M3 | 일부 | 관계 행렬과 `GOAL_SOCIALIZE` 까지. Fact 전파는 아직 없음 |
| M4~ | 미착수 | `MAKE_DEAL`·`STEAL`·`MOURN` 은 장부와 함께 붙인다 |

문서에 없던 것 두 가지를 더했다.

- `GOAL_DEFEND` — 짐승이 가까이 오면 용기·직책·활력으로 점수를 매겨 맞선다. 사냥꾼은 사거리 5타일
- `GOAL_IDLE` — 모든 점수가 낮을 때의 바닥값(0.16)

파일은 1절 구성 대신 `SimTypes.h`, `SimNav.h/.cpp`, `SimWorld.h/.cpp` 셋으로 시작했다.
커지면 1절대로 나눈다. 배속은 `T` 키 (×1 / ×5 / ×20).

---

## 14. 구현 순서

| 단계 | 내용 | 확인 방법 |
|---|---|---|
| M1 | WorldClock + 욕구 진행 + `GOAL_EAT/SLEEP/WORK` 3종 | 하루가 흐르고 NPC가 일하고 자고 먹는다 |
| M2 | 행동 실행과 이동, LOD 0/1 | 마을이 시간대별로 다르게 보인다 |
| M3 | 관계 그래프 + `GOAL_SOCIALIZE` + Fact 전파 | 소문이 퍼지는 것을 로그로 확인 |
| M4 | 장부와 결손, `GOAL_MAKE_DEAL` | 굶주림이 쌓이면 거래가 발생하고 연쇄한다 |
| M5 | LOD 2 추상 틱, 다른 정착지 | 멀리서도 사건이 생긴다 |
| M6 | 플레이어 개입 경로, Chronicle UI | 같은 시드로 다른 결말 |

M4까지 오면 이미 "정해지지 않은 이야기"가 나온다. M1~M3 은 그 토대다.

---

## 15. 하지 말 것

- 특정 시점에 발동하는 이벤트 테이블
- 플레이어 전용 분기 플래그
- "주인공이 가까이 오면 시작하는" 연출
- 결손 대상을 의도적으로 고르는 경로
- 프레임 수 기반 타이머 (게임 시간으로만)
