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

// 마을 중심 기준 사각형. 양 끝을 포함한다. x1 < x0 이면 없음
struct VRect
{
	int x0, y0, x1, y1;
};

static const VRect NO_RECT = { 0, 0, -1, -1 };

static bool InRect(const VRect& r, int x, int y)
{
	return x >= r.x0 && x <= r.x1 && y >= r.y0 && y <= r.y1;
}

// 큰길이 마을을 지나는 모양
enum RoadAxis
{
	AX_CROSS = 0,	// 시작 마을 — 동서·남북 큰길이 모두 지난다
	AX_EW,			// 동서 큰길 + 남북 골목
	AX_NS			// 남북 큰길 + 동서 골목
};

// 마을 하나의 수작업 배치. 좌표는 모두 마을 중심 기준이다 (VillageDef.cx, cy 를 더하면 월드).
struct VillageDef
{
	const char* key;
	const char* name;
	int cx, cy;
	int axis;
	bool clearWater;	 // 울타리 안의 자연 물웅덩이를 메운다
	float keepTrees;	 // 울타리 안 바깥쪽 고리에 남기는 나무 비율 (0 이면 모두 걷는다)

	VRect plaza, field, pasture, yard, mine, trail;
	float lakeX, lakeY, lakeR;	 // lakeR 0 이면 호수 없음
	int wellX, wellY;

	const int (*lamps)[2];
	int lampN;

	const Building* buildings;
	int buildingN;

	const Place* places;   // PL_COUNT 개. radius 0 이면 이 마을에 없는 장소 (숲·집 제외)
};

/* ----- 0. 시작 마을 ----- */

