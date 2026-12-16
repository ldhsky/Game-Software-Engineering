#pragma once

#include <unordered_map>
#include <unordered_set>

// 청크 단위로 필요할 때 생성하는 무한 절차적 월드.
// 원점 주변이 마을(수작업 배치), 그 밖은 절차 생성.
const int CHUNK = 32;

// 마을 반지름(타일). 울타리는 이 반지름 바로 안쪽에 둥글게 선다.
const int VILLAGE_R = 28;

// 짐승이 들어오지 못하는 마을 안쪽 반지름. 광장과 큰 건물이 이 안에 있다.
const float VILLAGE_SAFE_R = 12.5f;

// 마을 수와 성문 반지름 (성문은 울타리 바로 안쪽, 길 위)
const int VILLAGE_MAX = 5;
const int VILLAGE_GATE_R = 26;

enum Ground : unsigned char
{
	G_GRASS = 0,
	G_DIRT,
	G_PATH,
	G_PLAZA,
	G_WATER,
	G_SHORE,
	G_MARSH
};

enum Obj : unsigned char
{
	O_NONE = 0,
	O_TREE,
	O_PINE,
	O_HOUSE,
	O_FENCE,
	O_WELL,
	O_ROCK,
	O_TUFT,
	O_FLOWER,
	O_REED,
	O_STUMP,
	O_LAMP,
	O_RUIN,
	O_CRATE,
	O_DECO		// 건물 둘레의 살림살이. 어떤 물건인지는 변주값(V)에 든 번호 — World_DecoName
};

// 살림살이 번호 → 모델 이름. 막히는 것(통·모루 …)과 지나갈 수 있는 것(양동이·연장 …)이 있다
int World_DecoCount();
const char* World_DecoName(int id);
bool World_DecoSolid(int id);

struct Chunk
{
	int cx, cy;
	unsigned char g[CHUNK * CHUNK];
	unsigned char o[CHUNK * CHUNK];
	unsigned char v[CHUNK * CHUNK];	  // 변주값 (색·크기 흔들림)
};

struct Npc
{
	float hx, hy;
	const char* name;	// 표시 이름 (한글)
	const char* const* lines;
	int lineCount;
	int recordId;	// 0..2 마을 결손 기록, -1 아님
	bool isElder;
	float phase;
	float r, g, b;
	unsigned char build;   // 0 마름 1 보통 2 다부짐
	unsigned char hat;	   // 0 없음 1 두건 2 챙모자 3 후드
	bool child;
};

// 수작업으로 쓴 주민 수. 나머지 주민은 SimWorld 가 시드로 만든다.
const int NPC_COUNT = 18;
const int FIELD_RECORD_COUNT = 8;

class World
{
public:
	void Init();
	~World();

	void EnsureAround(float wx, float wy, int radiusChunks);

	unsigned char G(int wx, int wy);
	unsigned char O(int wx, int wy);
	unsigned char V(int wx, int wy);
	bool Blocked(int wx, int wy);

	bool TakeRuin(int wx, int wy, int* recordIdx);

	int LoadedChunks() const { return (int)m_Map.size(); }

	// 사육장 — 마을마다 하나. 울타리 안쪽 칸 (x0, y0)-(x1, y1), 문 칸 (gx, gy),
	// 짐승지기가 서는 문 밖 칸 (kx, ky). 모두 월드 타일
	struct Ranch
	{
		bool ok;
		int x0, y0, x1, y1;
		int gx, gy;
		int kx, ky;
	};

	const Ranch& RanchOf(int v) const { return m_Ranch[(v >= 0 && v < VILLAGE_MAX) ? v : 0]; }

	// 사육장 울타리 칸이면 놓는 방향 — 1 가로(x), 2 세로(y), 아니면 0
	int RanchFence(int wx, int wy) const;

	Npc npcs[NPC_COUNT];

	static const int START_X = 0;
	static const int START_Y = 4;

private:
	Chunk* Get(int cx, int cy);
	Chunk* Generate(int cx, int cy);
	void ApplyVillage(Chunk* c, int v);
	void PlaceRanches();
	bool RanchFits(int v, int x0, int y0, int x1, int y1);
	void StampRanch(Chunk* c, int v);

	Ranch m_Ranch[VILLAGE_MAX] = {};

	std::unordered_map<long long, Chunk*> m_Map;
	std::unordered_set<long long> m_Taken;
	// 직전 조회 청크 — 인접 타일 조회가 대부분이라 해시 탐색을 거의 없앤다
	Chunk* m_Last = 0;
	int m_LastCX = 0, m_LastCY = 0;
};

/* ---------- 마을 배치 — 시뮬레이션이 목적지로 쓴다 ---------- */

enum PlaceKind
{
	PL_PLAZA = 0,
	PL_INN,
	PL_CHURCH,
	PL_GUILD,
	PL_SMITHY,
	PL_MILL,
	PL_ELDER_HOUSE,
	PL_FIELD,
	PL_LAKE,
	PL_WOODYARD,
	PL_PASTURE,
	PL_MINE,
	PL_WELL,
	PL_JAIL,
	PL_FOREST,	 // 울타리 밖 숲. 위치는 쓰는 쪽이 고른다
	PL_HOME,	 // 자기 집. 에이전트마다 다르다
	PL_COUNT
};

struct Place
{
	const char* name;
	float x, y;
	float radius;	// 이 반경 안의 빈 타일 아무 데나
};

// 2x2 건물. (x, y) 가 최소 꼭짓점이다.
struct Building
{
	int x, y;
	int place;	 // PL_HOME 이면 살림집
	const char* name;
};

// 시작 마을의 장소 (이야기가 쓴다)
const Place& World_Place(int kind);

// 마을 v 의 장소 — 월드 좌표. 그 마을에 없는 장소면 false (숲·집은 늘 false)
bool World_VillagePlace(int v, int kind, Place* out);

// 건물 — 월드 좌표. 시작 마을의 건물이 앞에 온다
int World_BuildingCount();
const Building& World_Building(int i);
int World_BuildingVillage(int i);

// (x, y) 가 건물의 최소 꼭짓점이면 그 건물 번호, 아니면 -1 — 2×2 건물을 한 번만 그리기 위해
int World_BuildingAt(int x, int y);

// 아무도 살지 않는 집 (2장 단서). 주민 배정에서 빠진다.
int World_EmptyHouse();

// 마을. 0 이 시작 마을, 나머지는 큰길 끝에 있다 (docs/WORLD.md 마을 절).
struct Village
{
	const char* key;   // 기계용 id
	const char* name;
	float x, y;
	float radius;
};

int World_VillageCount();
const Village& World_Village(int i);

// (x, y) 가 마을 울타리 근처 안이면 그 마을, 아니면 -1
int World_VillageAt(float x, float y);
int World_NearestVillage(float x, float y);

// 마을의 밭 — 월드 타일 사각형 (양 끝 포함). 밭이 없는 마을이면 false
bool World_VillageField(int v, int* x0, int* y0, int* x1, int* y1);

// 어느 마을이든 짐승이 들어오지 못하는 안쪽인가
bool World_InSafeZone(float x, float y);

// 성문 — k: 0 북 1 남 2 동 3 서
void World_Gate(int v, int k, float* x, float* y);

// 시작 마을에서 본 방향 — 그쪽 성문 번호. 시작 마을은 -1
int World_VillageDir(int v);

const char* const* World_ElderIntro(int* count);
const char* const* World_ElderDone(int* count);
const char* World_FieldRecord(int idx);
int World_RoadY(int wx);
int World_RoadX(int wy);
float World_GroundTone(float x, float y);
float World_Detail(float x, float y);
