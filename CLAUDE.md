# 겜소공 프로젝트 — 개발 지침

이 파일은 이 저장소에서 작업하는 Claude 세션이 매번 읽는 프로젝트 지침이다.
새 세션은 이 파일만 읽고도 맥락을 잡을 수 있어야 한다.

---

## 1. 프로젝트

- **과목**: 게임소프트웨어공학 (3학년 2학기), 한국공학대
- **목표물**: 쿼터뷰(아이소메트릭) 2.5D 실시간 렌더링 오픈월드 RPG
- **기반**: KPU 이택희 교수 `SimpleGame` 베이스 프로젝트
- **기술 스택**: C++ / OpenGL 3.3 / GLFW 3.4 / GLEW 2.2 (둘 다 소스에서 정적 링크) / Visual Studio (기본 도구 집합)
- **원격 저장소**: https://github.com/ldhsky/Game-Software-Engineering

### 디렉터리

```
BaseProject_SE/
  SimpleGame.sln
  SimpleGame/
    SimpleGame.cpp        진입점 — GLFW 창, 키 콜백, 메인 루프
    Renderer.h / .cpp     셰이더 컴파일, VBO, DrawSolidRect
    SimTypes.h            직책·성향·욕구·목표 열거형 (docs/WORLD.md 와 짝)
    SimNav.h / .cpp       마을 통행 격자와 A* 길찾기
    SimWorld.h / .cpp     주민 시뮬레이션 — 시계, 욕구, 효용 결정, 행동, 평판
    Monitor.h / .cpp      내장 HTTP/SSE 서버와 JSON 작성기 (127.0.0.1:8787~)
    GameMonitor.cpp       모니터로 나가는 hello·snapshot 메시지 작성
    Story.h               챕터·단서·선택·결말 정의
    GameStory.cpp         챕터 진행, 이야기 대사, 유적 출입, 결말 화면
    GameLaw.cpp           마을 규칙 — 체포 대화, 감옥, 뒷돈, 탈옥, 게시판
    Monitor/monitor.html  로컬 모니터 페이지. 게임이 / 로 내보낸다
    Shaders/              SolidRect.vs, SolidRect.fs
    Dependencies/         glfw·glew 소스와 ThirdParty.vcxproj (정적 라이브러리 — DLL 없음)
  Debug/ Release/         Win32 빌드 산출물 (무시 대상)
```

---

## 2. 작업 방식 — 반드시 지킬 것

- **빌드와 실행 결과 확인은 사용자가 직접 한다.** Claude는 코드 수정까지만 하고,
  빌드를 대신 돌리거나 실행 결과를 검증하려 하지 않는다.
- 수정 후에는 **사용자가 무엇을 확인해야 하는지** 한 줄로 짚어준다.
  (예: "배경색을 바꿔봐야 clear 순서 수정이 눈에 보인다")
- 컴파일이 깨질 수 있는 변경(함수 시그니처, 언어 표준, 헤더 구성)은 **미리 경고하고 나눠서** 넣는다.
- 빌드 에러가 나면 사용자가 출력을 붙여준다. 그걸로 진단한다.
- 사용자는 UE5 블루프린트와 DirectX 12를 다뤄본 경험이 있다. 그래픽스 개념 설명은
  기초부터 하지 않아도 되고, DX12 대응 개념으로 설명하면 빠르게 통한다.

---

## 3. 저장소 규칙

- **브랜치 규칙 — 반드시 지킨다.**
  - `Release` 가 제출본이다. 제출은 `git checkout Release` 상태로 한다.
  - 새 기능·수정은 `Release` 에서 브랜치를 따서(`iss01_…` 처럼) 그 브랜치에서 개발·커밋한다.
    `Release` 에 직접 커밋하지 않는다.
  - 다른 사람에게 공개되어도 될 만큼 완성됐을 때만 `Release` 로 합친다.
- **`.gitignore`는 저장소 루트의 것만 유효하다.** `BaseProject_SE/gitignore`(점 없는 파일)는
  과거의 잔재이며 아무 효력이 없다. 무시 규칙을 추가할 일이 있으면 루트 `.gitignore`를 고친다.
