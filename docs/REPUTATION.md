# 평판 — 카르마와 세력 친화도

「등가의 장부」 / WORLD.md 2절(세력), SIMULATION.md 3절(에이전트)의 확장.
**플레이어와 NPC가 같은 스탯 블록을 쓴다.** 세력의 적대/우호는 이 값에서 계산으로 나온다.

---

## 0. 설계 원칙

- 세력 태도는 **저장하지 않는다**. 매번 스탯에서 파생시킨다. 저장하면 불일치가 생긴다.
- 카르마는 선악이 아니라 **장부의 수지(收支)** 다. 받은 만큼 치렀는가.
- 같은 카르마가 어떤 세력에는 자격이고 어떤 세력에는 혐의다. 이게 세계관의 핵심이다.
- 숨길 수 있는 것과 없는 것을 나눈다. 카르마는 셈꾼이 안다. 악명은 사람이 안다.

---

## 1. 스탯 블록

```cpp
enum { FACTION_GUILD, FACTION_CHURCH, FACTION_VILLAGE, FACTION_DEBTOR, FACTION_COUNT };

struct Standing
{
	float karma;                      // -100..100. 장부 수지. 숨길 수 없다
	float infamy;                     // 0..100.    목격·소문으로만 오른다. 숨길 수 있다
	float affinity[FACTION_COUNT];    // -100..100. 세력별 직접 친화도
	int   sinceShift[FACTION_COUNT];  // 태도가 바뀐 마지막 게임일. 히스테리시스용
};
```

`Agent` 에 `Standing standing;` 을 넣는다. 플레이어도 `AgentId 0` 인 에이전트로 둔다 —
플레이어만 특별 취급하는 분기를 만들면 시뮬레이션이 두 벌이 된다.

---

## 2. 세력의 성격

카르마를 읽는 방식이 세력마다 다르다.

| 세력 | `karmaBias` | `infamyWeight` | 뜻 |
|---|---|---|---|
| `guild` 환산 길드 | `+0.20` | `-0.10` | 수지를 맞추는 자를 거래 상대로 본다. 악명은 오히려 실적 |
| `church` 교회 | `+0.90` | `-0.80` | 적자를 죄로 본다. 가장 가혹하다 |
| `village` 마을 | `+0.35` | `-0.60` | 도덕보다 안전. 악명에 민감 |
| `debtor` 채무자 | `-0.75` | `+0.45` | 적자를 낸 자만 자기편으로 본다 |

`karmaBias` 가 음수인 세력이 하나는 있어야 한다. 없으면 카르마가 단일 축이 되고
"착하게 굴수록 모두와 친해지는" 평범한 평판 시스템이 된다.

---

## 3. 유효 친화도

```cpp
float EffAffinity(const Standing& s, int f)
{
	float v = s.affinity[f]
	        + KARMA_BIAS[f]    * s.karma
	        + INFAMY_WEIGHT[f] * s.infamy;

	return Clamp(v, -100.f, 100.f);
}
```

상수는 `Data/factions.txt` 에서 읽는다. 하드코딩하면 밸런싱 때 매번 빌드해야 한다.

---

## 4. 태도 판정

```cpp
enum { ATT_HOSTILE, ATT_WARY, ATT_NEUTRAL, ATT_FRIENDLY, ATT_ALLY };
```

| 태도 | 진입 | 이탈 | 행동 |
|---|---|---|---|
| `ATT_ALLY` | `>= +62` | `< +52` | 가격 -20%, 비밀 공유, 위급 시 참전 |
| `ATT_FRIENDLY` | `>= +22` | `< +14` | 가격 -8%, 일반 퀘스트 제공 |
| `ATT_NEUTRAL` | — | — | 거래만 |
| `ATT_WARY` | `<= -22` | `> -14` | 가격 +25%, 미행, 건물 출입 거부 |
| `ATT_HOSTILE` | `<= -62` | `> -52` | 선제 공격, 현상금 게시, 소속 NPC 적대 전환 |

진입/이탈 문턱이 다른 건 **히스테리시스**다. 경계에서 태도가 깜빡이는 걸 막는다.
추가로 `sinceShift` 로 **최소 2게임일**은 태도를 유지한다.

---

## 5. 변동 — 장부와 연결

카르마는 SIMULATION.md 7절의 거래가 종결될 때만 움직인다. 잡행동으로는 움직이지 않는다.

