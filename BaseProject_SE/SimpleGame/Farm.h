#pragma once

// 농사 — 밭, 작물, 과일나무, 먹거리 (SimFarm.cpp · GameFarm.cpp).
// 밭 한 칸에 작물 하나. 물기가 있어야 자라고, 오래 마르면 시든다. 비가 오면 모든 밭이 젖는다.

enum CropKind
{
	CROP_BARLEY = 0,
	CROP_WHEAT,
	CROP_CARROT,
	CROP_POTATO,
	CROP_CABBAGE,
	CROP_PUMPKIN,
	CROP_COUNT
};

// 먹거리 — 앞은 작물과 같은 순서, 뒤에 과일
enum FoodKind
{
	FOOD_APPLE = CROP_COUNT,
	FOOD_PEAR,
	FOOD_COUNT
};

enum FruitKind
{
	FRUIT_APPLE = 0,
	FRUIT_PEAR,
	FRUIT_COUNT
};

struct FoodDef
{
	const char* key;	// 모델 이름에 쓴다 — crop_<key>_1, item_<key>
	const char* name;
	float days;			// 다 자라는 데 걸리는 날 (물기가 있는 시간만 센다). 과일은 0
	int seed;			// 씨앗 값
	int price;			// 하나 파는 값
	int food;			// 허기 회복
	int heal;			// 체력 회복
	int yieldMin, yieldMax;
};

const FoodDef& FoodOf(int kind);

// 계절 — 4일마다 봄·여름·가을·겨울. 마지막 날은 축제
static const int SEASON_DAYS = 4;

enum Season
{
	SEASON_SPRING = 0,
	SEASON_SUMMER,
	SEASON_AUTUMN,
	SEASON_WINTER,
	SEASON_COUNT
};

const char* SeasonName(int season);

// 제철이면 제 빠르기로, 아니면 절반으로 자란다. 겨울에는 밭이 얼어 아무것도 자라지 않는다
bool CropInSeason(int crop, int season);

// 밭 주인
static const int PLOT_COMMON = -1;	   // 마을 땅 — 농부에게 빌릴 수 있다
static const int PLOT_PLAYER = -2;	   // 플레이어가 일궜거나 빌렸다

struct Plot
{
	int x, y;			// 월드 타일
	int village;		// 마을 밭이면 그 마을, 들판에 일군 밭이면 -1
	int owner;			// 에이전트 번호 · PLOT_COMMON · PLOT_PLAYER
	int rentUntil;		// 빌린 밭 — 이 시각(게임 분)에 마을로 돌아간다. 0 이면 빌린 밭이 아님
	int crop;			// CropKind. -1 이면 빈 밭
	float grow;			// 0..1. 1 이면 다 익었다
	float water;		// 남은 물기 (게임 분)
	float dry;			// 심은 뒤 마른 채로 지난 시간 (게임 분)
	bool withered;		// 시들었다 — 걷어내야 다시 심는다
	bool fert;			// 거름을 줬다 — 이번 작물은 1.5배 빨리 자란다
	bool flat;			// 폭풍에 쓰러졌다 — 일으켜 세우기 전에는 자라지 않고, 하루 반 넘게 두면 시든다
};

// 성장 단계 — 0 씨앗, 1 새싹, 2 자라는 중, 3 다 익음
inline int PlotStage(const Plot& p)
{
	if (p.crop < 0) return -1;
	if (p.grow >= 1.f) return 3;
	if (p.grow >= 0.5f) return 2;
	if (p.grow >= 0.12f) return 1;
	return 0;
}

static const int PLOT_CAP = 640;
static const int WILD_PLOT_MAX = 36;		// 들판에 일굴 수 있는 칸
static const float WATER_LAST = 720.f;		// 한 번 물을 주면 반나절 촉촉하다
static const float WITHER_AFTER = 2160.f;	// 심은 채로 하루 반 마르면 시든다
static const int FRUIT_REGROW = 2880;		// 딴 과일이 다시 열리기까지 (게임 분)
static const int RENT_TILES = 6;
static const int RENT_DAYS = 3;
static const int RENT_PRICE = 12;