- git 패턴에서 **후행 공백은 패턴의 일부**다. 절대 넣지 말 것.
- 런타임 DLL은 없다. GLFW·GLEW는 `Dependencies/ThirdParty.vcxproj`가 소스에서 정적 라이브러리로 빌드하고
  SimpleGame이 프로젝트 참조로 링크한다 (`GLEW_STATIC`). 새로 클론해도 솔루션만 빌드하면 실행된다.
  `x64/`, `Debug/`, `Release/` 아래 산출물과 `*.lib`는 전부 무시 대상이다.
- **커밋은 Claude가 만들어도 되지만, 푸시는 사용자가 한다.** 작업 환경에 GitHub 자격 증명이
  없어서 `git push`가 인증 실패한다. 커밋만 만들고 사용자에게 알린다.
- 저장소가 **OneDrive 동기화 폴더 안에 있다.** OneDrive가 `.git` 내부를 동기화하다 인덱스를
  깨뜨릴 수 있다. `.git/index.lock`이 남아 git이 실패하는 경우가 있으니 잠금 파일 제거로 복구한다.
  (장기적으로는 동기화 밖 경로로 이전 권장)
- 소스 파일은 **UTF-8 with BOM**으로 저장한다. BOM이 없으면 MSVC가 한글 주석을 CP949로
  오해하고, 기존 파일 일부가 이미 CP949로 저장되어 깨져 있다.

---

## 4. 코드 규약

### 좌표계

베이스 프로젝트의 `DrawSolidRect`는 **픽셀 단위**로 위치와 크기를 받는다.
VBO 정점이 `±1/windowSize`이고 정점 셰이더가 `u_Trans.w`(size)를 곱하는 구조다.
`GetGLPosition`이 `x * 2/windowSize`로 NDC 변환한다.
→ `DrawSolidRect(0,0,0,4,...)`는 화면 중앙의 4픽셀 사각형이다. 안 보인다고 당황하지 말 것.

### 아이소메트릭 변환 (2:1 쿼터뷰)

```
screenX = (worldX - worldY) * (tileWidth  / 2)
screenY = (worldX + worldY) * (tileHeight / 2) - worldZ * heightScale
depth   = (worldX + worldY)
```

**`worldZ`(화면상 높이)와 `depth`(앞뒤 정렬)는 별개 개념이다.** 이 분리가 2.5D의 핵심.
역변환 함수는 월드→화면 함수와 **항상 한 쌍으로** 유지한다. 마우스 피킹, 타일 선택,
카메라 가시 범위 계산이 모두 역변환에 의존한다.

### 그리기 순서

`worldX + worldY` 기준 정렬 후 뒤에서 앞으로 그리는 **화가 알고리즘**을 채택한다.
깊이 버퍼 방식은 알파 블렌딩과 상충하므로 스프라이트 기반에서는 쓰지 않는다.
현재 코드는 `GLUT_DEPTH`를 요청하고 `GL_DEPTH_BUFFER_BIT`를 지우면서
`glEnable(GL_DEPTH_TEST)`는 하지 않는 어정쩡한 상태다.

### 스프라이트 기준점

**하단 중앙**을 기준점으로 한다. 현재 `DrawSolidRect`는 중심 기준이다.
쿼터뷰에서 캐릭터가 타일 위에 서려면 발밑이 기준이어야 한다.

---

## 4-1. 코드 컨벤션

저장소 루트가 아닌 `BaseProject_SE/SimpleGame/.clang-format` 에 규칙이 들어 있다.
Visual Studio 2022 는 이 파일을 자동으로 인식한다. **Ctrl+K, Ctrl+D** 로 문서 전체를 정렬할 수 있다.
코드를 수정한 뒤에는 이 서식에 맞춰 둘 것.

### 서식

- **들여쓰기는 탭 4칸.** 공백 들여쓰기를 섞지 않는다.
- **중괄호는 항상 다음 줄에** (Allman). 한 줄짜리 접근자와 이른 반환은 예외로 붙여 쓸 수 있다.
- 한 줄은 **110자**를 넘기지 않는다.
- 포인터와 참조는 타입 쪽에 붙인다 — `float* p`, `const Npc& n`.
- 줄 끝 주석 앞에는 공백 3칸.
- 파일 인코딩은 **UTF-8 with BOM**, 줄바꿈은 **CRLF**.