| 사건 | Δkarma | Δinfamy | 비고 |
|---|---|---|---|
| 거래 후 대가를 제때 치름 | `+6` | `0` | 등가가 맞았다 |
| 미납 발생 (기한 초과) | `-14` | `0` | 목격과 무관하게 장부에 남는다 |
| 타인의 결손으로 이득을 봄 | `-22` | `+8 × 목격자수/총원` | 최악의 적자 |
| 남의 채무를 대신 갚음 | `+18` | `-6` | 유일한 큰 회복 수단 |
| 살해 | `-25` | `+30 × 목격비율` | |
| 절도 | `-5` | `+10 × 목격비율` | 카르마보다 악명이 크다 |
| 구조·치료·기부 | `+3` | `-2` | 상한 있음 (4절 감쇠) |

**목격비율**은 SIMULATION.md 8절의 소문 전파로 결정된다. 목격자가 0이면 악명은 0이지만
카르마는 그대로 내려간다 — 셈꾼에게는 숨겨지지 않는다는 뜻이다.

감쇠 (게임 1일마다, 시간 틱에서):

```cpp
s.infamy *= 0.985f;                        // 잊힌다
s.karma  += (0.f - s.karma) * 0.0015f;     // 거의 안 돌아온다. 의도적이다
```

---

## 6. 세력 친화도의 직접 변동과 파급

플레이어가 한 세력을 도우면 그 세력의 적대 세력은 깎인다. WORLD.md 2절의 세력 관계
행렬 `R[f][g]` (-100..100) 을 그대로 재사용한다.

```cpp
void ApplyFactionDelta(Standing& s, int f, float d)
{
	s.affinity[f] = Clamp(s.affinity[f] + d, -100.f, 100.f);

	for (int g = 0; g < FACTION_COUNT; ++g)
	{
		if (g == f) continue;

		float spill = d * (R[f][g] / 100.f) * SPILL_RATE;   // SPILL_RATE = 0.45
		s.affinity[g] = Clamp(s.affinity[g] + spill, -100.f, 100.f);
	}
}
```

`R[guild][church] = -40` 이므로 길드를 +20 도우면 교회는 -3.6. 한쪽에 붙는 데
비용이 들게 만드는 장치다. 중립 유지가 가능하되 싸구려는 아니어야 한다.

---

## 7. NPC 개인 태도

세력 태도만으로는 마을 사람 전부가 한꺼번에 돌아선다 — 부자연스럽다.
개인은 세력 태도와 개인 유대(`Bond.affinity`, SIMULATION.md 3절)를 섞는다.

```cpp
float NpcAttitude(const Agent& npc, const Standing& s)
{
	float fac  = EffAffinity(s, npc.faction);
	float pers = BondAffinity(npc.id, PLAYER_ID);          // 없으면 0

	float loyalty = npc.trait[TRAIT_DISCIPLINE] / 100.f;   // 규율이 높을수록 세력을 따른다

	return fac * (0.35f + 0.55f * loyalty) + pers * (0.65f - 0.55f * loyalty);
}
```

규율이 낮고 유대가 깊은 NPC는 **자기 세력이 적대로 돌아서도 플레이어 편에 남는다.**
이게 배신·망명 같은 사건이 시나리오 없이 생기는 지점이다.

---

## 8. 초기 상태

### 시작 스탯

```
standing agent=0 karma=-15 infamy=0 \
         affinity guild=0 church=10 village=25 debtor=-30
```

카르마가 0이 아닌 채로 시작한다. **플레이어 앞으로 이미 미납 항목이 하나 있고,
플레이어는 그걸 기억하지 못한다.** 이유는 게임 내내 설명되지 않는다.

교회는 시작부터 약간 차갑다 (`10 + 0.90×(-15) = -3.5`, 중립 하단).
채무자 세력은 시작부터 `-30 + (-0.75)×(-15) = -18.75` — 적대는 아니고, **관심**이다.

### 시작 세력 관계 `R`

| | guild | church | village | debtor |
|---|---|---|---|---|
| **guild** | — | -40 | +20 | -60 |
| **church** | -40 | — | +35 | -60 |
| **village** | +20 | +35 | — | -60 |
| **debtor** | -60 | -60 | -60 | — |

대칭 행렬로 둔다. 비대칭은 나중에 필요해지면 그때 푼다.

### 세력별 전환 조건 요약

| 세력 | 우호가 되는 길 | 적대가 되는 길 |
|---|---|---|
| `guild` | 거래 성사, 중개 수수료 납부 | 미납, 장부 위조 |
| `church` | 셈 거부, 대납, 고해 | 셈 사용 목격, 적자 누적 |
| `village` | 구조, 결손 은폐 도움 | 악명, 마을 내 결손 유발 |
| `debtor` | 적자 유지, 셈 사용 | 대납, 길드 고발 협조 |

