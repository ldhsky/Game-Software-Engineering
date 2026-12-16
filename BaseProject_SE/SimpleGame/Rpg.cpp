#include "stdafx.h"
#include "Rpg.h"

#include <cmath>

// 파생 수치는 항상 여기서만 계산한다. 레벨과 투자한 포인트로만 결정된다.
static void Recalc(Stats* s)
{
	int lv = s->level - 1;

	s->maxHp = 60 + lv * 12 + s->vit * 10;
	s->atk = 8 + lv * 2 + s->str * 2;
	s->def = 2 + lv + s->vit / 2;
	s->speed = 4.7f + s->agi * 0.10f;
	s->atkSpeed = 1.0f + s->agi * 0.06f;

	if (s->hp > s->maxHp) s->hp = s->maxHp;
}

void StatsInit(Stats* s)
{
	s->level = 1;
	s->xp = 0;
	s->points = 0;
	s->str = 0;
	s->agi = 0;
	s->vit = 0;
	s->coins = 0;
	s->shards = 0;
	s->kills = 0;

	Recalc(s);

	s->hp = s->maxHp;
	s->xpNext = XpToNext(1);
}

// 레벨이 오를수록 완만하게 늘어난다.
int XpToNext(int level)
{
	float v = 38.f * powf((float)level, 1.42f);
	return (int)v;
}

bool StatsGainXp(Stats* s, int amount)
{
	if (amount <= 0) return false;

	s->xp += amount;
	bool leveled = false;

	while (s->xp >= s->xpNext)
	{
		s->xp -= s->xpNext;
		++s->level;
		s->points += 3;
		s->xpNext = XpToNext(s->level);

		Recalc(s);
		s->hp = s->maxHp;	// 레벨업은 완전 회복을 겸한다

		leveled = true;
	}

	return leveled;
}

bool StatsSpend(Stats* s, int which)
{
	if (s->points <= 0) return false;

	if (which == 0)
		++s->str;
	else if (which == 1)
		++s->agi;
	else if (which == 2)
		++s->vit;
	else
		return false;

	--s->points;

	int before = s->maxHp;
	Recalc(s);
	s->hp += (s->maxHp - before);	// 체력을 올리면 늘어난 만큼 바로 채워 준다

	return true;
}

const char* ItemName(int kind)
{
	switch (kind)
	{
	case IT_POTION:
		return "약초 달인 물";
	case IT_COIN:
		return "동전";
	case IT_SHARD:
		return "장부 조각";
	case IT_ORB:
		return "경험치";
	default:
		return "상자";
	}
}

const char* MeshNameForItem(int kind)
{
	switch (kind)
	{
	case IT_POTION:
		return "item_potion";
	case IT_COIN:
		return "item_coin";
	case IT_SHARD:
		return "item_shard";
	case IT_ORB:
		return "orb_xp";
	default:
		return "chest";
	}
}