### 빈 줄 (중요)

읽는 사람이 덩어리를 눈으로 구분할 수 있어야 한다.

- **함수 정의 사이에는 반드시 빈 줄**을 둔다 (`SeparateDefinitionBlocks: Always`).
- 함수 안에서는 **논리 단계마다** 빈 줄로 끊는다 — 입력 처리 / 계산 / 그리기 같은 단위.
- 빈 줄은 **한 줄까지만**. 두 줄 이상 연속으로 비우지 않는다.
- 블록 시작 직후에는 빈 줄을 두지 않는다.
- 파일 안의 큰 단락은 구분 주석으로 나눈다 — `/* ---------- 렌더 ---------- */`

### 이름

| 대상 | 규칙 | 예 |
|---|---|---|
| 클래스·구조체 | PascalCase | `Renderer`, `CharStyle` |
| 함수·메서드 | PascalCase | `DrawGround`, `EnsureAround` |
| 멤버 변수 | `m_` + PascalCase | `m_LightCount`, `m_CamSX` |
| 지역 변수·매개변수 | camelCase 또는 짧은 소문자 | `tileX`, `sx`, `dt` |
| 상수·열거자 | 대문자 스네이크 / 접두사 | `MAP_W`, `G_WATER`, `O_LAMP` |
| 파일 스코프 함수 | `static` + PascalCase | `static float Lerp(...)` |

### 주석

- 주석은 **한국어**로, 무엇을 하는지가 아니라 **왜 그렇게 했는지**를 쓴다.
  (예: "GLuint는 부호 없음 — 실패는 반드시 0을 반환한다")
- 자명한 코드에는 주석을 달지 않는다.

---

## 4-2. Actor 와 Scene Graph

**화면에 놓이는 모든 것은 `Actor` 다.** 직접 `Renderer` 를 불러 무언가를 그리는 코드를
새로 만들지 말 것 — 액터를 만들어 씬에 붙인다.

### 구조

```
Scene (뿌리)
 ├─ TerrainActor    LAYER_TERRAIN  지면 전체 (한 액터가 보이는 타일을 다 칠한다)
 ├─ DecalActor      LAYER_DECAL    접지 그림자, 발자국
 ├─ OverlayActor    LAYER_OVERLAY  부유 입자
 ├─ props (그룹)
 │   ├─ chunk (그룹)          튜토리얼 — 청크 단위로 붙었다 떨어진다
 │   │   ├─ PropActor         나무·바위·집 …
 │   │   └─ PropActor(등불)
 │   │       ├─ EffectActor   빛무리 (자식)
 │   │       └─ EffectActor   불꽃  (자식)
 │   └─ MeshActor(모닥불/출구 문) + 자식 EffectActor
 ├─ CharacterActor  NPC / 적 / 플레이어
 └─ ItemActor       바닥의 아이템
```

### 규칙

- **부모의 변환이 자식에 누적된다.** 등불을 옮기면 불꽃도 따라간다.
  배율도 누적되므로 부모를 키우면 무리 전체가 커진다.
- **그리기 순서는 층(layer)으로 먼저 가른다.** `LAYER_OBJECT` 만 깊이(`WorldX+WorldY`)로
  정렬한다. 지면이 평면인데 같이 정렬되면 앞 타일이 인물을 덮는다 — 그래서 층을 나눴다.
- 같은 칸에서 앞뒤를 고정하려면 `depthBias` 를 쓴다.
- **그룹 액터는 `layer = -1`** 로 둔다. 그리지 않고 묶기만 한다.
- `Kill()` 은 자신과 자식 전부를 다음 정리 때 지운다. 청크가 멀어지면 그룹만 죽이면 된다.
- 지면을 타일마다 액터로 두지 않는다. 한 화면에 1000칸이 넘어 감당이 안 된다.
  타일 위의 **소품**만 액터다.
- 위치의 주인은 게임 로직이다. `CharacterActor` 와 `ItemActor` 는 `OnUpdate` 에서
  게임 데이터를 읽어 자기 자리를 맞춘다.