// 건물 배치. 길·호수·밭·울타리와 겹치지 않는 자리를 골라 두었다.
static const Building B_START[] = {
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

// 장소 표 — 순서는 PlaceKind 와 같다. 건물 장소는 문 앞을 가리킨다.
static const Place P_START[PL_COUNT] = {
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

// 등불 — 광장 네 귀퉁이와 큰 건물 앞
static const int L_START[][2] = { { -6, -6 }, { 6, 6 },	 { 6, -6 }, { -6, 6 },	{ -10, -7 },
								  { 11, -8 }, { 0, -15 }, { -9, 4 }, { 14, 7 }, { -7, 12 } };

/* ----- 1. 잿빛 갱촌 (북) — 갱도와 대장간의 마을. 호수가 없다 ----- */

static const Building B_MINE[] = {
	{ -14, -9, PL_INN, "갱부 여관" },
	{ -12, -19, PL_CHURCH, "예배당" },
	{ 12, -6, PL_GUILD, "환산 사무소" },
	{ 14, 6, PL_SMITHY, "대장간" },
	{ -14, 6, PL_JAIL, "감옥" },

	{ -22, -7, PL_HOME, 0 },
	{ -20, -15, PL_HOME, 0 },
	{ -5, -22, PL_HOME, 0 },
	{ 15, -17, PL_HOME, 0 },
	{ 21, -8, PL_HOME, 0 },
	{ 21, 4, PL_HOME, 0 },
	{ 17, 13, PL_HOME, 0 },
	{ 9, 18, PL_HOME, 0 },
	{ -9, 14, PL_HOME, 0 },
	{ -20, 13, PL_HOME, 0 },
	{ -23, 4, PL_HOME, 0 },
};

static const Place P_MINE[PL_COUNT] = {
	{ "광장", 0.f, 0.f, 3.5f },
	{ "갱부 여관", -13.f, -6.6f, 1.2f },
	{ "예배당", -11.f, -16.6f, 1.2f },
	{ "환산 사무소", 13.f, -3.6f, 1.2f },
	{ "대장간", 15.f, 8.4f, 1.2f },
	{ 0, 0.f, 0.f, 0.f },
	{ 0, 0.f, 0.f, 0.f },
	{ "밭", -12.f, 18.5f, 2.5f },
	{ 0, 0.f, 0.f, 0.f },
	{ 0, 0.f, 0.f, 0.f },
	{ 0, 0.f, 0.f, 0.f },
	{ "갱도", 10.f, -29.f, 1.5f },
	{ "우물", 7.f, -4.8f, 1.0f },
	{ "감옥", -13.f, 8.f, 1.0f },
	{ "숲", 0.f, 0.f, 0.f },
	{ "집", 0.f, 0.f, 0.f },
};

static const int L_MINE[][2] = { { -5, -5 }, { 5, 5 }, { 5, -5 }, { -5, 5 }, { -12, -6 }, { 9, -24 }, { 13, 9 } };

/* ----- 2. 갈대 나루 (동) — 큰 호수와 물레방아 ----- */

static const Building B_FERRY[] = {
	{ -10, -11, PL_INN, "나루 여관" },
	{ -5, -20, PL_CHURCH, "교회" },
	{ 8, -12, PL_GUILD, "나루 교역소" },
	{ -15, 10, PL_SMITHY, "대장간" },
	{ 3, 12, PL_MILL, "물레방앗간" },
	{ 16, -6, PL_JAIL, "감옥" },

	{ -20, -9, PL_HOME, 0 },
	{ -16, -17, PL_HOME, 0 },
	{ 4, -22, PL_HOME, 0 },
	{ 13, -18, PL_HOME, 0 },
	{ 20, -12, PL_HOME, 0 },
	{ -23, 9, PL_HOME, 0 },
	{ -18, 17, PL_HOME, 0 },
	{ -9, 19, PL_HOME, 0 },
	{ -3, 21, PL_HOME, 0 },
	{ 21, 8, PL_HOME, 0 },
	{ -8, 10, PL_HOME, 0 },
};

static const Place P_FERRY[PL_COUNT] = {
	{ "광장", 0.f, 0.f, 4.f },
	{ "나루 여관", -9.f, -8.6f, 1.2f },
	{ "교회", -4.f, -17.6f, 1.2f },
	{ "나루 교역소", 9.f, -9.6f, 1.2f },
	{ "대장간", -14.f, 12.4f, 1.2f },
	{ "물레방앗간", 4.f, 14.4f, 1.2f },
	{ 0, 0.f, 0.f, 0.f },
	{ "밭", -14.f, -24.f, 0.f },
	{ "나루터", 6.f, 18.f, 2.4f },
	{ 0, 0.f, 0.f, 0.f },
	{ 0, 0.f, 0.f, 0.f },
	{ 0, 0.f, 0.f, 0.f },
	{ "우물", -3.f, 8.2f, 1.0f },
	{ "감옥", 17.f, -4.f, 1.0f },
	{ "숲", 0.f, 0.f, 0.f },
	{ "집", 0.f, 0.f, 0.f },
};

static const int L_FERRY[][2] = { { -6, -5 }, { 6, -5 }, { -6, 7 }, { 6, 7 }, { 2, 15 }, { -9, -8 }, { 15, -3 } };

/* ----- 3. 보리밭 마을 (남) — 넓은 밭과 목초지 ----- */

static const Building B_FARM[] = {
	{ -13, -9, PL_INN, "보리 여관" },
	{ 16, -20, PL_CHURCH, "교회" },
	{ 13, -11, PL_MILL, "방앗간" },
	{ 12, 7, PL_GUILD, "곡물 조합" },
	{ -15, 3, PL_SMITHY, "대장간" },
	{ 18, 2, PL_JAIL, "감옥" },

	{ -22, -7, PL_HOME, 0 },
	{ -18, -15, PL_HOME, 0 },
	{ -10, -20, PL_HOME, 0 },
	{ -7, -24, PL_HOME, 0 },
	{ 22, -9, PL_HOME, 0 },
	{ 23, 8, PL_HOME, 0 },
	{ 9, 21, PL_HOME, 0 },
	{ -6, 21, PL_HOME, 0 },
	{ -24, 4, PL_HOME, 0 },
	{ 10, -21, PL_HOME, 0 },
	{ -7, 6, PL_HOME, 0 },
};

static const Place P_FARM[PL_COUNT] = {
	{ "광장", 1.f, 0.f, 4.f },
	{ "보리 여관", -12.f, -6.6f, 1.2f },
	{ "교회", 17.f, -17.6f, 1.2f },
	{ "곡물 조합", 13.f, 9.4f, 1.2f },
	{ "대장간", -14.f, 5.4f, 1.2f },
	{ "방앗간", 14.f, -8.6f, 1.2f },
	{ 0, 0.f, 0.f, 0.f },
	{ "보리밭", -15.f, 14.f, 5.f },
	{ 0, 0.f, 0.f, 0.f },
	{ 0, 0.f, 0.f, 0.f },
	{ "목초지", 17.f, 17.f, 2.6f },
	{ 0, 0.f, 0.f, 0.f },
	{ "우물", -5.f, -4.8f, 1.0f },
	{ "감옥", 19.f, 4.f, 1.0f },
	{ "숲", 0.f, 0.f, 0.f },
	{ "집", 0.f, 0.f, 0.f },
};

static const int L_FARM[][2] = { { -5, -5 }, { 7, -5 }, { -5, 5 }, { 7, 5 }, { -11, -6 }, { 15, -8 }, { 17, 5 } };

/* ----- 4. 솔숲 마을 (서) — 나무를 다 베지 않은 숲속 마을 ----- */

static const Building B_PINE[] = {
	{ -10, -13, PL_INN, "솔숲 여관" },
	{ 6, -20, PL_CHURCH, "교회" },
	{ 12, -11, PL_GUILD, "사냥 조합" },
	{ -14, 6, PL_SMITHY, "대장간" },
	{ 14, 6, PL_JAIL, "감옥" },

	{ -20, -11, PL_HOME, 0 },
	{ -14, -20, PL_HOME, 0 },
	{ -4, -22, PL_HOME, 0 },
	{ 15, -18, PL_HOME, 0 },
	{ 21, -11, PL_HOME, 0 },
	{ 22, 7, PL_HOME, 0 },
	{ 15, 15, PL_HOME, 0 },
	{ 6, 18, PL_HOME, 0 },
	{ -4, 20, PL_HOME, 0 },
	{ -13, 16, PL_HOME, 0 },
	{ 6, 9, PL_HOME, 0 },
};

static const Place P_PINE[PL_COUNT] = {
	{ "광장", 0.f, -1.f, 3.5f },
	{ "솔숲 여관", -9.f, -10.6f, 1.2f },
	{ "교회", 7.f, -17.6f, 1.2f },
	{ "사냥 조합", 13.f, -8.6f, 1.2f },
	{ "대장간", -13.f, 8.4f, 1.2f },
	{ 0, 0.f, 0.f, 0.f },
	{ 0, 0.f, 0.f, 0.f },
	{ 0, 0.f, 0.f, 0.f },
	{ 0, 0.f, 0.f, 0.f },
	{ "나무 야적장", -19.f, 10.f, 2.2f },
	{ 0, 0.f, 0.f, 0.f },
	{ 0, 0.f, 0.f, 0.f },
	{ "우물", 5.f, 5.2f, 1.0f },
	{ "감옥", 15.f, 8.f, 1.0f },
	{ "숲", 0.f, 0.f, 0.f },
	{ "집", 0.f, 0.f, 0.f },
};

static const int L_PINE[][2] = { { -5, -6 }, { 5, -6 }, { -5, 4 }, { 5, 4 }, { -8, -10 }, { 11, -8 }, { -16, 9 } };

#define COUNT_OF(a) ((int)(sizeof(a) / sizeof((a)[0])))

// 마을 간격 — 성문에서 다음 마을 성문까지 큰길로 약 170타일. 달려서 20초쯤 걸린다.
// 바깥 마을의 중심은 큰길 위에 놓는다 (World_RoadX/Y 로 맞춘 값)
static const VillageDef VDEF[VILLAGE_MAX] = {
	{ "start", "시작 마을", 0, 0, AX_CROSS, false, 0.f,
	  { -5, -5, 5, 5 }, { 8, 14, 21, 21 }, { -8, 19, -2, 23 }, { 19, 10, 22, 13 }, { 27, -14, 31, -10 }, { 28, -12, 29, 7 },
	  -18.f, 16.f, 6.8f, 3, 3, L_START, COUNT_OF(L_START), B_START, COUNT_OF(B_START), P_START },

	{ "ashmine", "잿빛 갱촌", 3, -212, AX_NS, true, 0.f,
	  { -4, -4, 4, 4 }, { -15, 16, -9, 21 }, NO_RECT, NO_RECT, { 8, -31, 12, -28 }, { 9, -27, 10, -12 },
	  0.f, 0.f, 0.f, 6, -6, L_MINE, COUNT_OF(L_MINE), B_MINE, COUNT_OF(B_MINE), P_MINE },

	{ "reedferry", "갈대 나루", 212, -6, AX_EW, true, 0.f,
	  { -5, -4, 5, 4 }, NO_RECT, NO_RECT, NO_RECT, NO_RECT, NO_RECT,
	  14.f, 16.f, 7.2f, -4, 7, L_FERRY, COUNT_OF(L_FERRY), B_FERRY, COUNT_OF(B_FERRY), P_FERRY },

	{ "barley", "보리밭 마을", -3, 212, AX_NS, true, 0.f,
	  { -4, -4, 6, 4 }, { -22, 8, -9, 20 }, { 13, 13, 21, 20 }, NO_RECT, NO_RECT, NO_RECT,
	  0.f, 0.f, 0.f, -6, -6, L_FARM, COUNT_OF(L_FARM), B_FARM, COUNT_OF(B_FARM), P_FARM },

	{ "pinewood", "솔숲 마을", -212, 6, AX_EW, true, 0.35f,
	  { -4, -5, 4, 3 }, NO_RECT, NO_RECT, { -22, 7, -16, 12 }, NO_RECT, NO_RECT,
	  0.f, 0.f, 0.f, 4, 4, L_PINE, COUNT_OF(L_PINE), B_PINE, COUNT_OF(B_PINE), P_PINE },
};

// 마을이 시작 마을에서 어느 쪽에 있는가 — 성문 번호 (0 북 1 남 2 동 3 서). 시작 마을은 -1
static const int VDIR[VILLAGE_MAX] = { -1, 0, 2, 1, 3 };

static Village g_Villages[VILLAGE_MAX];

// 월드 좌표 건물 표. 시작 마을이 먼저 온다 — 이야기가 쓰는 건물 번호(빈 집)가 바뀌지 않는다
static Building g_Bld[128];
static int g_BldVil[128];
static int g_BldN = 0;
static Place g_Place[VILLAGE_MAX][PL_COUNT];

static void BuildTables()
{
	if (g_BldN > 0) return;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		const VillageDef& d = VDEF[v];

		g_Villages[v].key = d.key;
		g_Villages[v].name = d.name;
		g_Villages[v].x = (float)d.cx;
		g_Villages[v].y = (float)d.cy;
		g_Villages[v].radius = (float)VILLAGE_R;

		for (int i = 0; i < d.buildingN && g_BldN < 128; ++i)
		{
			Building b = d.buildings[i];
			b.x += d.cx;
			b.y += d.cy;
			g_Bld[g_BldN] = b;
			g_BldVil[g_BldN] = v;
			++g_BldN;
		}

		for (int k = 0; k < PL_COUNT; ++k)
		{
			Place p = d.places[k];
			p.x += (float)d.cx;
			p.y += (float)d.cy;
			g_Place[v][k] = p;
		}

		// 바깥 마을의 건물 장소는 문 앞으로 맞춘다 — 표를 고칠 때 좌표가 어긋나지 않도록
		for (int i = 0; v > 0 && i < d.buildingN; ++i)
		{
			const Building& b = d.buildings[i];
			if (b.place == PL_HOME) continue;

			Place& p = g_Place[v][b.place];
			p.x = (float)(d.cx + b.x + 1);
			p.y = (float)(d.cy + b.y) + (b.place == PL_JAIL ? 2.f : 2.4f);
			if (p.radius <= 0.f) p.radius = 1.2f;
			if (b.name) p.name = b.name;
		}
	}
}

const Place& World_Place(int kind)
{
	BuildTables();
	if (kind < 0 || kind >= PL_COUNT) kind = PL_PLAZA;

	return g_Place[0][kind];
}

bool World_VillagePlace(int v, int kind, Place* out)
{
	BuildTables();
	if (v < 0 || v >= VILLAGE_MAX || kind < 0 || kind >= PL_COUNT) return false;

	const Place& p = g_Place[v][kind];
	if (p.radius <= 0.f || p.name == 0) return false;

	*out = p;
	return true;
}

bool World_VillageField(int v, int* x0, int* y0, int* x1, int* y1)
{
	if (v < 0 || v >= VILLAGE_MAX) return false;

	const VillageDef& vd = VDEF[v];
	if (vd.field.x1 < vd.field.x0) return false;

	*x0 = vd.cx + vd.field.x0;
	*y0 = vd.cy + vd.field.y0;
	*x1 = vd.cx + vd.field.x1;
	*y1 = vd.cy + vd.field.y1;
	return true;
}

int World_BuildingCount()
{
	BuildTables();
	return g_BldN;
}

const Building& World_Building(int i)
{
	BuildTables();
	if (i < 0 || i >= g_BldN) i = 0;

	return g_Bld[i];
}

int World_BuildingVillage(int i)
{
	BuildTables();
	if (i < 0 || i >= g_BldN) return 0;

	return g_BldVil[i];
}

int World_VillageCount()
{
	return VILLAGE_MAX;
}

const Village& World_Village(int i)
{
	BuildTables();
	if (i < 0 || i >= VILLAGE_MAX) i = 0;

	return g_Villages[i];
}

int World_VillageAt(float x, float y)
{
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		float dx = x - VDEF[v].cx, dy = y - VDEF[v].cy;
		if (dx * dx + dy * dy <= (VILLAGE_R + 2.f) * (VILLAGE_R + 2.f)) return v;
	}

	return -1;
}

