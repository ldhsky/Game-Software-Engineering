#include "stdafx.h"
#include "World.h"

#include <cmath>
#include <cstdlib>

/* ---------- 노이즈 ---------- */

static unsigned int Hash3(int x, int y, int s)
{
	unsigned int h = (unsigned int)(x * 374761393 + y * 668265263 + s * 1442695041);
	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

static float Rand01(int x, int y, int s)
{
	return (Hash3(x, y, s) & 0xFFFFFF) / 16777215.f;
}

static float Smooth(float t)
{
	return t * t * (3.f - 2.f * t);
}

static float Noise(float x, float y, int s)
{
	int xi = (int)floorf(x), yi = (int)floorf(y);
	float tx = Smooth(x - xi), ty = Smooth(y - yi);
	float a = Rand01(xi, yi, s), b = Rand01(xi + 1, yi, s);
	float c = Rand01(xi, yi + 1, s), d = Rand01(xi + 1, yi + 1, s);
	return (a + (b - a) * tx) * (1.f - ty) + (c + (d - c) * tx) * ty;
}

static float FBM(float x, float y, int s)
{
	return Noise(x, y, s) * 0.55f + Noise(x * 2.1f, y * 2.1f, s + 31) * 0.30f +
		   Noise(x * 4.3f, y * 4.3f, s + 67) * 0.15f;
}

// 타일 경계를 넘어 이어지는 부드러운 색 변주 — 정점 색으로 사용해 모자이크감을 없앤다
float World_GroundTone(float x, float y)
{
	return FBM(x * 0.085f, y * 0.085f, 201);
}

float World_Detail(float x, float y)
{
	return FBM(x * 0.34f, y * 0.34f, 307);
}

/* ---------- 길 ---------- */

// 길은 완만하게 휜다 — 따라가면 계속 새 지역이 나온다.
int World_RoadY(int wx)
{
	return (int)roundf(sinf(wx * 0.055f) * 4.f + sinf(wx * 0.017f) * 7.f);
}

int World_RoadX(int wy)
{
	return (int)roundf(sinf(wy * 0.048f) * 5.f);
}

/* ---------- 대사 ---------- */

static const char* L_ELDER_INTRO[] = {
	"처음 보는 얼굴이군. 길드에서 왔소?",
	"…이상하지. 자네를 본 적이 없는데 낯설지가 않아.",
	"요 며칠 마을이 조용해. 조용한 게 아니라, 뭔가 빠져 있어.",
	"세 사람을 만나보게. 호숫가의 어부, 동쪽 숲의 나무꾼, 우물가 아이.",
	"무엇이 빠졌는지 적어서 가져오면 접수해 주지. 규정이니까.",
};

static const char* L_ELDER_DONE[] = {
	"세 건… 전부 같은 날이었군.",
	"우리 마을이 무언가를 얻었다는 뜻이야. 아무도 그게 뭔지 기억하지 못하고.",
	"자네 이름을 접수 서류에 적어야 하는데.",
	"…자네, 이름이 뭐였지?",
};

static const char* L_FISHER[] = {
	"오늘도 안 보입니다.",
	"호수요. 저 앞에 있는 거 아는데, 눈에 안 들어와요.",
	"물소리는 들려요. 그물도 던져요. 그런데 물이 안 보입니다.",
	"아들은 돌아왔는데. 어디서 빠졌는지는 이제 모르겠고.",
};

static const char* L_WOODSMAN[] = {
	"손이 도구를 기억하지 못합니다.",
	"도끼를 쥐면 매번 처음 쥐는 것 같아요. 20년을 썼는데.",
	"나무는 넘어갑니다. 다만 어떻게 넘겼는지 남지 않아요.",
};

static const char* L_CHILD[] = {
	"내 그림자 못 봤어요?",
	"어제까지 있었는데, 오늘 아침엔 없어요.",
	"엄마는 원래 없었다고 해요. 근데 나는 기억나요.",
};

static const char* L_SMITH[] = {
	"길드 사람은 값을 안 냅니까? 나는 냅니다. 매달.",
	"환산표대로 냈는데 표가 틀렸다더군. 환불은 규정에 없다고.",
};

static const char* L_PEDDLER[] = {
	"최신판 환산표! 작년 것보다 12퍼센트 정확합니다!",
	"뭐가 12퍼센트냐고요? 그건 표 뒷장에 있습니다. 뒷장은 별매입니다.",
	"손님, 값을 모르고 거래하는 것보다는 틀린 표라도 있는 게 낫지 않습니까?",
};

static const char* L_PRIEST[] = {
	"죽음은 신의 영역이오. 값을 매길 수 없소.",
	"…우리가 하는 건 다릅니다. 그건 기적이라고 부르지요.",
};

static const char* L_GUARD[] = {
	"길을 벗어나지 마시오. 벗어나도 막지는 않겠지만.",
	"들어간 사람이 뭔가를 두고 나와서 그렇소. 본인은 모르고.",
};

static const char* L_SCRIBE[] = {
	"길에서 장부 조각을 보면 주워 오시오. 값이야 안 나가지만.",
	"누군가 적어둔 것이 남아 있다면, 그건 아직 정산되지 않은 겁니다.",
};

static const char* L_MILLER[] = {
	"작년과 같은 양이 나왔습니다. 씨를 반만 뿌렸는데도.",
	"길드에 신고했더니 '이득은 접수 대상이 아니다'라더군요.",
};

static const char* L_WASHER[] = {
	"이 옷의 주인이 누구였는지 아무도 몰라요.",
	"빨래는 계속 나옵니다. 입는 사람은 줄었는데.",
};

static const char* L_CRONE[] = {
	"나는 세 번 값을 치렀소.",
	"세 번 다 무엇을 냈는지 몰라. 그래서 아직 살아 있는 거겠지.",
	"젊은이, 자네도 이미 냈군. 눈이 그렇게 생겼어.",
};

static const char* L_HUNTER[] = {
	"숲에 늑대가 늘었소. 사람을 겁내지 않아.",
	"겁낼 것을 기억하지 못하는 거요. 그것도 빠져나간 거지.",
};

static const char* L_INNKEEP[] = {
	"방은 있습니다. 손님이 줄었으니.",
	"이름을 장부에 적어주십시오. …적을 수 있으면.",
};

static const char* L_SHEPHERD[] = {
	"양이 스물여섯 마리였는데 지금도 스물여섯이에요.",
	"어제 두 마리가 죽었는데도요. 세면 항상 스물여섯이에요.",
};

static const char* L_MINER[] = {
	"갱도 아래에 글자가 새겨져 있소. 우리 글이 아니오.",
	"읽으면 잊습니다. 그래서 매일 다시 읽으러 갑니다.",
};

static const char* L_COPYIST[] = {
	"환산표를 베끼는 일을 합니다. 틀린 것을 그대로 베끼죠.",
	"고치면 원본과 달라지니까요. 규정입니다.",
	"…가끔은 원본이 밤새 스스로 바뀝니다.",
};

static const char* L_WANDERER[] = {
	"길을 따라가면 마을이 또 나옵니다. 아마도.",
	"나는 어디서 왔는지 기억하지 못해요. 값은 아직 치르지 않았는데.",
	"장부 조각을 보면 주우십시오. 그게 누군가 남긴 전부입니다.",
};

static const char* FIELD_RECORDS[FIELD_RECORD_COUNT] = {
	"[장부 조각] 대장간 아들을 되찾았다. 이후 그 집 쇠는 식지 않는다.",
	"[장부 조각] 눈먼 노파가 앞을 보게 되었다. 마을의 우물이 마른 날이다.",
	"[장부 조각] 이 다리는 두 번 놓였다. 두 번째 것을 아무도 건너지 않는다.",
	"[장부 조각] 어느 사냥꾼이 개를 되살렸다. 개는 그를 따르지 않는다.",
	"[장부 조각] 세 자매가 하나를 되찾았다. 이제 둘은 서로를 모른다.",
	"[장부 조각] 이 밭은 매년 같은 양을 낸다. 씨를 뿌리지 않아도.",
	"[장부 조각] 한 사내가 자기 죽음을 미뤘다. 마을의 시계가 모두 멈췄다.",
	"[장부 조각] 여기 적힌 값은 지워져 있다. 먹칠은 은폐가 아니라 보호였다.",
};

const char* const* World_ElderIntro(int* c)
{
	*c = 5;
	return L_ELDER_INTRO;
}

const char* const* World_ElderDone(int* c)
{
	*c = 4;
	return L_ELDER_DONE;
}

const char* World_FieldRecord(int i)
{
	if (i < 0 || i >= FIELD_RECORD_COUNT) i = 0;
	return FIELD_RECORDS[i];
}

/* ---------- 마을 ---------- */

// 호수 (수작업 배치 — 어부의 결손 장소)
static const float LAKE_X = -18.f, LAKE_Y = 16.f, LAKE_R = 6.8f;

// 건물 배치. 길·호수·밭·울타리와 겹치지 않는 자리를 골라 두었다.
static const Building BUILDINGS[] = {
	{ -12, -10, PL_INN, "여관" },
	{ 9, -11, PL_GUILD, "길드 지부" },
	{ -2, -19, PL_CHURCH, "교회" },
	{ -12, 1, PL_SMITHY, "대장간" },
	{ 15, 9, PL_MILL, "방앗간" },
	{ 3, -9, PL_ELDER_HOUSE, "촌장 집" },
	{ 13, -1, PL_JAIL, "감옥" },

	{ -21, -9, PL_HOME, 0 },
	{ -19, -13, PL_HOME, 0 },
	{ -13, -20, PL_HOME, 0 },
	{ -7, -23, PL_HOME, 0 },
	{ 6, -22, PL_HOME, 0 },
	{ 14, -18, PL_HOME, 0 },
	{ 20, -12, PL_HOME, 0 },
	{ 22, -3, PL_HOME, 0 },
	{ 23, 2, PL_HOME, 0 },
	{ -9, 8, PL_HOME, 0 },
	{ 1, 12, PL_HOME, 0 },
	{ -2, 16, PL_HOME, 0 },
	{ 6, 11, PL_HOME, 0 },
	{ -16, 5, PL_HOME, 0 },
	{ 8, -4, PL_HOME, 0 },
	{ -8, -6, PL_HOME, 0 },
	{ -24, -2, PL_HOME, 0 },
};

static const int BUILDING_COUNT = (int)(sizeof(BUILDINGS) / sizeof(BUILDINGS[0]));

// 장소 표 — 순서는 PlaceKind 와 같다. 건물 장소는 문 앞을 가리킨다.
static const Place PLACES[PL_COUNT] = {
	{ "광장", 0.f, 0.f, 4.f },
	{ "여관", -11.f, -7.6f, 1.2f },
	{ "교회", -1.f, -16.6f, 1.2f },
	{ "길드 지부", 10.f, -8.6f, 1.2f },
	{ "대장간", -11.f, 3.4f, 1.2f },
	{ "방앗간", 16.f, 11.4f, 1.2f },
	{ "촌장 집", 4.f, -6.6f, 1.0f },
	{ "밭", 14.5f, 17.5f, 5.f },
	{ "호숫가", -10.6f, 15.f, 2.6f },
	{ "나무 야적장", 20.5f, 11.5f, 1.8f },
	{ "목초지", -5.f, 21.f, 2.6f },
	{ "갱도", 29.f, -12.f, 1.5f },
	{ "우물", 4.f, 4.2f, 1.0f },
	{ "감옥", 14.f, 1.f, 1.0f },
	{ "숲", 0.f, 0.f, 0.f },
	{ "집", 0.f, 0.f, 0.f },
};

const Place& World_Place(int kind)
{
	if (kind < 0 || kind >= PL_COUNT) kind = PL_PLAZA;

	return PLACES[kind];
}

int World_BuildingCount()
{
	return BUILDING_COUNT;
}

static const Village VILLAGES[] = {
	{ "start", "시작 마을", 0.f, 0.f, (float)VILLAGE_R },
};

int World_VillageCount()
{
	return (int)(sizeof(VILLAGES) / sizeof(VILLAGES[0]));
}

const Village& World_Village(int i)
{
	if (i < 0 || i >= World_VillageCount()) i = 0;

	return VILLAGES[i];
}

int World_EmptyHouse()
{
	// 서쪽 끝, 호숫가에 가장 가까운 살림집
	return BUILDING_COUNT - 1;
}

const Building& World_Building(int i)
{
	if (i < 0 || i >= BUILDING_COUNT) i = 0;

	return BUILDINGS[i];
}

static bool InVillage(int wx, int wy)
{
	return (wx > -VILLAGE_R && wx < VILLAGE_R && wy > -VILLAGE_R && wy < VILLAGE_R);
}

/* ---------- 생성 ---------- */

void World::Init()
{
	int i = 0;
	//              x       y      이름         대사        수  기록 촌장  위상  색(r,g,b) 체격 모자 아이
	npcs[i++] = { 0.0f, -2.5f, "촌장", 0, 0, -1, true, 0.0f, 0.62f, 0.50f, 0.34f, 1, 2, false };
	npcs[i++] = { -11.0f, 10.5f, "어부", L_FISHER, 4, 0, false, 1.1f, 0.30f, 0.42f, 0.46f, 1, 1, false };
	npcs[i++] = { 12.0f, 7.0f, "나무꾼", L_WOODSMAN, 3, 1, false, 2.3f, 0.40f, 0.30f, 0.20f, 2, 1, false };
	npcs[i++] = { 3.4f, 1.2f, "아이", L_CHILD, 3, 2, false, 0.7f, 0.52f, 0.46f, 0.30f, 0, 0, true };
	npcs[i++] = { -4.2f, 0.4f, "대장장이", L_SMITH, 2, -1, false, 3.1f, 0.34f, 0.24f, 0.20f, 2, 1, false };
	npcs[i++] = { 1.8f, -1.4f, "행상인", L_PEDDLER, 3, -1, false, 1.7f, 0.46f, 0.34f, 0.16f, 1, 2, false };
	npcs[i++] = { -1.6f, 2.8f, "사제", L_PRIEST, 2, -1, false, 2.7f, 0.30f, 0.30f, 0.36f, 1, 3, false };
	npcs[i++] = { 0.6f, -6.2f, "순찰병", L_GUARD, 2, -1, false, 0.4f, 0.22f, 0.26f, 0.28f, 2, 0, false };
	npcs[i++] = { -2.4f, -3.2f, "서기", L_SCRIBE, 2, -1, false, 2.1f, 0.32f, 0.28f, 0.40f, 0, 3, false };
	npcs[i++] = { 5.6f, 3.4f, "방앗간 주인", L_MILLER, 2, -1, false, 1.3f, 0.44f, 0.40f, 0.30f, 2, 1, false };
	npcs[i++] = {
		-7.4f, 6.2f, "빨래하는 여인", L_WASHER, 2, -1, false, 2.9f, 0.36f, 0.32f, 0.40f, 0, 1, false
	};
	npcs[i++] = { 2.2f, 5.8f, "노파", L_CRONE, 3, -1, false, 0.9f, 0.26f, 0.24f, 0.26f, 0, 1, false };
	npcs[i++] = { 6.8f, -4.6f, "사냥꾼", L_HUNTER, 2, -1, false, 3.6f, 0.28f, 0.30f, 0.22f, 1, 3, false };
	npcs[i++] = {
		-5.8f, -5.4f, "여관 주인", L_INNKEEP, 2, -1, false, 1.9f, 0.42f, 0.28f, 0.22f, 2, 0, false
	};
	npcs[i++] = { -9.2f, 1.6f, "목동", L_SHEPHERD, 2, -1, false, 2.5f, 0.34f, 0.38f, 0.26f, 0, 2, true };
	npcs[i++] = { 9.4f, 1.2f, "광부", L_MINER, 2, -1, false, 0.2f, 0.24f, 0.24f, 0.26f, 2, 2, false };
	npcs[i++] = { -3.0f, 8.4f, "필경사", L_COPYIST, 3, -1, false, 3.3f, 0.30f, 0.26f, 0.34f, 0, 0, false };
	npcs[i++] = { 8.2f, -8.6f, "떠돌이", L_WANDERER, 3, -1, false, 1.5f, 0.26f, 0.22f, 0.24f, 1, 3, false };
}

World::~World()
{
	for (std::unordered_map<long long, Chunk*>::iterator it = m_Map.begin(); it != m_Map.end(); ++it)
		delete it->second;
	m_Map.clear();
	m_Last = 0;
}

static long long Key(int cx, int cy)
{
	return ((long long)(unsigned int)cx << 32) | (unsigned int)cy;
}

Chunk* World::Get(int cx, int cy)
{
	if (m_Last && m_LastCX == cx && m_LastCY == cy) return m_Last;
	std::unordered_map<long long, Chunk*>::iterator it = m_Map.find(Key(cx, cy));
	Chunk* c = (it != m_Map.end()) ? it->second : Generate(cx, cy);
	m_Last = c;
	m_LastCX = cx;
	m_LastCY = cy;
	return c;
}

Chunk* World::Generate(int cx, int cy)
{
	Chunk* c = new Chunk();
	c->cx = cx;
	c->cy = cy;

	for (int ly = 0; ly < CHUNK; ++ly)
	{
		for (int lx = 0; lx < CHUNK; ++lx)
		{
			int wx = cx * CHUNK + lx;
			int wy = cy * CHUNK + ly;
			int idx = ly * CHUNK + lx;

			float e = FBM(wx * 0.030f, wy * 0.030f, 11);
			float m = FBM(wx * 0.046f, wy * 0.046f, 71);

			// 수작업 호수
			float ld = sqrtf((wx - LAKE_X) * (wx - LAKE_X) + (wy - LAKE_Y) * (wy - LAKE_Y));
			float lw = Rand01(wx, wy, 5) * 0.9f;

			unsigned char g = G_GRASS, o = O_NONE;

			if (ld < LAKE_R + lw)
				g = G_WATER;
			else if (ld < LAKE_R + 1.4f + lw)
				g = G_SHORE;
			else if (e < 0.335f)
				g = G_WATER;
			else if (e < 0.375f)
				g = G_SHORE;
			else if (m > 0.68f && e < 0.47f)
				g = G_MARSH;

			// 길
			bool road = false;
			if (wy == World_RoadY(wx) || wy == World_RoadY(wx) + 1) road = true;
			if (wx == World_RoadX(wy) || wx == World_RoadX(wy) + 1) road = true;

			if (road && g != G_WATER)
			{
				g = G_PATH;
			}

			// 오브젝트
			if (g == G_GRASS || g == G_MARSH)
			{
				float dens = (m - 0.36f) * 1.9f;
				if (dens < 0.f) dens = 0.f;
				if (dens > 0.82f) dens = 0.82f;
				float rr = Rand01(wx, wy, 13);
				if (!road && rr < dens)
					o = (Rand01(wx, wy, 19) < 0.35f) ? O_PINE : O_TREE;
				else if (!road && rr < dens + 0.05f)
					o = O_ROCK;
				else if (!road && rr > 0.93f)
					o = O_TUFT;
				else if (!road && rr > 0.90f)
					o = O_FLOWER;
				else if (g == G_MARSH && rr > 0.72f)
					o = O_REED;
			}
			else if (g == G_SHORE)
			{
				if (Rand01(wx, wy, 23) > 0.80f) o = O_REED;
			}

			// 길가 등불 — 마을에서 뻗어 나가며 점점 드물어진다
			if (g == G_PATH && (wx % 9 == 0) && Rand01(wx, wy, 41) > 0.35f)
			{
				int dist = abs(wx) + abs(wy);
				if (dist < 90 && wy == World_RoadY(wx)) o = O_LAMP;
			}

			// 유적 — 장부 조각
			if (!InVillage(wx, wy) && g != G_WATER && o == O_NONE)
			{
				if (Hash3(wx, wy, 907) % 1300 == 0) o = O_RUIN;
			}

			c->g[idx] = g;
			c->o[idx] = o;
			c->v[idx] = (unsigned char)(Hash3(wx, wy, 3) & 0xFF);
		}
	}

	// 마을 영역과 겹치면 덮어쓴다
	int x0 = cx * CHUNK, y0 = cy * CHUNK;
	if (x0 < VILLAGE_R + 4 && x0 + CHUNK > -VILLAGE_R - 4 && y0 < VILLAGE_R + 4 &&
		y0 + CHUNK > -VILLAGE_R - 4)
		ApplyVillage(c);

	m_Map[Key(cx, cy)] = c;
	return c;
}

void World::ApplyVillage(Chunk* c)
{
	for (int ly = 0; ly < CHUNK; ++ly)
	{
		for (int lx = 0; lx < CHUNK; ++lx)
		{
			int wx = c->cx * CHUNK + lx, wy = c->cy * CHUNK + ly;
			int idx = ly * CHUNK + lx;

			// 갱도와 거기까지 가는 오솔길 — 울타리 밖이라 따로 걷어 낸다
			bool mine = (wx >= 27 && wx <= 31 && wy >= -14 && wy <= -10);
			bool trail = (wx >= 28 && wx <= 29 && wy >= -12 && wy <= 7);

			if (mine || trail)
			{
				if (c->g[idx] != G_WATER)
				{
					c->g[idx] = trail ? G_PATH : G_DIRT;
					c->o[idx] = O_NONE;
				}

				if (mine && (wx == 27 || wx == 31) && Rand01(wx, wy, 61) > 0.35f) c->o[idx] = O_ROCK;
				if (mine && wx == 30 && wy == -10) c->o[idx] = O_CRATE;
				continue;
			}

			if (!InVillage(wx, wy)) continue;

			float d = sqrtf((float)(wx * wx + wy * wy));

			// 마을 안의 나무·바위는 걷어낸다 (호수는 남긴다)
			if (c->g[idx] != G_WATER && c->g[idx] != G_SHORE)
			{
				if (c->o[idx] == O_TREE || c->o[idx] == O_PINE || c->o[idx] == O_ROCK || c->o[idx] == O_RUIN)
					c->o[idx] = (Rand01(wx, wy, 77) > 0.85f) ? O_TUFT : O_NONE;

				if (c->g[idx] == G_MARSH) c->g[idx] = G_GRASS;
			}

			// 광장
			if (wx >= -5 && wx <= 5 && wy >= -5 && wy <= 5)
			{
				c->g[idx] = G_PLAZA;
				c->o[idx] = O_NONE;
			}
			// 흙 마당
			else if (d < 20.f && c->g[idx] == G_GRASS && Rand01(wx, wy, 91) > 0.58f)
				c->g[idx] = G_DIRT;

			// 밭 — 이랑과 고랑이 번갈아 난다
			if (wx >= 8 && wx <= 21 && wy >= 14 && wy <= 21 && c->g[idx] != G_WATER)
			{
				c->g[idx] = G_DIRT;
				c->o[idx] = (wy % 2 == 0) ? O_TUFT : O_NONE;
			}

			// 목초지
			if (wx >= -8 && wx <= -2 && wy >= 19 && wy <= 23 && c->g[idx] == G_GRASS)
				c->o[idx] = (Rand01(wx, wy, 93) > 0.7f) ? O_FLOWER : O_NONE;

			// 울타리
			if (d > (float)VILLAGE_R - 1.6f && d < (float)VILLAGE_R - 0.4f && c->g[idx] != G_WATER &&
				c->g[idx] != G_PATH && c->g[idx] != G_SHORE)
				c->o[idx] = O_FENCE;

			// 우물
			if (wx == 3 && wy == 3)
			{
				c->g[idx] = G_PLAZA;
				c->o[idx] = O_WELL;
			}

			// 등불 — 광장 네 귀퉁이와 큰 건물 앞
			static const int LAMPS[][2] = { { -6, -6 }, { 6, 6 },	{ 6, -6 }, { -6, 6 },  { -10, -7 },
											{ 11, -8 }, { 0, -15 }, { -9, 4 }, { 14, 7 }, { -7, 12 } };

			for (int k = 0; k < (int)(sizeof(LAMPS) / sizeof(LAMPS[0])); ++k)
			{
				if (wx == LAMPS[k][0] && wy == LAMPS[k][1]) c->o[idx] = O_LAMP;
			}

			// 나무 야적장
			if (wx >= 19 && wx <= 22 && wy >= 10 && wy <= 13)
			{
				if (Rand01(wx, wy, 55) > 0.6f)
					c->o[idx] = O_STUMP;
				else if (Rand01(wx, wy, 56) > 0.85f)
					c->o[idx] = O_CRATE;
			}
		}
	}

	// 건물 (2x2)
	for (int h = 0; h < BUILDING_COUNT; ++h)
	{
		for (int dy = 0; dy < 2; ++dy)
		{
			for (int dx = 0; dx < 2; ++dx)
			{
				int wx = BUILDINGS[h].x + dx, wy = BUILDINGS[h].y + dy;
				int lx = wx - c->cx * CHUNK, ly = wy - c->cy * CHUNK;
				if (lx < 0 || ly < 0 || lx >= CHUNK || ly >= CHUNK) continue;

				c->g[ly * CHUNK + lx] = G_DIRT;
				c->o[ly * CHUNK + lx] = O_HOUSE;
			}
		}
	}
}

void World::EnsureAround(float wx, float wy, int radiusChunks)
{
	int ccx = (int)floorf(wx / CHUNK), ccy = (int)floorf(wy / CHUNK);
	for (int y = ccy - radiusChunks; y <= ccy + radiusChunks; ++y)
		for (int x = ccx - radiusChunks; x <= ccx + radiusChunks; ++x) Get(x, y);

	// 멀어진 청크 해제
	if (m_Map.size() < 100) return;

	for (std::unordered_map<long long, Chunk*>::iterator it = m_Map.begin(); it != m_Map.end();)
	{
		Chunk* c = it->second;

		if (abs(c->cx - ccx) > radiusChunks + 2 || abs(c->cy - ccy) > radiusChunks + 2)
		{
			if (m_Last == c) m_Last = 0;
			delete c;
			it = m_Map.erase(it);
		}
		else
			++it;
	}
}

static void Split(int w, int* c, int* l)
{
	int cc = (int)floorf(w / (float)CHUNK);
	*c = cc;
	*l = w - cc * CHUNK;
}

unsigned char World::G(int wx, int wy)
{
	int cx, lx, cy, ly;
	Split(wx, &cx, &lx);
	Split(wy, &cy, &ly);
	Chunk* c = Get(cx, cy);
	return c->g[ly * CHUNK + lx];
}

unsigned char World::O(int wx, int wy)
{
	int cx, lx, cy, ly;
	Split(wx, &cx, &lx);
	Split(wy, &cy, &ly);
	Chunk* c = Get(cx, cy);
	unsigned char o = c->o[ly * CHUNK + lx];
	if (o == O_RUIN && m_Taken.find(Key(wx, wy)) != m_Taken.end()) return O_CRATE;
	return o;
}

unsigned char World::V(int wx, int wy)
{
	int cx, lx, cy, ly;
	Split(wx, &cx, &lx);
	Split(wy, &cy, &ly);
	Chunk* c = Get(cx, cy);
	return c->v[ly * CHUNK + lx];
}

bool World::Blocked(int wx, int wy)
{
	unsigned char g = G(wx, wy);
	if (g == G_WATER) return true;
	unsigned char o = O(wx, wy);
	return (o == O_TREE || o == O_PINE || o == O_HOUSE || o == O_FENCE || o == O_WELL || o == O_ROCK);
}

bool World::TakeRuin(int wx, int wy, int* recordIdx)
{
	if (O(wx, wy) != O_RUIN) return false;
	m_Taken.insert(Key(wx, wy));
	*recordIdx = (int)(Hash3(wx, wy, 313) % FIELD_RECORD_COUNT);
	return true;
}