### 액터가 쓰는 Game 의 공개 함수

`DrawTerrainPass` · `DrawDecalPass` · `DrawObjectAt` · `DrawItemAt` · `DrawNpc` ·
`DrawEnemy` · `DrawPlayer` · `DrawMotes` · `FogAt` · `MeshTintAt` ·
`PlayerPos` / `NpcPos` / `EnemyPos` / `EnemyVisible` / `ItemPos`

`Game::Current()` 로 현재 인스턴스를 얻는다.

---

## 4-3. 프로파일링

성능 문제는 추측하지 말고 계측한다. `Profiler` 가 프레임마다 구간 시간과 카운터를 모은다.

### 조작

| 키 | 동작 |
|---|---|
| (상시) | 콘솔 한 줄에 CPU/GPU ms, 드로우콜, 액터 수, 삼각형, FPS |
| `I` | 전체 보고서를 콘솔에 출력 — **이걸 그대로 복사해 분석에 넘긴다** |
| `O` | `profile.csv` 에 프레임마다 기록 시작/중지 |
| `P` | 라이브 한 줄 출력 토글 |

### 출력 규칙

사람이 아니라 분석하는 쪽이 읽기 좋게 맞췄다.

- 키는 점으로 구분된 고정 이름: `section.render.terrain.ms`, `counter.draw_calls`
- 값에는 단위가 붙는다: `_ms`, `_pct`, `_count`
- 구간마다 `last` / `avg` / `max` / `share_pct` 를 함께 낸다 — 한 프레임의 튐에 속지 않도록
- `hint.*` 로 결론을 같이 적는다: `hint.bound=cpu|gpu|balanced`, `hint.top_section`,
  `hint.over_budget`
- `schema=gsw.profile.v1` — 형식을 바꾸면 버전을 올린다

### 계측 구간

`sim.*` — beasts / combat / items / world_stream / chunk_props / scene_update
`render.*` — visible_range / scene_collect / scene_sort / terrain / decals / objects /
overlay / hud / submit / post

### GPU 시간

`GL_TIME_ELAPSED` 타이머 쿼리를 두 개로 번갈아 쓴다. 직전 프레임 결과만 읽으므로
파이프라인이 멈추지 않는다. **CPU 병목인지 GPU 병목인지 가르는 유일한 근거**다.

### 새 코드를 넣을 때

무거울 수 있는 일을 추가하면 `PROFILE_SCOPE(PROF_...)` 를 함께 넣는다.
계측되지 않는 구간은 나중에 병목이 되어도 보이지 않는다.

---

## 5. 알려진 문제 (미해결)

우선순위 순. 고칠 때는 사용자에게 확인 방법을 함께 알려준다.

1. **셰이더 컴파일 실패가 성공으로 판정됨.** `Renderer::CompileShaders`가 실패 시 `return -1`
   하는데 반환형이 `GLuint`다. `0xFFFFFFFF`가 되어 `m_SolidRectShader > 0` 검사를 통과하고
   `IsInitialized()`가 true를 반환한다. → `return 0`으로 고칠 것.
2. **VAO가 없다.** `#version 330`을 쓰면서 VAO를 만들지 않는다. freeglut의 기본
   compatibility profile 덕에 동작하는 것이며, core profile로 바꾸면 즉시 깨진다.
3. **`glClear`가 `glClearColor`보다 먼저 호출된다** (`SimpleGame.cpp` RenderScene).
   매 프레임 이전 프레임의 색으로 지우고 있다. 배경색을 바꾸면 한 프레임 밀린다.
4. **`delete g_Renderer`가 실행되지 않는다.** `glutMainLoop()`는 반환하지 않는다.
   소멸자도 비어 있어 `glDeleteBuffers`/`glDeleteProgram`이 없다.
5. **`Idle`이 `RenderScene`을 직접 호출한다.** `glutPostRedisplay()`가 정석.
   델타 타임 개념이 아예 없어서 애니메이션을 넣으면 프레임률에 속도가 의존한다.
