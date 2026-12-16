#include "stdafx.h"
#include "Game.h"
#include "Iso.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstring>

// 길잡이 — 지금 할 일 하나와 그쪽을 가리키는 화살표.
// 조작법을 늘어놓지 않고, 상황(허기·부상·이야기)에 맞춰 다음 행동 하나만 권한다.
// 왼쪽 위 장소 카드, F1 조작법, F3 개발 정보도 여기서 그린다.

static const int GUIDE_MEAL_PRICE = 6;	// 여관 한 끼 (GameFarm.cpp 의 MEAL_PRICE 와 같게)

static float Dist(float ax, float ay, float bx, float by)
{
	float dx = ax - bx, dy = ay - by;
	return sqrtf(dx * dx + dy * dy);
}

static int Tile(float v)
{
	return (int)floorf(v + 0.5f);
}

/* ---------- 고르기 ---------- */

void Game::GuideSet(const char* title, const char* how, bool target, float tx, float ty)
{
	strcpy_s(m_GuideTitle, title);
	strcpy_s(m_GuideHow, how);
	m_GuideHasTarget = target;
	m_GuideTX = tx;
	m_GuideTY = ty;
}

bool Game::GuideHasFood() const
{
	for (int f = 0; f < FOOD_COUNT; ++f)
		if (m_Food[f] > 0) return true;

	for (int d = 0; d < DISH_COUNT; ++d)
		if (m_Dish[d] > 0) return true;

	return m_BagN > 0;
}

// 둘레에서 열매가 달린 가장 가까운 과일나무
bool Game::GuideFruitTree(float* tx, float* ty)
{
	const int R = 18;
	int cx = Tile(m_PX), cy = Tile(m_PY);
	float bd = 1e9f;

	for (int y = cy - R; y <= cy + R; ++y)
	{
		for (int x = cx - R; x <= cx + R; ++x)
		{
			if (m_Sim.FruitTreeAt(x, y) < 0 || !m_Sim.FruitReady(x, y)) continue;

			float d = Dist((float)x, (float)y, m_PX, m_PY);
			if (d >= bd) continue;

			bd = d;
			*tx = (float)x;
			*ty = (float)y;
		}
	}

	return bd < 1e8f;
}

// 그 직책의 가장 가까운 주민
int Game::GuideNearestRole(int role)
{
	int best = -1;
	float bd = 1e9f;

	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		const Agent& a = m_Sim.At(i);
		if (a.role != role) continue;

		float d = Dist(a.x, a.y, m_PX, m_PY);
		if (d >= bd) continue;

		bd = d;
		best = i;
	}

	return best;
}

// 서장 — 아직 기록하지 않은 주민(elder 면 촌장) 중 가장 가까운 사람
int Game::GuideStoryNpc(bool elder)
{
	int best = -1;
	float bd = 1e9f;

	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		const Agent& a = m_Sim.At(i);
		if (a.authored < 0) continue;

		const Npc& n = m_World.npcs[a.authored];
		bool want = elder ? n.isElder : (n.recordId >= 0 && !m_Recorded[n.recordId]);
		if (!want) continue;

		float d = Dist(a.x, a.y, m_PX, m_PY);
		if (d >= bd) continue;

		bd = d;
		best = i;
	}

	return best;
}