int World_NearestVillage(float x, float y)
{
	int best = 0;
	float bd = 1e30f;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		float dx = x - VDEF[v].cx, dy = y - VDEF[v].cy;
		float d = dx * dx + dy * dy;

		if (d < bd)
		{
			bd = d;
			best = v;
		}
	}

	return best;
}

bool World_InSafeZone(float x, float y)
{
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		float dx = x - VDEF[v].cx, dy = y - VDEF[v].cy;
		if (dx * dx + dy * dy < VILLAGE_SAFE_R * VILLAGE_SAFE_R) return true;
	}

	return false;
}

int World_VillageDir(int v)
{
	return (v >= 0 && v < VILLAGE_MAX) ? VDIR[v] : -1;
}

// 성문 — 길이 울타리를 지나는 자리. k: 0 북 1 남 2 동 3 서
void World_Gate(int v, int k, float* x, float* y)
{
	if (v < 0 || v >= VILLAGE_MAX) v = 0;

	const VillageDef& d = VDEF[v];
	const int G = VILLAGE_GATE_R;
	int gx = d.cx, gy = d.cy;

	// 남북 성문 — 남북 큰길이 지나면 그 길 위, 아니면 골목 (x = cx)
	if (k == 0 || k == 1)
	{
		gy = d.cy + (k == 0 ? -G : G);
		gx = (d.axis == AX_EW) ? d.cx : World_RoadX(gy);
	}
	else
	{
		gx = d.cx + (k == 2 ? G : -G);
		gy = (d.axis == AX_NS) ? d.cy : World_RoadY(gx);
	}

	*x = (float)gx;
	*y = (float)gy;
}

