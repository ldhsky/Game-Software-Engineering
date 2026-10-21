# 모니터 — gsw.monitor.v1

게임이 내보내는 JSON 메시지와, 그것을 받아 보여 주는 로컬 HTML 모니터의 명세.
**나중에 여러 프로젝트(월드)를 하나로 묶을 때의 접점**으로 쓰려고 만들었다. 통합 방식이 정해지지 않았으므로
전송 방식과 메시지 형식만 고정하고, 월드 사이의 연결(이동·포털)은 비워 둔다.

---

## 1. 쓰는 법

1. 게임을 실행한다. 콘솔에 `모니터: http://127.0.0.1:8787/` 가 찍힌다
2. 게임 안에서 **M** 을 누르면 탭·주소창 없는 별도 창(Edge 앱 모드)으로 열린다. Edge 가 없으면 기본 브라우저 탭으로 연다
3. `Monitor/monitor.html` 을 파일로 직접 열어도 된다 — 포트를 훑어 게임을 찾는다

| 화면 | 내용 |
|---|---|
| 상단 타일 | 월드 시각·배속, 주민 수(밖/실내/쓰러짐), 몹 수(살아 있음/사나운/추격 중), 플레이어, 성능 |
| 지도 | 마을 울타리·안전 반경, 건물, 주민(상태별 색), 몹(사나운/순한), 플레이어. 점에 마우스를 올리면 이름, 클릭하면 상세 |
| 마을별 상태 | 상태 분포, 목표 분포, 평균 욕구, 위협(울타리 근처 사나운 몹), 평균 체력·재산·태도 |
| 몹 | 종류별 살아 있음 / 전체 |
| 주민 표 | 이름·직책·세력·상태·목표·체력·욕구 6종·태도·재산·혼잣말. 검색·필터·열 정렬 |
| 주민 상세 | 성향 7종, 욕구 6종, 신체 |
| 사건 기록 | `seq` 로 중복을 걸러 최근 300건 |
| 마지막 메시지 | 받은 JSON 원문 — 형식 확인용 |

---

## 2. 전송

| 항목 | 값 |
|---|---|
| 서버 | 게임 프로세스 안의 HTTP 서버 (`Monitor.h/.cpp`, Winsock, 스레드 없음) |
| 주소 | `127.0.0.1` 만. 외부에서 접속할 수 없다 |
| 포트 | 8787 부터. 차 있으면 다음 포트, 8795 까지 |
| 스트림 | Server-Sent Events. 한 줄 JSON 이 `data:` 에 실린다 |
| 주기 | 스냅숏 0.5초 (`Monitor::interval`) |
| CORS | `Access-Control-Allow-Origin: *` — 파일로 연 HTML 도 받을 수 있다 |

| 경로 | 응답 |
|---|---|
| `GET /` | `Monitor/monitor.html` (요청마다 디스크에서 읽는다. HTML 은 재빌드 없이 고친다) |
| `GET /hello` | hello 메시지 1회 |
| `GET /state` | snapshot 메시지 1회 |
| `GET /events` | SSE. 접속 즉시 `hello` → `snapshot`, 이후 `snapshot` 반복. 월드 구성이 바뀌면 `hello` 를 다시 보낸다 |

WebSocket 이 아니라 SSE 를 고른 이유: 방향이 게임 → 모니터 하나뿐이고, 핸드셰이크(SHA-1)와 프레이밍이 필요 없어
서버 코드가 짧다. 모니터가 게임에 명령을 보내야 하는 시점이 오면 `POST /command` 를 더하거나 WebSocket 으로 옮긴다.

---

## 3. 메시지

모든 메시지에 `schema` 와 `type` 이 있다. 모니터는 `schema` 가 `gsw.monitor.` 로 시작하는 것만 받는다.

### hello — 거의 바뀌지 않는 것

```json
{
  "schema": "gsw.monitor.v1", "type": "hello",
  "world":    { "id": "gsw-ldh", "name": "등가의 장부 · 시작 마을", "mode": "village", "port": 8787, "pid": 1234 },
  "bounds":   { "minX": -256, "minY": -256, "maxX": 256, "maxY": 256 },
  "villages": [ { "id": 0, "key": "start", "name": "시작 마을", "x": 0, "y": 0, "radius": 28, "safeRadius": 12.5 } ],
  "roads":    [ [ [26, 4], [34, 2], "…" ] ],
  "buildings":[ { "x": -12, "y": -10, "name": "여관", "home": false } ],
  "labels":   { "goal": { "work": "일" }, "state": {}, "need": {}, "trait": {}, "faction": {}, "age": {}, "build": {}, "mob": {} }
}
```

- `labels` — id 를 화면 이름으로 바꾸는 표. **모니터는 한국어를 하드코딩하지 않는다.** 다른 월드가 다른 목표·몹을 써도 그대로 보인다
- `labels.trait`, `labels.need` 의 **순서**가 snapshot 의 `traits[]`, `needs[]` 배열 순서다
- `bounds` 는 마을 다섯 곳이 모두 들어가는 범위. `roads` 는 시작 마을 성문에서 바깥 마을 성문까지 8타일마다 찍은 점

### snapshot — 0.5초마다

