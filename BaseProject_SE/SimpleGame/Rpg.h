#pragma once

// 첫 레벨의 RPG 규칙 — 경험치를 쌓고, 오른 만큼 스탯을 올린다.
enum ItemKind
{
	IT_POTION = 0,
	IT_COIN,
	IT_SHARD,
	IT_ORB,
	IT_CHEST,
	IT_COUNT
};

struct Item
{
	float x, y;
	float vx, vy;	// 튀어나올 때의 속도
	float t;
	int kind;
	bool alive;
};

struct FloatText
{
	float x, y;
	float t;
	float r, g, b;
	char s[24];
	bool alive;
};

struct Stats
{
	int level;
	int xp;
	int xpNext;

	int maxHp;
	int hp;
	int atk;
	int def;
	float speed;
	float atkSpeed;

	int points;	  // 남은 스탯 포인트
	int str;
	int agi;
	int vit;

	int coins;
	int shards;
	int kills;
};

void StatsInit(Stats* s);
int XpToNext(int level);

// 경험치를 더한다. 레벨이 올랐으면 true.
bool StatsGainXp(Stats* s, int amount);

// 0 힘 / 1 민첩 / 2 체력. 남은 포인트가 없으면 아무 일도 없다.
bool StatsSpend(Stats* s, int which);

const char* ItemName(int kind);
const char* MeshNameForItem(int kind);