int World_EmptyHouse()
{
	// 시작 마을 서쪽 끝, 호숫가에 가장 가까운 살림집
	return COUNT_OF(B_START) - 1;
}

int World_BuildingAt(int x, int y)
{
	BuildTables();

	for (int i = 0; i < g_BldN; ++i)
		if (g_Bld[i].x == x && g_Bld[i].y == y) return i;

	return -1;
}

/* ---------- 살림살이 ---------- */

enum Deco
{
	D_BARREL = 0,
	D_CRATE,
	D_BUCKET,
	D_BASKET,
	D_BENCH,
	D_ANVIL,
	D_WORKBENCH,
	D_SACK,
	D_HAYBALE,
	D_TABLE,
	D_STOOL,
	D_CAULDRON,
	D_LECTERN,
	D_SCALE,
	D_PICKAXE,
	D_SHOVEL,
	D_PITCHFORK,
	D_AXE,
	D_SAW,
	D_BROOM,
	D_LOG,
	D_CHEST,
	D_JUG,
	D_COUNT
};

struct DecoDef
{
	const char* model;
	bool solid;
};

static const DecoDef DECOS[D_COUNT] = {
	{ "barrel", true },	   { "crate", true },	   { "bucket", false },	  { "basket", false },
	{ "bench", true },	   { "anvil", true },	   { "workbench", true }, { "sack", false },
	{ "haybale", true },   { "table", true },	   { "stool", false },	  { "cauldron", true },
	{ "lectern_ledger", true }, { "balance_scale", false }, { "pickaxe", false }, { "shovel", false },
	{ "pitchfork", false }, { "axe", false },	   { "saw", false },	  { "broom", false },
	{ "log_01", true },	   { "chest_01", true },   { "jug", false },
};

int World_DecoCount()
{
	return D_COUNT;
}

const char* World_DecoName(int id)
{
	return (id >= 0 && id < D_COUNT) ? DECOS[id].model : "crate";
}

bool World_DecoSolid(int id)
{
	return (id >= 0 && id < D_COUNT) ? DECOS[id].solid : false;
}

// 건물 둘레에 놓는 자리 — 건물 최소 꼭짓점 기준. 문 앞 (1, 2) 와 SimWorld 가 문으로 고를 수 있는
// 칸 (0,2) (2,1) (2,0) (-1,0) (0,-1) 은 피한다
struct DecoSpot
{
	int dx, dy, deco;
};