// 지금 할 일을 고른다 — 급한 것(허기·부상)이 먼저, 그다음 처음 안내, 그다음 이야기
void Game::GuideUpdate(float dt)
{
	// 걸은 거리 — 순간이동(감옥·레벨 이동)은 세지 않는다
	float mv = Dist(m_PX, m_PY, m_GuideLastX, m_GuideLastY);
	if (mv < 2.f) m_GuideWalked += mv;
	m_GuideLastX = m_PX;
	m_GuideLastY = m_PY;

	m_GuideT -= dt;
	if (m_GuideT > 0.f) return;
	m_GuideT = 0.4f;

	m_GuideTitle[0] = 0;
	m_GuideHow[0] = 0;
	m_GuideHasTarget = false;

	if (m_Mode != MODE_TUTORIAL || m_Jailed || m_State == GS_END) return;

	char title[96];

	// 배고픔 — 먹을 것이 있으면 먹으라고, 없으면 어디서 구하는지
	if (m_Hunger < 30.f)
	{
		const char* t = (m_Hunger <= 0.f) ? "굶주리고 있다 — 체력이 깎인다" : "배가 고프다";

		if (GuideHasFood())
		{
			GuideSet(t, "[H] 를 눌러 가진 것을 먹자", false, 0.f, 0.f);
			return;
		}

		float fx, fy;
		if (GuideFruitTree(&fx, &fy))
		{
			GuideSet(t, "열매가 달린 과일나무 앞에서 [G] 로 따고, [H] 로 먹자", true, fx, fy);
			return;
		}

		int inn = GuideNearestRole(ROLE_INNKEEP);
		if (inn >= 0 && m_Stats.coins >= GUIDE_MEAL_PRICE)
		{
			GuideSet(t, "여관 주인 곁에서 [H] — 한 끼에 동전 6", true, m_Sim.At(inn).x, m_Sim.At(inn).y);
			return;
		}

		GuideSet(t, "물가에서 [R] 로 낚시하자 — 잡은 물고기도 [H] 로 먹는다", false, 0.f, 0.f);
		return;
	}

	// 크게 다쳤다
	if (m_Stats.hp < m_Stats.maxHp * 0.3f)
	{
		GuideSet("크게 다쳤다", "짐승은 마을 울타리 안으로 들어오지 못한다 — 마을로 피하자", false, 0.f, 0.f);
		return;
	}

	// 처음 — 걷기
	if (m_GuideWalked < 6.f)
	{
		GuideSet("주변을 둘러보자", "[W][A][S][D] 로 걷고, [Shift] 로 달린다", false, 0.f, 0.f);
		return;
	}

	const StoryState& s = m_Story;

	if (s.chapter == CH_PROLOGUE)
	{
		if (m_RecordCount < 3)
		{
			int who = GuideStoryNpc(false);
			sprintf_s(title, "마을의 결손을 기록하자  (%d / 3)", m_RecordCount);
			GuideSet(title, "붉은 표식이 있는 주민에게 다가가 [E] 로 말을 걸자", who >= 0,
					 who >= 0 ? m_Sim.At(who).x : 0.f, who >= 0 ? m_Sim.At(who).y : 0.f);
			return;
		}

		if (!m_Reported)
		{
			int who = GuideStoryNpc(true);
			GuideSet("촌장에게 보고하자", "광장의 촌장에게 다가가 [E] 로 말을 걸자", who >= 0,
					 who >= 0 ? m_Sim.At(who).x : 0.f, who >= 0 ? m_Sim.At(who).y : 0.f);
			return;
		}
	}

	if (s.chapter == CH_FOREST && !s.clue[CL_FOREST_ENTER])
	{
		GuideSet("유적으로 가자", "동쪽 성문 밖 돌계단에서 [E]", true, m_EntranceX, m_EntranceY);
		return;
	}

	if (s.chapter == CH_NAME && s.clue[CL_SELF_NAME] && !s.clue[CL_LEDGER_ZERO])
	{
		GuideSet("깊은 유적으로 가자", "같은 돌계단에서 [E] — 장부 0번을 찾는다", true, m_EntranceX, m_EntranceY);
		return;
	}

	// 나머지는 오른쪽 위 장부의 첫 미완료 항목을 그대로
	if (m_StoryNext[0]) GuideSet("다음 목표", m_StoryNext, false, 0.f, 0.f);
}

/* ---------- 그리기 ---------- */

// 창이 열려 있으면 길잡이는 숨긴다 — 창을 가리지 않도록
bool Game::GuidePanelOpen() const
{
	return m_KeeperOpen >= 0 || m_ShopAgent >= 0 || m_BoardOpen >= 0 || m_CookOpen || m_FestOpen >= 0 || m_DealOpen ||
		   m_FishOpen || m_FarmOpen || m_StatOpen || m_LedgerOpen || m_ShowKeys;
}