6. 매 드로우마다 `glGetUniformLocation`/`glGetAttribLocation` 문자열 조회 → 초기화 시 캐싱 필요.
7. `DrawSolidRect` 끝의 불필요한 `glBindFramebuffer(GL_FRAMEBUFFER, 0)`.
8. `char*` 매개변수에 문자열 리터럴 전달 (`ReadFile`, `CompileShaders`) → `const char*`로.
9. `AddShader`가 컴파일 실패를 호출자에게 알리지 않음 (로그만 출력). `glewInit()` 반환값 미확인.
10. 정점 셰이더가 `newPosition.z = 0`으로 z를 버린다. 2.5D에는 z 전달이 필요하다.

---

## 6. 아키텍처 진행 순서

오픈월드가 강제하는 제약 때문에 이 순서를 지킨다. 나중에 끼워넣기 어려운 것이 앞에 온다.

1. **좌표 변환 + 카메라** — 월드↔화면 변환 한 쌍, 카메라, 가시 범위 계산.
   카메라 없이 작성한 코드는 전부 다시 써야 하므로 최우선.
2. **텍스처 스프라이트 드로우 + 배칭** — 알파 블렌딩. 사각형만으로는 쿼터뷰를 확인할 수 없다.
   드로우 콜 하나당 사각형 하나 구조로는 타일맵을 못 버틴다 → 동적 VBO에 모아 한 번에 그린다.
3. **청크 타일맵** — 맵을 고정 크기 청크(예: 32×32)로 나눈다. 통짜 2차원 배열로 시작하면
   나중에 전면 수정이 된다. 카메라 주변 청크만 순회/렌더.
4. **프레임 루프와 입력** — 델타 타임, Update/Render 분리, 키 상태 배열(`glutKeyboardUpFunc` 필요).
5. 캐릭터 이동, AABB 충돌, 전투, 대화, 세이브/로드.

**세이브/로드는 초반 설계에 포함한다.** RPG는 게임 상태를 직렬화 가능한 형태로 유지해야 하며,
나중에 붙이려면 코드 전체를 뒤져야 한다.

---

## 7. 장비 제약

- Lenovo 82NH / i5-11300H (4C8T) / RAM 16GB (증설 불가) / MX450 **VRAM 2GB** / 2880×1800 90Hz
- **내부 렌더 해상도를 1280×800 정도로 낮추고 업스케일**하는 편이 현실적이다.
  풀 해상도로 스프라이트를 뿌리면 필레이트에서 먼저 막힌다.
- VRAM 2GB — 큰 타일셋 아틀라스를 여러 장 상주시키기 어렵다. 아틀라스 크기와 개수를 의식할 것.

---

## 8. 세계관 — 「등가의 장부」

상세 문서는 아티팩트로 관리한다. 서사 작업 시 먼저 읽을 것.

- 세계관 설정: https://claude.ai/code/artifact/4e055c6a-53e4-49d1-bbae-d7e6aa0b9473
- 메인 퀘스트 트리: https://claude.ai/code/artifact/00adda7c-c7e8-439d-b69c-48a03845a291

### 문서

- [docs/WORLD.md](docs/WORLD.md) — 세계관을 **시뮬레이션 입력**으로 정리한 데이터 명세
  (세력·직책·성향·욕구·결손 표, 초기 월드 상태)
- [docs/SIMULATION.md](docs/SIMULATION.md) — 오픈월드 시뮬레이션 설계
  (월드 시계, 효용 기반 결정, LOD 틱, 장부·결손 연쇄, 소문 전파, 구현 순서)
- [docs/REPUTATION.md](docs/REPUTATION.md) — 카르마·악명·세력 친화도
  (스탯 블록, 유효 친화도 계산, 태도 판정과 히스테리시스, 파급, 초기 상태, 구현 순서)
- [docs/MONITOR.md](docs/MONITOR.md) — 로컬 모니터와 JSON 메시지 형식 gsw.monitor.v1
  (전송, hello/snapshot 필드, 버전 규칙, 다른 월드를 붙이는 법)
- [docs/LAW.md](docs/LAW.md) — 마을 규칙, 도둑질·통금·체포·감옥·뒷돈
- [docs/CHAPTERS.md](docs/CHAPTERS.md) — 서장~종장 단서형 챕터, 선택, 대체 경로
- [docs/STORY.md](docs/STORY.md) — 이야기를 초기 조건·규칙·종료 조건으로 적은 명세
  (셈꾼의 구현 제약, 플레이어 장부 항목, 씨앗 5건, 국면 파생, 계시, 결말 5종)