static const DecoSpot SPOT_INN[] = { { -1, 2, D_BARREL }, { -1, 1, D_BARREL }, { 2, 2, D_BENCH }, { 2, -1, D_CRATE } };
static const DecoSpot SPOT_SMITHY[] = { { 2, 2, D_ANVIL }, { -1, 1, D_WORKBENCH }, { -1, 2, D_BUCKET }, { 2, -1, D_BARREL } };
static const DecoSpot SPOT_GUILD[] = { { 2, 2, D_LECTERN }, { -1, 1, D_CHEST }, { -1, 2, D_SCALE } };
static const DecoSpot SPOT_CHURCH[] = { { 2, 2, D_BENCH }, { -1, 2, D_BENCH }, { -1, -1, D_CAULDRON } };
static const DecoSpot SPOT_MILL[] = { { 2, 2, D_SACK }, { -1, 2, D_SACK }, { -1, 1, D_HAYBALE }, { 2, -1, D_CRATE } };
static const DecoSpot SPOT_JAIL[] = { { 2, 2, D_STOOL }, { -1, 2, D_BUCKET }, { 2, -1, D_CRATE } };
static const DecoSpot SPOT_ELDER[] = { { 2, 2, D_BENCH }, { -1, 1, D_BARREL } };

// 살림집 — 집마다 둘쯤, 번호로 골라 섞는다
static const int HOME_DECOS[] = { D_BARREL, D_BUCKET, D_BASKET, D_BROOM, D_CRATE, D_STOOL, D_JUG, D_AXE, D_SACK };

static void PutDeco(Chunk* c, int wx, int wy, int deco)
{
	int lx = wx - c->cx * CHUNK, ly = wy - c->cy * CHUNK;
	if (lx < 0 || ly < 0 || lx >= CHUNK || ly >= CHUNK) return;

	int idx = ly * CHUNK + lx;
	unsigned char g = c->g[idx], o = c->o[idx];

	// 길·물·광장 한가운데에는 두지 않는다. 빈 땅이나 풀포기 자리만
	if (g == G_PATH || g == G_WATER || g == G_SHORE) return;
	if (o != O_NONE && o != O_TUFT && o != O_FLOWER) return;

	c->o[idx] = O_DECO;
	c->v[idx] = (unsigned char)deco;
}

static void PutSpots(Chunk* c, int bx, int by, const DecoSpot* s, int n)
{
	for (int i = 0; i < n; ++i) PutDeco(c, bx + s[i].dx, by + s[i].dy, s[i].deco);
}

static bool InVillage(int v, int wx, int wy)
{
	int lx = wx - VDEF[v].cx, ly = wy - VDEF[v].cy;
	return (lx > -VILLAGE_R && lx < VILLAGE_R && ly > -VILLAGE_R && ly < VILLAGE_R);
}

static bool InAnyVillage(int wx, int wy)
{
	for (int v = 0; v < VILLAGE_MAX; ++v)
		if (InVillage(v, wx, wy)) return true;

	return false;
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

	PlaceRanches();
}

/* ---------- 사육장 ---------- */

// 울타리 안 빈 땅에서 사육장 자리를 찾는다 — 건물·길·광장·밭·물·장소를 피하고 마을 중심 쪽에 문을 낸다.
// 마을마다 배치가 달라 손으로 정하지 않고 실제 타일을 보고 고른다 (같은 씨앗이면 늘 같은 자리)
void World::PlaceRanches()
{
	const int W = 5, H = 4;	 // 안쪽 칸

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		Ranch& r = m_Ranch[v];
		r.ok = false;

		const VillageDef& vd = VDEF[v];

		for (int ring = 9; ring <= 22 && !r.ok; ++ring)
		{
			for (int k = 0; k < 36 && !r.ok; ++k)
			{
				float a = k * 0.1745329f + v * 0.9f;
				int cx = vd.cx + (int)roundf(cosf(a) * ring), cy = vd.cy + (int)roundf(sinf(a) * ring);
				int x0 = cx - W / 2, y0 = cy - H / 2;

				if (!RanchFits(v, x0, y0, x0 + W - 1, y0 + H - 1)) continue;

				r.x0 = x0;
				r.y0 = y0;
				r.x1 = x0 + W - 1;
				r.y1 = y0 + H - 1;

				// 문 — 마을 중심을 향한 변의 가운데
				float dx = (float)(vd.cx - cx), dy = (float)(vd.cy - cy);

				if (fabsf(dx) > fabsf(dy))
				{
					r.gx = (dx > 0.f) ? r.x1 + 1 : r.x0 - 1;
					r.gy = cy;
					r.kx = r.gx + ((dx > 0.f) ? 1 : -1);
					r.ky = cy;
				}
				else
				{
					r.gx = cx;
					r.gy = (dy > 0.f) ? r.y1 + 1 : r.y0 - 1;
					r.kx = cx;
					r.ky = r.gy + ((dy > 0.f) ? 1 : -1);
				}

				r.ok = true;
			}
		}

		if (!r.ok) continue;

		// 이미 만든 청크에도 새긴다 — 자리를 고르느라 둘레 청크가 먼저 생겼다
		for (std::unordered_map<long long, Chunk*>::iterator it = m_Map.begin(); it != m_Map.end(); ++it)
			StampRanch(it->second, v);
	}
}