// 오른쪽 위 이야기 창 바로 아래 — 지금 할 일 한 줄과 하는 법 한 줄
void Game::DrawGuide()
{
	if (!m_GuideTitle[0] || m_State != GS_PLAY || GuidePanelOpen()) return;

	float hw = m_W * 0.5f;
	float tw = m_FB.Measure(m_GuideTitle), ww = m_F.Measure(m_GuideHow);
	float W = (tw > ww ? tw : ww) + 40.f;
	if (W < 430.f) W = 430.f;

	const float H = 60.f;
	float top = m_StoryPanelBottom - 8.f;
	float cx = hw - 18.f - W * 0.5f;
	float x0 = cx - W * 0.5f + 18.f;
	float p = 0.75f + 0.25f * sinf(m_Time * 3.f);

	m_R->Rect(cx, top - H * 0.5f, W, H, 0.050f, 0.044f, 0.030f, 0.82f);
	m_R->Rect(cx - W * 0.5f + 2.5f, top - H * 0.5f, 5.f, H, 0.95f * p, 0.70f * p, 0.28f * p, 1.f);

	m_FB.DrawShadowed(x0, top - 8.f, m_GuideTitle, 1.0f, 0.84f, 0.50f);
	m_F.DrawShadowed(x0, top - 36.f, m_GuideHow, 0.88f, 0.86f, 0.80f);

	if (m_GuideHasTarget) DrawGuideArrow();
}

// 목표가 화면 안이면 머리 위에서, 밖이면 화면 가장자리에서 그쪽을 가리킨다
void Game::DrawGuideArrow()
{
	float hw = m_W * 0.5f, hh = m_H * 0.5f;
	float sx, sy;
	ToScreen(m_GuideTX, m_GuideTY, &sx, &sy);

	float ux = sx * m_Zoom, uy = sy * m_Zoom;
	float p = 0.5f + 0.5f * sinf(m_Time * 4.f);
	float mx = hw - 70.f, my = hh - 70.f;

	if (fabsf(ux) < mx && fabsf(uy) < my)
	{
		float y = uy + 64.f * m_Zoom + p * 8.f;
		m_R->Tri(ux - 12.f, y + 18.f, ux + 12.f, y + 18.f, ux, y, 1.0f, 0.78f, 0.32f, 0.95f);
		return;
	}

	float len = sqrtf(ux * ux + uy * uy);
	if (len < 1.f) return;

	float dx = ux / len, dy = uy / len;
	float kx = mx / (fabsf(dx) + 0.0001f), ky = my / (fabsf(dy) + 0.0001f);
	float k = kx < ky ? kx : ky;
	float ax = dx * k, ay = dy * k;
	float px = -dy, py = dx;
	float tip = 20.f + p * 6.f;

	m_R->Tri(ax + dx * tip, ay + dy * tip, ax + px * 13.f, ay + py * 13.f, ax - px * 13.f, ay - py * 13.f, 1.0f, 0.78f,
			 0.32f, 0.95f);

	char buf[32];
	sprintf_s(buf, "%dm", (int)Dist(m_GuideTX, m_GuideTY, m_PX, m_PY));
	float w = m_F.Measure(buf);
	m_F.DrawShadowed(ax - dx * 30.f - w * 0.5f, ay - dy * 30.f + 9.f, buf, 1.0f, 0.86f, 0.60f);
}