아티팩트(세계관 초안, 퀘스트 트리)는 참고용이다. **퀘스트 트리의 3막 구조는
고정 줄거리가 아니라 가능한 전개의 예시로만 본다** — 실제 진행은 시뮬레이션이 만든다.

### 요약

중세 판타지, 다크한 분위기에 건조한 관료주의 유머. 핵심 주제는 **생명의 신비와 죽음의 의미**이며,
등가교환을 큰 축으로 삼는다 (강철의 연금술사에서 뼈대만, 코스믹 호러에서 축만 차용 —
원작 고유 요소는 쓰지 않는다).

- **값** — 무엇을 얻으려면 같은 무게를 내놓아야 한다. 지불은 가능하나 **산정은 인간이 못 한다.**
- **셈꾼** — 값을 산정하는 미지의 존재. 악의 없음, 협상 불가. 끝까지 보스로 등장시키지 않는다.
- **결손** — 값이 치러질 때 무엇이 빠져나갈지 고를 수 없다. 지불자가 아니라 지불자와
  이어진 세계가 나눠 낸다. 게임의 공포·수집물·시스템이 모두 여기서 나온다.
- **환산 길드** — 값을 미리 계산해준다고 주장하는 관료 조직. 유머의 유일한 원천.
- 3막 반전: 최초로 되살려진 것은 사람이 아니라 **세계 자체**. 결손은 분할 납부이며
  셈꾼은 추심원이었다.

### 스토리 방침 — 정해진 미래 없음

시작 시 월드 상태와 각 인물의 성향·직책은 **고정**이다. 플레이가 시작되면 NPC들은
월드 시간에 따라 스스로 판단해 움직이고, 플레이어의 개입은 결과를 바꿀 수도 바꾸지
않을 수도 있다. 예약된 사건이나 플레이어 전용 분기 플래그를 두지 않는다.
상세는 [docs/SIMULATION.md](docs/SIMULATION.md).

### 톤 규칙

**유머는 인간 쪽에만 둔다. 셈꾼이 등장하는 장면에서는 유머·UI·음악이 전부 사라진다.**
이 분리를 지키지 않으면 다크 판타지가 무너진다.

### 세계관 ↔ 시스템 접점

- 능력 사용에 값이 붙는다 (마나 바 없음). 무엇이 빠져나갈지 사용 시점에 알 수 없다.
- 결손은 영구 누적 디버프이자 서사. **렌더러 차원에서 구현 가능한 종류**로 설계한다
  (화면에서 특정 색이 사라짐, 지도 일부가 지워짐 등).
- 오픈월드 탐험 보상 = 장부 페이지. 넓은 맵 문제를 서사로 흡수한다.
- 퀘스트 로그가 세계관 안의 물건이다 (플레이어는 기억되지 않으므로 전부 적어야 한다).

---

## 9. 범위에 대한 경고

오픈월드 RPG는 한 학기 개인 과제로 완주 불가능한 규모다. 목표는
**"오픈월드 RPG의 수직 슬라이스"** — 좁지만 끝까지 완성된 조각이며, 넓힐 수 있는 구조를
증명하되 실제로 넓히지는 않는다.

**최소 성립 조건**: 프롤로그 P2("누구세요?")와 3막 C3(셈꾼의 응답) 두 장면이 완성돼 있으면
세계관·시스템·톤을 전부 보여줄 수 있다. 학기말에 전체를 못 채워도 프로젝트는 성립한다.

범위를 늘리는 제안을 받으면, 이 안전선을 먼저 짚어줄 것.

---

## 6-1. 첫 레벨 (Level 1)

`Level` 은 튜토리얼의 무한 청크와 달리 **116x116 유한 맵**이며, 씨앗으로 매번 새로 만든다.

- 지형 생성 후 **연결성 보정**을 반드시 거친다 (`Level::EnsureConnected`).
  BFS 로 연결 성분을 세고, 큰 조각은 본체까지 통로를 뚫고, 10칸 미만의 자잘한 조각은
  바위로 덮어 아예 없앤다. 걸어서 닿지 못하는 영역을 남기지 않는 것이 규칙이다.
