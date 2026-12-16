#include "stdafx.h"
#include "Game.h"
#include "Iso.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// 요리 — V
//   여관 주인 곁이나 내가 피운 모닥불 곁에서 요리 수첩이 열린다. 곁에 둘 다 없으면 눈앞에 모닥불을 피운다
//   (한 번에 하나, 실제 6분 타오른다). 재료가 갖춰진 요리를 W/S 로 골라 E 로 만든다.
//   요리는 H 로 먹을 때 날것보다 먼저 고른다 — 허기를 더 채우고 잠깐 힘이 난다

static const float FIRE_LIFE = 360.f;	// 모닥불이 타는 시간 (실제 초)
static const float COOK_T = 2.2f;		// 요리하는 동작

static const DishDef DISHES[DISH_COUNT] = {
	//                                       보리 밀 당근 감자 양배추 호박 사과 배   물고기 과일  허기 체력  버프       초
	{ "grilled_fish", "구운 생선", { 0, 0, 0, 0, 0, 0, 0, 0 }, 1, 0, 35, 15, BUFF_NONE, 0.f },
	{ "fish_stew", "생선 스튜", { 0, 0, 0, 1, 0, 0, 0, 0 }, 1, 0, 60, 25, BUFF_REGEN, 120.f },
	{ "baked_potato", "구운 감자", { 0, 0, 0, 1, 0, 0, 0, 0 }, 0, 0, 35, 8, BUFF_NONE, 0.f },
	{ "pumpkin_soup", "호박죽", { 0, 0, 0, 0, 0, 1, 0, 0 }, 0, 0, 80, 20, BUFF_ATK, 120.f },
	{ "vegetable_stew", "채소 스튜", { 0, 0, 1, 0, 1, 0, 0, 0 }, 0, 0, 70, 20, BUFF_SPEED, 120.f },
	{ "fruit_pie", "과일 파이", { 0, 1, 0, 0, 0, 0, 0, 0 }, 0, 2, 55, 12, BUFF_FULL, 240.f },
	{ "barley_bread", "보리빵", { 2, 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 45, 6, BUFF_NONE, 0.f },
	{ "porridge", "밀죽", { 0, 2, 0, 0, 0, 0, 0, 0 }, 0, 0, 40, 10, BUFF_REGEN, 90.f },
};

const DishDef& DishOf(int kind)
{
	return DISHES[(kind >= 0 && kind < DISH_COUNT) ? kind : 0];
}

const char* BuffName(int buff)
{
	switch (buff)
	{
	case BUFF_ATK:
		return "공격 +3";
	case BUFF_SPEED:
		return "걸음 +15%";
	case BUFF_REGEN:
		return "회복 두 배";
	case BUFF_FULL:
		return "허기 절반";
	default:
		return "";
	}
}

static float Dist(float ax, float ay, float bx, float by)
{
	return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

static int Tile(float v)
{
	return (int)floorf(v + 0.5f);
}

static bool Batchim(const char* word)
{
	size_t n = strlen(word);
	if (n < 3) return false;

	const unsigned char* p = (const unsigned char*)word + n - 3;
	int cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
	if (cp < 0xAC00 || cp > 0xD7A3) return false;

	return ((cp - 0xAC00) % 28) != 0;
}

/* ---------- 준비 ---------- */

void Game::CookInit()
{
	char name[48];
	for (int d = 0; d < DISH_COUNT; ++d)
	{
		sprintf_s(name, "item_%s", DISHES[d].key);
		m_DishModel[d] = m_R ? m_R->FindModel(name) : -1;
		m_Dish[d] = 0;
	}

	m_FireModel = m_R ? m_R->FindModel("campfire_cook") : -1;
	m_LogModel = m_R ? m_R->FindModel("log_01") : -1;
	m_FireT = 0.f;
	m_CookOpen = false;
	m_CookSel = 0;
	for (int b = 0; b < BUFF_COUNT; ++b) m_BuffT[b] = 0.f;
}

/* ---------- 버프 ---------- */

int Game::AtkNow() const
{
	return m_Stats.atk + (m_BuffT[BUFF_ATK] > 0.f ? 3 : 0);
}

float Game::SpeedBuffK() const
{
	return m_BuffT[BUFF_SPEED] > 0.f ? 1.15f : 1.f;
}

void Game::CookUpdate(float dt)
{
	for (int b = 0; b < BUFF_COUNT; ++b)
	{
		if (m_BuffT[b] <= 0.f) continue;

		m_BuffT[b] -= dt;
		if (m_BuffT[b] <= 0.f)
		{
			char buf[64];
			sprintf_s(buf, "%s 효과가 끝났다.", BuffName(b));
			Toast(buf);
		}
	}

	if (m_FireT > 0.f) m_FireT -= dt;

	// 불에서 멀어지면 수첩을 닫는다
	if (m_CookOpen && !CookNear()) m_CookOpen = false;
}

/* ---------- 요리 ---------- */

// 여관 주인 곁(2.6칸)이나 타고 있는 모닥불 곁(2.2칸)
bool Game::CookNear() const
{
	if (m_FireT > 0.f && Dist(m_FireX, m_FireY, m_PX, m_PY) < 2.2f) return true;

	static const int INN[1] = { ROLE_INNKEEP };
	return FishNearAgent(2.6f, INN, 1) >= 0;
}

int Game::FishCount() const
{
	return m_BagN;
}

bool Game::CanCook(int d) const
{
	const DishDef& D = DISHES[d];

	for (int f = 0; f < FOOD_COUNT; ++f)
		if (m_Food[f] < D.need[f]) return false;

	if (m_BagN < D.fish) return false;
	if (m_Food[FOOD_APPLE] + m_Food[FOOD_PEAR] < D.fruit + D.need[FOOD_APPLE] + D.need[FOOD_PEAR]) return false;

	return true;
}

void Game::CookDish(int d)
{
	const DishDef& D = DISHES[d];
	char buf[160];

	if (!CanCook(d))
	{
		sprintf_s(buf, "%s 재료가 모자라다.", D.name);
		Toast(buf);
		return;
	}

	for (int f = 0; f < FOOD_COUNT; ++f) m_Food[f] -= D.need[f];

	// 과일은 사과든 배든 — 많은 쪽부터
	for (int n = 0; n < D.fruit; ++n)
	{
		int k = (m_Food[FOOD_APPLE] >= m_Food[FOOD_PEAR]) ? FOOD_APPLE : FOOD_PEAR;
		--m_Food[k];
	}

	// 물고기는 가장 싼 것부터
	for (int n = 0; n < D.fish && m_BagN > 0; ++n)
	{
		int pick = 0;
		for (int i = 1; i < m_BagN; ++i)
			if (FishKindAt(m_Bag[i].kind).price < FishKindAt(m_Bag[pick].kind).price) pick = i;
		FishRemove(pick);
	}

	++m_Dish[d];
	FarmAnim(PC_COOK, 0, COOK_T);

	sprintf_s(buf, "%s%s 만들었다. (가진 것 %d)  H 로 먹으면 허기 +%d%s%s", D.name, Batchim(D.name) ? "을" : "를", m_Dish[d],
			  D.food, D.buff >= 0 ? " · " : "", D.buff >= 0 ? BuffName(D.buff) : "");
	Toast(buf);
}

bool Game::EatDish(int d)
{
	if (d < 0 || d >= DISH_COUNT || m_Dish[d] <= 0) return false;

	const DishDef& D = DISHES[d];
	--m_Dish[d];

	m_Hunger += (float)D.food;
	if (m_Hunger > 100.f) m_Hunger = 100.f;
	m_Stats.hp += D.heal;
	if (m_Stats.hp > m_Stats.maxHp) m_Stats.hp = m_Stats.maxHp;
	m_FishHp = m_Stats.hp;

	char buf[128];
	if (D.buff >= 0)
	{
		if (m_BuffT[D.buff] < D.buffSec) m_BuffT[D.buff] = D.buffSec;
		sprintf_s(buf, "%s%s 먹었다. 허기 +%d · %s %d초", D.name, Batchim(D.name) ? "을" : "를", D.food, BuffName(D.buff),
				  (int)D.buffSec);
	}
	else
		sprintf_s(buf, "%s%s 먹었다. 허기 +%d", D.name, Batchim(D.name) ? "을" : "를", D.food);

	Toast(buf);
	sprintf_s(buf, "+%d", D.heal);
	AddText(m_PX, m_PY, buf, 0.6f, 1.5f, 0.7f);
	FarmAnim(PC_EAT, 0, 0.8f);
	return true;
}

// V — 곁에 불이 있으면 수첩을 열고, 없으면 눈앞에 모닥불을 피운다
void Game::CookKey()
{
	if (m_Mode != MODE_TUTORIAL || m_Jailed || m_FarmT > 0.f) return;

	if (m_CookOpen)
	{
		m_CookOpen = false;
		return;
	}

	if (!CookNear())
	{
		float fx = m_PX + m_FaceX * 1.1f, fy = m_PY + m_FaceY * 1.1f;
		unsigned char g = MapG(Tile(fx), Tile(fy));

		if (MapBlocked(Tile(fx), Tile(fy)) || g == G_WATER || g == G_SHORE || g == G_MARSH)
		{
			Toast("여기서는 불을 피울 수 없다.");
			return;
		}

		if (m_Sim.Raining())
		{
			Toast("비가 와서 불이 붙지 않는다. 여관에서 요리하자.");
			return;
		}

		m_FireX = (float)Tile(fx);
		m_FireY = (float)Tile(fy);
		m_FireT = FIRE_LIFE;
		FarmAnim(PC_HARVEST, 3, 0.8f);
		SpawnPuff(m_FireX, m_FireY, 0);
		Toast("모닥불을 피웠다. 한동안 타오른다.");
	}

	m_CookOpen = true;
	m_CookSel = 0;
	m_VX = m_VY = 0.f;
}

void Game::CookPanelKey(unsigned char key)
{
	if (key == 'q' || key == 9 || key == 'v')
	{
		m_CookOpen = false;
		return;
	}

	if (key == 'w' && m_CookSel > 0) --m_CookSel;
	if (key == 's' && m_CookSel + 1 < DISH_COUNT) ++m_CookSel;
	if (key == 'e') CookDish(m_CookSel);
}

/* ---------- 그리기 ---------- */

// 데칼 단계 — 모닥불 (모델이 없으면 통나무 둘과 일렁이는 불꽃)
void Game::DrawCook()
{
	if (m_Mode != MODE_TUTORIAL || m_FireT <= 0.f) return;

	float sx, sy;
	ToScreen(m_FireX, m_FireY, &sx, &sy);
	if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) return;

	float mul, addR, addG, addB;
	MeshTint(m_FireX, m_FireY, sx, sy, &mul, &addR, &addG, &addB);

	// 꺼져 갈수록 작아진다
	float life = m_FireT / FIRE_LIFE;
	float k = (life < 0.15f) ? life / 0.15f : 1.f;
	float flick = 0.8f + 0.2f * sinf(m_Time * 13.f) * sinf(m_Time * 7.3f);

	if (m_FireModel >= 0)
		m_R->DrawModel(m_FireModel, m_FireX, m_FireY, 0.f, 0.f, 1.f, mul, addR, addG, addB);
	else if (m_LogModel >= 0)
	{
		m_R->DrawModel(m_LogModel, m_FireX, m_FireY, 0.f, 0.6f, 0.5f, mul, addR, addG, addB);
		m_R->DrawModel(m_LogModel, m_FireX, m_FireY, 0.f, 2.2f, 0.5f, mul, addR, addG, addB);
	}

	float d0 = m_R->Depth();
	m_R->SetBillboardAt(m_FireX, m_FireY);
	m_R->Ellipse(sx, sy + 4.f, 34.f * k * flick, 14.f * k * flick, 16, 1.0f, 0.45f, 0.12f, 0.18f);
	m_R->Ellipse(sx, sy + 12.f, 8.f * k, 14.f * k * flick, 10, 1.6f, 0.75f, 0.20f, 0.85f);
	m_R->Ellipse(sx, sy + 15.f, 4.f * k, 8.f * k * flick, 8, 1.9f, 1.3f, 0.5f, 0.9f);
	m_R->SetDepth(d0);
}

void Game::DrawCookPanel()
{
	char buf[200];
	float x0 = -320.f, top = 210.f;
	bool inn = !(m_FireT > 0.f && Dist(m_FireX, m_FireY, m_PX, m_PY) < 2.2f);

	m_R->Rect(0.f, 0.f, 700.f, 480.f, 0.030f, 0.024f, 0.020f, 0.96f);
	m_R->Rect(0.f, top - 26.f, 700.f, 2.f, 0.85f, 0.48f, 0.18f, 1.f);

	m_FB.DrawShadowed(x0, top, inn ? "요리 — 여관 부엌" : "요리 — 모닥불", 1.15f, 0.86f, 0.55f);

	float y = top - 56.f;
	for (int d = 0; d < DISH_COUNT; ++d, y -= 30.f)
	{
		const DishDef& D = DISHES[d];
		bool on = (m_CookSel == d), ok = CanCook(d);
		if (on) m_R->Rect(0.f, y - 8.f, 660.f, 26.f, 0.22f, 0.13f, 0.06f, 0.9f);

		// 재료 목록
		char need[96] = { 0 };
		size_t len = 0;
		for (int f = 0; f < FOOD_COUNT; ++f)
			if (D.need[f] > 0)
				len += sprintf_s(need + len, sizeof(need) - len, "%s%s %d", len ? " + " : "", FoodOf(f).name, D.need[f]);
		if (D.fruit > 0) len += sprintf_s(need + len, sizeof(need) - len, "%s과일 %d", len ? " + " : "", D.fruit);
		if (D.fish > 0) len += sprintf_s(need + len, sizeof(need) - len, "%s물고기 %d", len ? " + " : "", D.fish);

		sprintf_s(buf, "  %s (%d)   ←  %s      허기 +%d%s%s", D.name, m_Dish[d], need, D.food, D.buff >= 0 ? " · " : "",
				  D.buff >= 0 ? BuffName(D.buff) : "");

		float c = ok ? (on ? 1.25f : 0.95f) : 0.45f;
		m_F.DrawShadowed(x0, y, buf, c, c * 0.9f, c * 0.75f);
	}

	sprintf_s(buf, "가진 재료 — 물고기 %d · 과일 %d (사과·배) · 거둔 작물은 B 수첩에서", m_BagN, m_Food[FOOD_APPLE] + m_Food[FOOD_PEAR]);
	m_F.DrawShadowed(x0, -196.f, buf, 0.62f, 0.66f, 0.60f);
	m_F.DrawShadowed(x0, -220.f, "W/S 고르기    E 만들기    Q · V 닫기    — 만든 요리는 H 로 먹는다", 0.56f, 0.60f, 0.56f);
}
