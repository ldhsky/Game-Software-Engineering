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
};

// 짐승지기가 파는 짐승 — 하루마다 바뀐다
struct PetStock
{
	int kind;
	int level;
	bool sold;
};

static const int PET_MAX = 12;
static const int PET_STOCK = 3;