`church` 와 `debtor` 는 **동시에 우호가 될 수 없다** (`karmaBias` 부호가 반대).
설계 검증 항목으로 둔다.

---

## 9. 데이터 파일

`Data/factions.txt` — 밸런싱 전용. 재빌드 없이 수정 가능.

```
faction id=guild   karmaBias=0.20  infamyWeight=-0.10
faction id=church  karmaBias=0.90  infamyWeight=-0.80
faction id=village karmaBias=0.35  infamyWeight=-0.60
faction id=debtor  karmaBias=-0.75 infamyWeight=0.45

rel guild church=-40 village=20 debtor=-60
rel church village=35 debtor=-60
rel village debtor=-60

att ally=62,52 friendly=22,14 wary=-22,-14 hostile=-62,-52
spill rate=0.45
decay infamy=0.985 karma=0.0015
```

`world_seed.txt` 에는 `standing` 레코드를 추가한다 (8절 형식). 파서는
SIMULATION.md 9절과 동일하게 토큰 분할로 충분하다.

---

## 10. 구현 순서

| 단계 | 내용 | 검증 |
|---|---|---|
| R1 | `Standing` 구조체, `factions.txt` 파싱, `EffAffinity` | 콘솔에 4세력 유효 친화도 출력 |
| R2 | 태도 판정 + 히스테리시스 + `sinceShift` | 경계에서 깜빡이지 않음 |
| R3 | 5절 사건 훅을 장부 종결 지점에 연결 | 미납 1건 → karma -14 확인 |
| R4 | `ApplyFactionDelta` 파급 | 길드 +20 → 교회 -3.6 |
| R5 | `NpcAttitude`, 적대 세력 NPC 선제 공격 | hostile 진입 시 해당 세력 NPC만 전환 |
| R6 | HUD 평판 패널 (탭 키) | 카르마·악명·4세력 막대 |

---

## 11. 하지 말 것

- 카르마를 "선/악" 으로 UI에 표기하지 말 것. 숫자와 **장부 용어**로만 보여준다
- 태도를 저장하지 말 것 (0절)
- 플레이어 전용 평판 코드 경로를 만들지 말 것
- 선택지에 `[친화도 +10]` 같은 예고를 띄우지 말 것 — 결과만 본다 (WORLD.md 8절)

---

## 12. 구현 현황 — 주민 공격

`SimWorld::PlayerHit`, `GOAL_CONFRONT` 로 들어갔다.

| 항목 | 값 |
|---|---|
| 공격 | `F` — 8.5타일 안 가장 가까운 주민을 겨눠 쏜다. 자동 사격은 적대 주민만 겨눈다 |
| 폭행 | karma −4, 소문 무게 infamy 8, 세력 친화도 −4, 개인 유대 −25 |
| 살해 | karma −25, 소문 무게 infamy 30, 세력 친화도 −25 (5절 표 그대로) |
| 정당방위 | 덤벼 온 사람을 쳤을 때 폭행 −0.5, 살해 −8 |
| 목격자 | 10타일 안. 겁먹고(달아날 점수 상승) 개인 유대 −6, 아는 사이면 −15. 순찰병과 친한 용감한 사람은 같이 덤빈다 |
| 적대 | 도발(맞은 뒤 게임 90분) 이거나 7절 태도 ≤ −62 |
| 반응 | 달아날지 맞설지 점수로 고른다. 아이는 맞서지 않는다. 체력 30% 아래면 물러난다 |
| 감쇠 | 하루마다 마을마다 infamy ×0.985, karma 0 쪽으로 0.15% |

**악명은 마을마다 따로다.** 카르마와 세력 친화도는 플레이어 하나의 값이지만, 악명은 그 마을에 닿은 소문만큼만 오른다
(SIMULATION.md 8-1절). 그 마을 주민이 집에서 소문을 알게 될 때마다 `무게 / 마을 주민 수` 씩 오르므로,
마을 사람 모두가 알면 무게만큼 오른다. 다른 마을에서 건너온 소문은 0.6배.

- 주민의 태도(7절)는 **그 주민이 사는 마을**의 악명으로 계산한다
- 화면과 모니터의 `player.infamy` 는 플레이어가 지금 있는(가장 가까운) 마을의 값이다
- 이야기의 악명 변화(`StoryKarma`)는 플레이어가 있는 마을에 바로 더한다
