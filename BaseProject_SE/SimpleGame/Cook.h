#pragma once

#include "Farm.h"

// 요리 — 거둔 것과 물고기를 모닥불이나 여관에서 끓이고 굽는다 (GameCook.cpp).
// 요리는 허기를 더 채우고, 잠깐 몸에 힘을 준다 (버프)

enum DishKind
{
	DISH_GRILLED_FISH = 0,
	DISH_FISH_STEW,
	DISH_BAKED_POTATO,
	DISH_PUMPKIN_SOUP,
	DISH_VEG_STEW,
	DISH_FRUIT_PIE,
	DISH_BARLEY_BREAD,
	DISH_PORRIDGE,
	DISH_COUNT
};

enum BuffKind
{
	BUFF_NONE = -1,
	BUFF_ATK = 0,	// 공격 +3
	BUFF_SPEED,		// 걸음 +15%
	BUFF_REGEN,		// 체력이 두 배 빨리 찬다
	BUFF_FULL,		// 허기가 절반만 닳는다
	BUFF_COUNT
};

struct DishDef
{
	const char* key;			// 모델 item_<key>
	const char* name;
	int need[FOOD_COUNT];		// 재료 — 작물·과일 개수
	int fish;					// 물고기 몇 마리 (아무거나 — 싼 것부터 쓴다)
	int fruit;					// 과일 몇 개 (사과든 배든)
	int food, heal;
	int buff;					// BuffKind
	float buffSec;				// 실제 초
};

const DishDef& DishOf(int kind);
const char* BuffName(int buff);
