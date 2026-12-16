#pragma once

// 낚시 — 물속 그림자, 입질, 챔질, 릴 감기 (GameFish.cpp)

// 사는 물
enum FishHabitat
{
	FH_POND = 1,	// 마을 안 연못
	FH_LAKE = 2,	// 마을 밖 호수
	FH_MARSH = 4	// 늪가 물
};

// 나오는 때
enum FishTime
{
	FT_DAY = 1,
	FT_NIGHT = 2
};

struct FishKind
{
	const char* name;
	int habitat;		// FishHabitat 비트
	int time;			// FishTime 비트
	float weight;		// 나올 확률 가중치. 2 이하는 귀한 물고기 — 소문이 난다
	float minCm, maxCm;
	int shadow;			// 물속 그림자 크기 1..5
	int price;			// 동전
	int heal;			// 먹으면 회복하는 체력
	float fight;		// 힘 0..1. 0.3 이상이면 챔질 뒤 릴을 감아야 한다
	const char* note;	// 수첩 설명
};

enum FishState
{
	FS_NONE = 0,
	FS_CAST,		// 찌가 날아가는 중
	FS_WAIT,		// 찌가 떠 있다 — 그림자가 다가오고 툭툭 건드린다
	FS_BITE,		// 덥석 물었다. 짧은 시간 안에 R
	FS_REEL,		// 릴 감기 — R 을 누르면 감기고 줄이 팽팽해진다
	FS_LIFT,		// 낚싯대를 치켜들어 물고기를 물 밖으로 끌어올린다
	FS_CAUGHT		// 낚은 물고기를 들어 보인다
};

// 물속 그림자 한 마리. 종류는 태어날 때 정해진다 (그림자 크기로 짐작할 수 있다)
struct FishShadow
{
	bool alive;
	int kind;
	float x, y;
	float vx, vy;
	float tx, ty;		// 헤엄쳐 가는 곳
	float timer;
	float fade;			// 0..1 나타나고 사라질 때
	bool hooked;		// 찌로 오는 중이거나 물었다
	bool flee;
};

struct FishCatch
{
	int kind;
	float cm;
};

struct FishRecord
{
	int count;
	float best;
};

// 물고기 3D 클립 (Models/fish_<헤엄 방식>.gsk)
enum FishClip
{
	FC_IDLE = 0,
	FC_SWIM,
	FC_NIBBLE,
	FC_BITE,
	FC_STRUGGLE,
	FC_JUMP,
	FC_FLOP,
	FC_COUNT
};

static const int FISH_KIND_COUNT = 14;
static const int FISH_STYLE_COUNT = 3;	 // 일반형·뱀장어형·장부어
static const int FISH_SHADOW_MAX = 8;
static const int FISH_BAG_MAX = 32;	// 사슴이 짐을 질 때. 혼자면 FISH_BAG_BASE
static const int FISH_BAG_BASE = 20;

const FishKind& FishKindAt(int i);