- 진입은 촌장 보고 시 자동, 또는 개발 중에는 숫자 `9` 키.

### 모델 캐시

`MeshLibrary` 가 `Cache/models.bin` 에 정점을 굳혀 저장한다.
모델 모양을 바꾸면 `Mesh.cpp` 의 `CACHE_VERSION` 을 올려야 옛 캐시가 버려진다.
캐시를 지우고 다시 실행하면 새로 만들어진다.

### 낚시

`GameFish.cpp` · `Fish.h`. R 로 던지고, 물속 그림자가 찌를 툭툭 건드리다 덥석 물면 R(챔질).
힘(`fight`) 0.3 이상은 릴 감기 — R 누르면 감기고 긴장이 오른다, 날뛸 때 놓아 준다.
L 수첩: 도감 14종(연못·호수·늪 × 낮·밤), 가방 20칸에서 1 먹기 · 2 팔기(어부·여관·행상) · 3 선물(호감).
귀한 물고기(가중치 2 이하)는 `SimWorld::PlayerDeed` 로 소문이 된다.

### 전투와 펫

J 를 누르고 있는 동안 창으로 찌른다 (`Game::SpearUpdate`, 사거리 2.1타일, 짐승 둘까지 관통). 총알은 쓰지 않는다.
`GamePet.cpp` · `Pet.h` — 체력 3할 이하로 지친 짐승에게 Q(밧줄)로 포획. 한 마리 동행, 나머지는 마을 사육장(최대 12).
사육장은 `World::PlaceRanches` 가 마을마다 빈 땅을 찾아 울타리를 두른다. 문 앞 짐승지기(E)에게 사고·팔고·데려가고·맡긴다.
사람 리그에 spear_thrust · fish_cast · fish_hold · fish_reel · fish_lift · throw_rope 클립이 있으면 자동으로 쓴다 (없으면 attack·idle).

### 주민의 낚시·사냥

`SimWorld` 의 GOAL_FISH · GOAL_HUNT. 주민마다 fishLike/fishSkill, huntLike/huntSkill (0..1, `SetHobbies`) —
like 0 이면 하지 않는다. 낚시는 규율, 사냥은 용기가 높을수록 즐기고 잘한다. 어부·사냥꾼은 일로 한다.
낚시 자리는 `FindFishSpots` 가 마을 격자 안 물가에서 미리 찾는다. 잡은 물고기는 들고 집으로 가져가 내려놓는다(돈·허기).
들고 가는 동안 플레이어가 치면 반쯤, 죽이면 모두 빼앗는다(`RobFish`). 도둑 주민도 물고기를 노린다.
길들인 짐승(pet)은 주인을 따라다니고 싸울 때 피해를 보탠다.

### 3D 모델

`Resource/` 의 glb 를 `Resource/_tools/export_engine.py` 가 `SimpleGame/Models/models.gpk` 하나로 굳힌다
(표준 파이썬만, `python export_engine.py`). 리소스를 고치면 이 스크립트를 다시 돌린다.
1타일 = 2m. `Renderer::DrawModel` 은 월드 좌표를 받아 셰이더(`Model.vs`)가 같은 쿼터뷰 식으로 투영한다.
앞뒤는 지금처럼 액터 정렬이 정하고, 깊이 버퍼는 액터마다 한 칸(`BeginSlice`)씩 받아 모델 안의 가림만 푼다.
파일이 없으면 예전 2D 도형으로 그린다.

### 셰이더 효과

불꽃·물결·빛무리는 `Shaders/Fx.fs` 의 프래그먼트 셰이더가 그린다.
`Renderer::FxQuad(mode, ...)` 의 mode 는 0 불꽃 / 1 물결 / 2 빛무리.
물은 UV 로 **월드 좌표**를 넘겨 타일 경계가 드러나지 않게 한다.

### 조작 (레벨 1)

WASD 이동 · Shift 달리기 · Space 공격 · E 상호작용 · C 능력창 · 1/2/3 스탯 분배 · Tab 장부