// 왼쪽 위 — 어디에 있는지, 언제인지, 가진 것
void Game::DrawPlaceCard()
{
	float hw = m_W * 0.5f, hh = m_H * 0.5f;
	char l1[128], l2[192], l3[96];

	int pv = m_Sim.PlayerVillage();
	if (World_VillageAt(m_PX, m_PY) >= 0)
		sprintf_s(l1, "%s", World_Village(pv).name);
	else
		sprintf_s(l1, "길 위 · %s 근처", World_Village(pv).name);

	const WorldClock& c = m_Sim.Clock();
	int n = sprintf_s(l2, "%d일차 %02d:%02d · %s %d일째", c.day, c.minute / 60, c.minute % 60, SeasonName(m_Sim.Season()),
					  m_Sim.SeasonDay());
	if (m_Sim.FestivalNow()) n += sprintf_s(l2 + n, sizeof(l2) - n, " · 축제");
	if (WeatherName()[0]) n += sprintf_s(l2 + n, sizeof(l2) - n, " · %s", WeatherName());
	if (m_Sim.Speed() > 1) sprintf_s(l2 + n, sizeof(l2) - n, " · ×%d", m_Sim.Speed());

	sprintf_s(l3, "동전 %d     장부 조각 %d", m_Stats.coins, m_Fragments);

	float w = m_FB.Measure(l1);
	if (m_F.Measure(l2) > w) w = m_F.Measure(l2);
	if (m_F.Measure(l3) > w) w = m_F.Measure(l3);
	w += 36.f;

	const float H = 88.f;
	float cx = -hw + 14.f + w * 0.5f;

	m_R->Rect(cx, hh - 12.f - H * 0.5f, w, H, 0.026f, 0.034f, 0.038f, 0.86f);	// 진하게 — 뒤의 이름표가 비치지 않도록
	m_R->Rect(cx, hh - 12.f - H, w, 1.4f, 0.44f, 0.16f, 0.12f, 0.85f);

	m_FB.DrawShadowed(-hw + 30.f, hh - 20.f, l1, 0.92f, 0.84f, 0.70f);
	m_F.DrawShadowed(-hw + 30.f, hh - 50.f, l2, 0.70f, 0.70f, 0.64f);
	m_F.DrawShadowed(-hw + 30.f, hh - 72.f, l3, 0.80f, 0.74f, 0.56f);
}

// 왼쪽 아래 작은 안내, F1 이면 조작법 창
void Game::DrawKeyHelp()
{
	float hw = m_W * 0.5f, hh = m_H * 0.5f;

	if (!m_ShowKeys)
	{
		m_F.DrawShadowed(-hw + 22.f, -hh + 30.f, "[F1] 조작법", 0.52f, 0.54f, 0.50f);
		return;
	}

	static const char* LINES[] = {
		"이동  W A S D      달리기  Shift      회피  Space",
		"창 공격  J (누르고 있기)      밧줄  Q      주민 공격  F",
		"대화·조사  E      낚시  R      먹기  H",
		"농사  G (일구기·심기·물 주기·거두기·열매 따기)      농사 수첩  B",
		"요리  V (모닥불·여관)      능력  C      장부  Tab      수첩  L",
		"주민 정보  N      배속  T      확대  [ ]      모니터  M",
		"개발 정보  F3      창 닫기  Esc",
	};
	const int N = sizeof(LINES) / sizeof(LINES[0]);

	float W = 0.f;
	for (int i = 0; i < N; ++i)
		if (m_F.Measure(LINES[i]) > W) W = m_F.Measure(LINES[i]);
	W += 64.f;

	float H = 76.f + N * 28.f;
	m_R->Rect(0.f, 0.f, W, H, 0.024f, 0.032f, 0.036f, 0.95f);
	m_R->Rect(0.f, H * 0.5f - 44.f, W, 2.f, 0.50f, 0.17f, 0.12f, 1.f);

	float x0 = -W * 0.5f + 32.f, top = H * 0.5f;
	m_FB.DrawShadowed(x0, top - 12.f, "조작법", 0.86f, 0.48f, 0.36f);

	for (int i = 0; i < N; ++i) m_F.DrawShadowed(x0, top - 60.f - i * 28.f, LINES[i], 0.86f, 0.84f, 0.78f);

	const char* close = "[F1] 닫기";
	m_F.DrawShadowed(W * 0.5f - 24.f - m_F.Measure(close), top - 16.f, close, 0.50f, 0.52f, 0.50f);
}