bool World::RanchFits(int v, int x0, int y0, int x1, int y1)
{
	const VillageDef& vd = VDEF[v];

	// 울타리 + 둘레 한 칸 + 문 밖 짐승지기 자리까지 비어 있어야 한다
	for (int y = y0 - 2; y <= y1 + 2; ++y)
	{
		for (int x = x0 - 2; x <= x1 + 2; ++x)
		{
			int lx = x - vd.cx, ly = y - vd.cy;
			float d = sqrtf((float)(lx * lx + ly * ly));
			// 마을 울타리 안쪽 깊숙이
			if (d > (float)VILLAGE_R - 3.f) return false;

			// 건물과는 두 칸 떨어진다 — 문 앞을 막지 않도록
			if (O(x, y) == O_HOUSE) return false;

			if (InRect(vd.plaza, lx, ly) || InRect(vd.field, lx, ly) || InRect(vd.pasture, lx, ly) ||
				InRect(vd.yard, lx, ly) || InRect(vd.mine, lx, ly) || InRect(vd.trail, lx, ly))
				return false;

			// 풀포기·그루터기·살림살이는 걷어 낸다. 집·울타리·우물·등불·길·물은 피한다
			unsigned char g = G(x, y), o = O(x, y);
			if (g != G_GRASS && g != G_DIRT) return false;
			if (o == O_FENCE || o == O_WELL || o == O_LAMP) return false;
		}
	}

	// 마을 장소(호숫가·우물·야적장 …)와도 겹치지 않게
	for (int k = 0; k < PL_COUNT; ++k)
	{
		Place p;
		if (!World_VillagePlace(v, k, &p)) continue;

		float cx = fminf(fmaxf(p.x, (float)x0 - 2.f), (float)x1 + 2.f);
		float cy = fminf(fmaxf(p.y, (float)y0 - 2.f), (float)y1 + 2.f);
		float dx = p.x - cx, dy = p.y - cy;
		if (sqrtf(dx * dx + dy * dy) < p.radius + 1.f) return false;
	}

	return true;
}

// 사육장을 청크에 새긴다 — 안은 흙, 둘레는 나무 울타리, 문 한 칸은 비운다
void World::StampRanch(Chunk* c, int v)
{
	const Ranch& r = m_Ranch[v];
	if (!r.ok) return;

	for (int y = r.y0 - 2; y <= r.y1 + 2; ++y)
	{
		for (int x = r.x0 - 2; x <= r.x1 + 2; ++x)
		{
			int lx = x - c->cx * CHUNK, ly = y - c->cy * CHUNK;
			if (lx < 0 || ly < 0 || lx >= CHUNK || ly >= CHUNK) continue;

			int idx = ly * CHUNK + lx;
			bool inner = (x >= r.x0 && x <= r.x1 && y >= r.y0 && y <= r.y1);
			bool rim = !inner && x >= r.x0 - 1 && x <= r.x1 + 1 && y >= r.y0 - 1 && y <= r.y1 + 1;
			bool gate = (x == r.gx && y == r.gy);

			if (inner || gate)
			{
				c->g[idx] = G_DIRT;
				c->o[idx] = O_NONE;
			}
			else if (rim)
				c->o[idx] = O_FENCE;
			else if (c->o[idx] != O_HOUSE)
				c->o[idx] = O_NONE;	  // 둘레 한 칸은 비워 둔다
		}
	}

	// 안쪽 귀퉁이에 건초와 물통
	PutDeco(c, r.x0, r.y0, D_HAYBALE);
	PutDeco(c, r.x1, r.y0, D_BUCKET);
}

int World::RanchFence(int wx, int wy) const
{
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		const Ranch& r = m_Ranch[v];
		if (!r.ok) continue;
		if (wx < r.x0 - 1 || wx > r.x1 + 1 || wy < r.y0 - 1 || wy > r.y1 + 1) continue;
		if (wx >= r.x0 && wx <= r.x1 && wy >= r.y0 && wy <= r.y1) continue;

		return (wy == r.y0 - 1 || wy == r.y1 + 1) ? 1 : 2;
	}

	return 0;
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

			// 수작업 호수 — 마을마다 하나까지
			float lw = Rand01(wx, wy, 5) * 0.9f;
			float ld = 1e9f;

			for (int v = 0; v < VILLAGE_MAX; ++v)
			{
				const VillageDef& d = VDEF[v];
				if (d.lakeR <= 0.f) continue;

				float dx = wx - (d.cx + d.lakeX), dy = wy - (d.cy + d.lakeY);
				float dd = sqrtf(dx * dx + dy * dy) - d.lakeR;
				if (dd < ld) ld = dd;
			}

			unsigned char g = G_GRASS, o = O_NONE;

			if (ld < lw)
				g = G_WATER;
			else if (ld < 1.4f + lw)
				g = G_SHORE;
			else if (e < 0.335f)
				g = G_WATER;
			else if (e < 0.375f)
				g = G_SHORE;
			else if (m > 0.68f && e < 0.47f)
				g = G_MARSH;

			// 길 — 물을 만나면 둑길이 된다. 마을 사이를 오가는 사람이 물에 막히지 않도록
			bool road = false;
			if (wy == World_RoadY(wx) || wy == World_RoadY(wx) + 1) road = true;
			if (wx == World_RoadX(wy) || wx == World_RoadX(wy) + 1) road = true;

			if (road) g = G_PATH;

			// 오브젝트
			if (g == G_GRASS || g == G_MARSH)
			{
				float dens = (m - 0.36f) * 1.9f;
				if (dens < 0.f) dens = 0.f;
				if (dens > 0.82f) dens = 0.82f;
				// 나무는 숲 밀도의 1.5할만 — 빽빽하면 길이 안 보이고 화면이 답답하다
				float rr = Rand01(wx, wy, 13);
				if (!road && rr < dens * 0.15f)
					o = (Rand01(wx, wy, 19) < 0.35f) ? O_PINE : O_TREE;
				else if (!road && rr >= dens && rr < dens + 0.05f)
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
			if (g == G_PATH && (wx % 9 == 0) && Rand01(wx, wy, 41) > 0.35f && wy == World_RoadY(wx))
			{
				int lampD = abs(wx) + abs(wy);

				for (int v = 1; v < VILLAGE_MAX; ++v)
				{
					int dv = abs(wx - VDEF[v].cx) + abs(wy - VDEF[v].cy) + 30;
					if (dv < lampD) lampD = dv;
				}

				if (lampD < 90) o = O_LAMP;
			}

			// 유적 — 장부 조각
			if (!InAnyVillage(wx, wy) && g != G_WATER && o == O_NONE)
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

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		int vx = VDEF[v].cx, vy = VDEF[v].cy;

		if (x0 < vx + VILLAGE_R + 4 && x0 + CHUNK > vx - VILLAGE_R - 4 && y0 < vy + VILLAGE_R + 4 &&
			y0 + CHUNK > vy - VILLAGE_R - 4)
		{
			ApplyVillage(c, v);
			StampRanch(c, v);
		}
	}

	m_Map[Key(cx, cy)] = c;
	return c;
}

