#pragma once

// 펫 — 창으로 지치게 한 짐승을 밧줄(Q)로 붙잡아 키운다 (GamePet.cpp).
// 한 마리만 데리고 다니고, 나머지는 마을마다 있는 사육장에 맡긴다. 짐승지기에게 사고판다.

struct Pet
{
	int kind;			// BeastKind
	char name[32];
	int level, xp;		// xp — 함께 쓰러뜨린 짐승 수
	int hp, maxHp, atk;
	int home;			// 맡겨 둔 사육장 마을. -1 이면 데리고 다닌다
	float x, y;
	float vx, vy;
	float atkCd;
	float wanderT, tx, ty;
	float hurt;			// 맞은 순간 번쩍임
	float regen;		// 체력 회복 누적
	int target;			// 물려는 짐승. -1 없음

	// 일 (GamePetWork.cpp) — 여우는 열매·씨앗을 물어 오고, 늑대는 냄새로 사냥감을 찾고, 표범은 덮친다
	int task;			// 0 없음 1 나무로 감 2 열매 따는 중 3 물고 돌아옴 4 땅 파기 5 냄새 맡기
	float taskT;		// 지금 일의 남은 시간
	float jobCd;		// 다음 일까지 (실제 초)
	float gx, gy;		// 일하러 가는 곳
	int carryKind, carryN;	// 물고 오는 먹거리 (FoodKind)
	int pose;			// 그리기 — 0 보통 1 땅 파기 2 냄새 3 물고 걷기 4 덮치기
	float poseT;		// 덮치기 등 잠깐 하는 동작의 남은 시간
	int lastTarget;		// 표범 — 새 상대를 처음 물 때 덮친다
};

// 짐승지기가 파는 짐승 — 하루마다 바뀐다
struct PetStock
{
	int kind;
	int level;
	bool sold;
};

static const int PET_MAX = 12;
static const int MANURE_MAX = 20;	// 사육장마다 쌓이는 거름
static const int PET_STOCK = 3;