| 필드 | 내용 |
|---|---|
| `seq`, `worldId`, `mode`, `uptime` | 순번, 월드, 모드(`village` / `level1`), 실행 시간(초) |
| `clock` | `day`, `minute`(0..1439), `speed` |
| `player` | 위치, 체력, 레벨, 경험치, 처치 수, `village`(지금 가장 가까운 마을), `wanted`, `karma`, `infamy`(그 마을 기준), `affinity{세력: 유효 친화도}` |
| `counts` | `npc`, `npcOutside`, `npcDowned`, `travelers`(여정 중), `mob`, `mobAlive`, `mobHostile`, `mobHunting` |
| `villages[]` | `population`, `byState{}`, `byGoal{}`, `byFaction{}`, `needsAvg{}`, `hpAvgPct`, `attitudeAvg`, `wealth`, `threat{hostileNear, nearestDist}`, `mood{}` |
| `villages[].mood` | `label`(평온·활기·침체·뒤숭숭·공포), `happiness`, `fear`, `order`(0..100), `present`, `away`, `visitors`, `dead`, `wanted`, `prisoners`, `rumors`(닿은 소문), `incidents`(하루 안 사건), `playerInfamy`, `playerWanted` |
| `rumors[]` | 최근 24건 `{seq, kind, village, stamp, text, crime?, resolved, known[마을 id]}` |
| `agents[]` | 아래 표 |
| `mobs` | `byKind{종류: {alive, total}}`, `list[]` (살아 있는 것만: `id kind x y hp maxHp hostile prey`) |
| `events[]` | 최근 20건 `{seq, day, minute, text, village}`. 모니터가 `seq` 로 이어 붙인다. `village` −1 은 마을과 상관없는 알림 |
| `perf` | `fps`, `drawCalls`, `actors`, `actorsDrawn`, `monitorClients`, `snapshotBytes` |

`agents[]` 한 명:

| 필드 | 내용 |
|---|---|
| `id`, `name`, `role`, `roleName`, `faction`, `village`, `authored` | 신원. `village` 는 사는 마을 id |
| `at`, `journey` | 지금 있는 마을 (길 위면 −1), 여정 단계 1 가는 길 2 머묾 3 돌아오는 길 (여정 중일 때만) |
| `age`, `build`, `height`, `vigor` | 신체 |
| `x`, `y`, `state`, `goal` | 위치(타일), 상태(`idle travel perform inside downed`), 목표 |
| `hp`, `maxHp`, `wealth`, `attitude`, `nightShift` | |
| `traits[7]`, `needs[6]` | 0..100 |
| `with`, `threatDist`, `say` | 있을 때만. 이야기 상대, 가장 가까운 위협까지 거리, 혼잣말 |
| `prey` (몹) | `"player"` 또는 주민 id. 없으면 필드가 없다 |

크기: 주민 100명·몹 100마리 기준 한 번에 약 70KB, 초당 140KB.

분위기 계산 (`SimWorld::Mood`): 행복 = 100 − (허기 .25 + 피로 .15 + 불안 .25 + 돈 .15 + 소속감 .2) 평균 − 사망×4,
불안 = 불안 평균 + 하루 사건×4 + 사망×6, 치안 = 100 − 수배×12 − 하루 사건×6 − 수감×3.
이름표는 불안 > 50 공포, 치안 < 55 뒤숭숭, 행복 > 82 이고 불안 < 15 활기, 행복 < 60 침체, 나머지 평온.

---

## 4. 버전 규칙

- 필드 **추가**는 버전을 올리지 않는다. 모니터는 모르는 필드를 무시하고, 없는 필드는 0 이나 `—` 로 그린다
- 필드를 **지우거나 뜻을 바꾸면** `gsw.monitor.v2` 로 올린다
- 숫자는 항상 숫자, id 는 항상 소문자 영문. 화면 문자열은 `labels` 나 `name` 계열 필드에만

---

## 5. 다른 월드를 붙이려면 (통합 대비)

통합 방식이 정해지기 전이라도, 아래만 지키면 지금의 모니터에 그대로 뜬다.

1. 자기 프로세스에서 `127.0.0.1:8787~8795` 중 빈 포트에 `/hello`, `/events` 를 연다
2. `world.id` 를 프로젝트마다 다르게 둔다 (`gsw-ldh`, `gsw-xxx` …)
3. 마을이 여러 개면 `villages[]` 에 늘어놓고, 주민의 `village` 로 연결한다
4. 언어·엔진은 상관없다. C++ 이 아니어도 SSE 만 내보내면 된다

모니터는 5초마다 포트를 훑어 새 월드를 찾고, 상단에 월드마다 버튼을 만든다. 한 화면에 한 월드씩 본다.

비워 둔 자리 — 통합 방식이 정해지면 채운다:

- `world.links[]` — 다른 월드로 가는 출입구 (`{ to: "gsw-xxx", x, y }`)
- `travel` 이벤트 — 플레이어나 주민이 월드를 건너간 기록
- 중앙 집계 서버 — 지금은 모니터가 월드마다 직접 붙는다. 월드가 많아지면 중계 서버 하나가 모아서 다시 내보내는 구조로 바꾼다