void World::ApplyVillage(Chunk* c, int v)
{
	const VillageDef& vd = VDEF[v];

	for (int ly = 0; ly < CHUNK; ++ly)
	{
		for (int lx = 0; lx < CHUNK; ++lx)
		{
			int wx = c->cx * CHUNK + lx, wy = c->cy * CHUNK + ly;
			int idx = ly * CHUNK + lx;

			// 마을 기준 좌표
			int x = wx - vd.cx, y = wy - vd.cy;

			// 갱도와 거기까지 가는 오솔길 — 울타리 밖까지 나가므로 따로 걷어 낸다
			bool mine = InRect(vd.mine, x, y);
			bool trail = InRect(vd.trail, x, y);

			if (mine || trail)
			{
				if (c->g[idx] != G_WATER || v != 0)
				{
					c->g[idx] = trail ? G_PATH : G_DIRT;
					c->o[idx] = O_NONE;
				}

				if (mine && (x == vd.mine.x0 || x == vd.mine.x1) && Rand01(wx, wy, 61) > 0.35f) c->o[idx] = O_ROCK;
				if (mine && x == vd.mine.x1 - 1 && y == vd.mine.y1) c->o[idx] = O_CRATE;
				continue;
			}

			if (!InVillage(v, wx, wy)) continue;

			float d = sqrtf((float)(x * x + y * y));

			// 자연 물웅덩이를 메운다 — 수작업 호수는 남긴다
			if (vd.clearWater && d < (float)VILLAGE_R + 1.f && (c->g[idx] == G_WATER || c->g[idx] == G_SHORE))
			{
				bool lake = false;

				if (vd.lakeR > 0.f)
				{
					float ex = x - vd.lakeX, ey = y - vd.lakeY;
					lake = sqrtf(ex * ex + ey * ey) < vd.lakeR + 2.5f;
				}

				if (!lake)
				{
					c->g[idx] = G_GRASS;
					c->o[idx] = O_NONE;
				}
			}

			// 골목 — 큰길과 엇갈리는 짧은 길. 울타리 바로 밖까지 낸다
			bool street = false;
			if (vd.axis == AX_EW && (x == 0 || x == 1) && d < (float)VILLAGE_R + 1.f) street = true;
			if (vd.axis == AX_NS && (y == 0 || y == 1) && d < (float)VILLAGE_R + 1.f) street = true;

			if (street)
			{
				c->g[idx] = G_PATH;
				c->o[idx] = O_NONE;
			}

			// 마을 안의 나무·바위는 걷어낸다 (호수는 남긴다). 숲속 마을은 바깥 고리에 나무를 조금 남긴다
			if (c->g[idx] != G_WATER && c->g[idx] != G_SHORE)
			{
				bool tree = (c->o[idx] == O_TREE || c->o[idx] == O_PINE);
				bool keep = tree && vd.keepTrees > 0.f && d > 14.f && Rand01(wx, wy, 79) < vd.keepTrees;

				if (!keep && (tree || c->o[idx] == O_ROCK || c->o[idx] == O_RUIN))
					c->o[idx] = (Rand01(wx, wy, 77) > 0.85f) ? O_TUFT : O_NONE;

				if (c->g[idx] == G_MARSH) c->g[idx] = G_GRASS;
			}

			// 광장
			if (InRect(vd.plaza, x, y))
			{
				c->g[idx] = G_PLAZA;
				c->o[idx] = O_NONE;
			}
			// 흙 마당
			else if (d < 20.f && c->g[idx] == G_GRASS && Rand01(wx, wy, 91) > 0.58f)
				c->g[idx] = G_DIRT;

			// 밭 — 이랑과 고랑이 번갈아 난다
			if (InRect(vd.field, x, y) && c->g[idx] != G_WATER && c->g[idx] != G_PATH)
			{
				c->g[idx] = G_DIRT;
				c->o[idx] = (wy % 2 == 0) ? O_TUFT : O_NONE;
			}

			// 목초지
			if (InRect(vd.pasture, x, y) && c->g[idx] == G_GRASS)
				c->o[idx] = (Rand01(wx, wy, 93) > 0.7f) ? O_FLOWER : O_NONE;

			// 울타리
			if (d > (float)VILLAGE_R - 1.6f && d < (float)VILLAGE_R - 0.4f && c->g[idx] != G_WATER &&
				c->g[idx] != G_PATH && c->g[idx] != G_SHORE)
				c->o[idx] = O_FENCE;

			// 우물
			if (x == vd.wellX && y == vd.wellY)
			{
				c->g[idx] = G_PLAZA;
				c->o[idx] = O_WELL;
			}

			for (int k = 0; k < vd.lampN; ++k)
			{
				if (x == vd.lamps[k][0] && y == vd.lamps[k][1]) c->o[idx] = O_LAMP;
			}

			// 나무 야적장
			if (InRect(vd.yard, x, y))
			{
				if (Rand01(wx, wy, 55) > 0.6f)
					c->o[idx] = O_STUMP;
				else if (Rand01(wx, wy, 56) > 0.85f)
					c->o[idx] = O_CRATE;
			}
		}
	}

	// 건물 (2x2)
	for (int h = 0; h < vd.buildingN; ++h)
	{
		for (int dy = 0; dy < 2; ++dy)
		{
			for (int dx = 0; dx < 2; ++dx)
			{
				int wx = vd.cx + vd.buildings[h].x + dx, wy = vd.cy + vd.buildings[h].y + dy;
				int lx = wx - c->cx * CHUNK, ly = wy - c->cy * CHUNK;
				if (lx < 0 || ly < 0 || lx >= CHUNK || ly >= CHUNK) continue;

				c->g[ly * CHUNK + lx] = G_DIRT;
				c->o[ly * CHUNK + lx] = O_HOUSE;
			}
		}
	}

	// 살림살이 — 건물이 무엇을 하는 곳인지 둘레에 놓인 물건으로 보이게
	for (int h = 0; h < vd.buildingN; ++h)
	{
		const Building& b = vd.buildings[h];
		int bx = vd.cx + b.x, by = vd.cy + b.y;

		switch (b.place)
		{
		case PL_INN:
			PutSpots(c, bx, by, SPOT_INN, COUNT_OF(SPOT_INN));
			break;
		case PL_SMITHY:
			PutSpots(c, bx, by, SPOT_SMITHY, COUNT_OF(SPOT_SMITHY));
			break;
		case PL_GUILD:
			PutSpots(c, bx, by, SPOT_GUILD, COUNT_OF(SPOT_GUILD));
			break;
		case PL_CHURCH:
			PutSpots(c, bx, by, SPOT_CHURCH, COUNT_OF(SPOT_CHURCH));
			break;
		case PL_MILL:
			PutSpots(c, bx, by, SPOT_MILL, COUNT_OF(SPOT_MILL));
			break;
		case PL_JAIL:
			PutSpots(c, bx, by, SPOT_JAIL, COUNT_OF(SPOT_JAIL));
			break;
		case PL_ELDER_HOUSE:
			PutSpots(c, bx, by, SPOT_ELDER, COUNT_OF(SPOT_ELDER));
			break;
		default:
		{
			// 살림집 — 뒤쪽 모서리와 앞 오른쪽 모서리에 하나씩, 집마다 다르게
			unsigned int hsh = Hash3(bx, by, 501);
			int n = COUNT_OF(HOME_DECOS);
			PutDeco(c, bx - 1, by - 1, HOME_DECOS[hsh % n]);
			PutDeco(c, bx + 2, by + 2, HOME_DECOS[(hsh >> 8) % n]);
			break;
		}
		}
	}

	// 장소마다 — 밭의 건초와 쇠스랑, 목초지 건초, 갱도 연장, 야적장 통나무, 나루의 양동이
	for (int k = 0; k < PL_COUNT; ++k)
	{
		const Place& p = vd.places[k];
		if (p.radius <= 0.f || p.name == 0) continue;

		int px = vd.cx + (int)floorf(p.x + 0.5f), py = vd.cy + (int)floorf(p.y + 0.5f);
		int r = (int)p.radius;

		switch (k)
		{
		case PL_FIELD:
			PutDeco(c, px - r, py - r, D_HAYBALE);
			PutDeco(c, px + r, py - r + 1, D_HAYBALE);
			PutDeco(c, px - r + 1, py - r, D_PITCHFORK);
			break;
		case PL_PASTURE:
			PutDeco(c, px + r, py - 1, D_HAYBALE);
			PutDeco(c, px - r, py + 1, D_BUCKET);
			break;
		case PL_MINE:
			PutDeco(c, px - 1, py + 1, D_PICKAXE);
			PutDeco(c, px + 1, py + 1, D_SHOVEL);
			break;
		case PL_WOODYARD:
			PutDeco(c, px - 1, py - 1, D_LOG);
			PutDeco(c, px + 1, py - 1, D_SAW);
			break;
		case PL_LAKE:
			PutDeco(c, px + 1, py + 1, D_BUCKET);
			PutDeco(c, px - 1, py + 1, D_BASKET);
			break;
		case PL_PLAZA:
			PutDeco(c, px - r - 1, py - r - 1, D_BENCH);
			PutDeco(c, px + r + 1, py + r + 1, D_BENCH);
			break;
		default:
			break;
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
	if (o == O_DECO) return World_DecoSolid(V(wx, wy));

	return (o == O_TREE || o == O_PINE || o == O_HOUSE || o == O_FENCE || o == O_WELL || o == O_ROCK);
}

bool World::TakeRuin(int wx, int wy, int* recordIdx)
{
	if (O(wx, wy) != O_RUIN) return false;
	m_Taken.insert(Key(wx, wy));
	*recordIdx = (int)(Hash3(wx, wy, 313) % FIELD_RECORD_COUNT);
	return true;
}
