#include "stdafx.h"
#include "Game.h"
#include "Iso.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// 계절과 축제 — 계절은 SimWorld 가 날짜로 정한다 (4일마다). 여기서는 보이는 것과 축제
//   봄·여름·가을 — 제철 작물은 제 빠르기, 아닌 것은 절반. 겨울 — 밭이 얼어 쉬고 과일도 열리지 않는다
//   나무·풀은 계절 모델이 있으면 바꿔 끼우고, 없으면 색을 입힌다. 화면 전체에도 계절 색을 옅게 깐다
//   축제 — 계절 마지막 날 10~20시, 마을마다 광장. 출품대(E)에서 큰 물고기 대회·수확 품평회

static const char* const FEST_NAME[SEASON_COUNT] = { "봄 꽃잔치", "여름 물놀이", "가을 걷이 잔치", "겨울 불꽃놀이" };

// 철마다 많이 오르는 물고기 (Fish.h 순서) — 비트 1 봄 2 여름 4 가을 8 겨울
static const int FISH_SEASON[FISH_KIND_COUNT] = { 1, 8, 1 | 4, 2, 1 | 4, 2, 4, 4, 2, 2, 1, 8, 8, 8 };

static float Dist(float ax, float ay, float bx, float by)
{
	return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

static unsigned int TileHash(int x, int y, unsigned int s)
{
	unsigned int h = (unsigned int)x * 73856093u ^ (unsigned int)y * 19349663u ^ s * 83492791u;
	h ^= h >> 13;
	h *= 0x5bd1e995u;
	h ^= h >> 15;
	return h;
}

/* ---------- 준비 ---------- */

void Game::SeasonInit()
{
	auto find = [this](const char* n) { return m_R ? m_R->FindModel(n) : -1; };

	// [나무][계절] — 참나무·자작나무·소나무·사과나무·배나무
	static const char* const N[5][SEASON_COUNT] = {
		{ "tree_oak_spring", 0, "tree_oak_autumn", "tree_oak_winter" },
		{ 0, 0, "tree_birch_autumn", "tree_birch_winter" },
		{ 0, 0, 0, "tree_pine_snow" },
		{ 0, 0, 0, "tree_apple_winter" },
		{ 0, 0, 0, "tree_pear_winter" },
	};

	for (int t = 0; t < 5; ++t)
		for (int s = 0; s < SEASON_COUNT; ++s) m_SeasonTree[t][s] = N[t][s] ? find(N[t][s]) : -1;

	m_SnowModel = find("snow_patch");
	m_GrassAutumn = find("grass_autumn");
	m_FrozenModel = find("crop_frozen");
	m_StallModel = find("festival_stall");
	if (m_StallModel < 0) m_StallModel = find("table");
	m_GarlandModel = find("festival_garland");
	m_PodiumModel = find("festival_podium");
	if (m_PodiumModel < 0) m_PodiumModel = find("crate");
	m_BonfireModel = find("bonfire_large");
	m_LanternModel = find("festival_lantern_string");
	m_BannerModel = find("banner");

	m_SeasonR = m_SeasonG = m_SeasonB = 1.f;
	m_FestOpen = -1;
	m_FestFishDay = m_FestCropDay = m_FestToastDay = -1;
	m_Ribbons = 0;
}

/* ---------- 계절 색 ---------- */

// 화면 전체에 옅게 — 봄 그대로, 여름 따뜻하게, 가을 붉게, 겨울 푸르게
void Game::SeasonFilter(float dt, float* r, float* g, float* b)
{
	static const float C[SEASON_COUNT][3] = {
		{ 1.f, 1.02f, 1.f }, { 1.03f, 1.02f, 0.96f }, { 1.07f, 0.98f, 0.88f }, { 0.93f, 0.98f, 1.08f } };

	int s = (m_Mode == MODE_TUTORIAL) ? m_Sim.Season() : SEASON_SPRING;
	float k = dt * 0.3f;
	if (k > 1.f) k = 1.f;

	m_SeasonR += (C[s][0] - m_SeasonR) * k;
	m_SeasonG += (C[s][1] - m_SeasonG) * k;
	m_SeasonB += (C[s][2] - m_SeasonB) * k;

	*r = m_SeasonR;
	*g = m_SeasonG;
	*b = m_SeasonB;
}

// 나무·풀의 계절 — 계절 모델이 있으면 그 번호, 없으면 -1 과 함께 색을 고친다.
// kind: 0 참나무 1 자작나무 2 소나무 3 사과나무 4 배나무 5 풀·꽃
int Game::SeasonLook(int kind, float* mul, float* addR, float* addG, float* addB) const
{
	if (m_Mode != MODE_TUTORIAL) return -1;

	int s = m_Sim.Season();

	if (kind < 5)
	{
		int id = m_SeasonTree[kind][s];
		if (id >= 0) return id;
	}

	if (kind == 5 && s == SEASON_AUTUMN && m_GrassAutumn >= 0) return m_GrassAutumn;

	switch (s)
	{
	case SEASON_AUTUMN:
		if (kind == 2) break;	// 소나무는 늘 푸르다
		*addR += 0.13f;
		*addG += 0.03f;
		*addB -= 0.04f;
		break;
	case SEASON_WINTER:
		*mul *= 0.88f;
		*addR += 0.12f;
		*addG += 0.13f;
		*addB += 0.16f;
		break;
	case SEASON_SUMMER:
		*addG += 0.02f;
		break;
	default:
		break;
	}

	return -1;
}

/* ---------- 땅 ---------- */

// 겨울 — 풀밭에 쌓인 눈. 화면 안의 칸 가운데 일곱에 하나
void Game::DrawSeasonGround()
{
	if (m_Mode != MODE_TUTORIAL || m_Sim.Season() != SEASON_WINTER) return;

	for (int ty = m_MinY; ty <= m_MaxY; ++ty)
	{
		for (int tx = m_MinX; tx <= m_MaxX; ++tx)
		{
			unsigned int h = TileHash(tx, ty, 4242u);
			if (h % 7 != 0) continue;

			unsigned char g = MapG(tx, ty);
			if (g != G_GRASS && g != G_DIRT) continue;

			float sx, sy;
			ToScreen((float)tx, (float)ty, &sx, &sy);
			if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

			float a = 1.f - FogT((float)tx, (float)ty);
			float ox = ((h >> 8) % 100) / 100.f - 0.5f, oy = ((h >> 16) % 100) / 100.f - 0.5f;

			if (m_SnowModel >= 0)
			{
				float mul, addR, addG, addB;
				MeshTint((float)tx, (float)ty, sx, sy, &mul, &addR, &addG, &addB);
				m_R->DrawModel(m_SnowModel, tx + ox * 0.5f, ty + oy * 0.5f, 0.f, (float)(h % 6), 0.6f + (h % 5) * 0.12f, mul,
							   addR, addG, addB, a);
			}
			else
			{
				float s = 0.7f + (h % 5) * 0.15f;
				m_R->Ellipse(sx + ox * 20.f, sy + oy * 10.f, 26.f * s, 11.f * s, 14, 0.86f, 0.90f, 0.95f, 0.75f * a);
				m_R->Ellipse(sx + ox * 20.f - 4.f, sy + oy * 10.f + 2.f, 15.f * s, 6.f * s, 10, 0.97f, 0.98f, 1.f, 0.6f * a);
			}
		}
	}
}

/* ---------- 축제 ---------- */

bool Game::FestPodium(int v, float* x, float* y) const
{
	Place p;
	if (!World_VillagePlace(v, PL_PLAZA, &p)) return false;

	*x = floorf(p.x);
	*y = floorf(p.y + p.radius - 1.f);
	return true;
}

int Game::FestNear(float range) const
{
	if (m_Mode != MODE_TUTORIAL || !m_Sim.FestivalNow()) return -1;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		float x, y;
		if (FestPodium(v, &x, &y) && Dist(x, y, m_PX, m_PY) < 2.4f) return v;
	}

	return -1;
}

// 이번 축제의 큰 물고기 기록 — 주민이 낸 것 가운데 가장 큰 것 (날짜·마을로 정해진다)
int Game::FestFishRecord(int v) const
{
	unsigned int h = TileHash(m_Sim.Clock().day, v, 77u);
	return 34 + (int)(h % 46);
}

void Game::SeasonUpdate()
{
	if (m_Mode != MODE_TUTORIAL) return;

	int day = m_Sim.Clock().day;
	if (m_Sim.FestivalNow() && m_FestToastDay != day)
	{
		m_FestToastDay = day;

		char buf[160];
		sprintf_s(buf, "오늘은 %s! 마을 광장 출품대에서 큰 물고기 대회와 수확 품평회가 열린다. (20시까지)",
				  FEST_NAME[m_Sim.Season()]);
		Toast(buf);
	}

	if (m_FestOpen >= 0 && FestNear(2.6f) < 0) m_FestOpen = -1;
}

void Game::FestKey(unsigned char key)
{
	int v = m_FestOpen;
	if (v < 0) return;

	if (key == 'q' || key == 9)
	{
		m_FestOpen = -1;
		return;
	}

	char buf[200];
	int day = m_Sim.Clock().day;
	int season = m_Sim.Season();

	// 1 — 가방에서 가장 큰 물고기
	if (key == '1')
	{
		if (m_FestFishDay == day)
		{
			Toast("이번 축제 물고기 대회에는 이미 냈다.");
			return;
		}

		int best = -1;
		for (int i = 0; i < m_BagN; ++i)
			if (best < 0 || m_Bag[i].cm > m_Bag[best].cm) best = i;

		if (best < 0)
		{
			Toast("낼 물고기가 없다. 낚시(R)로 잡아 오자.");
			return;
		}

		float cm = m_Bag[best].cm;
		int rec = FestFishRecord(v);
		m_FestFishDay = day;

		if (cm > rec)
		{
			m_Stats.coins += 30;
			++m_Ribbons;
			m_Sim.StoryFaction(FACTION_VILLAGE, 2.f);
			sprintf_s(buf, "%.0fcm — 주민 기록 %dcm 를 넘었다! 우승 상금 동전 30과 축제 리본을 받았다.", cm, rec);
			AddText(m_PX, m_PY, "+30", 1.6f, 1.4f, 0.5f);
		}
		else
			sprintf_s(buf, "%.0fcm — 주민 기록 %dcm 에 못 미쳤다. 다음 축제에 다시.", cm, rec);

		Toast(buf);
		return;
	}

	// 2 — 제철 작물 다섯
	if (key == '2')
	{
		if (m_FestCropDay == day)
		{
			Toast("이번 축제 품평회에는 이미 냈다.");
			return;
		}

		if (season == SEASON_WINTER)
		{
			Toast("겨울 축제에는 품평회가 없다. 저장해 둔 것은 겨울을 나는 데 쓰자.");
			return;
		}

		int have = 0;
		for (int c = 0; c < CROP_COUNT; ++c)
			if (CropInSeason(c, season)) have += m_Food[c];

		if (have < 5)
		{
			sprintf_s(buf, "제철 작물 다섯이 필요하다. (가진 것 %d)", have);
			Toast(buf);
			return;
		}

		// 많은 것부터 다섯을 낸다
		for (int n = 0; n < 5; ++n)
		{
			int pick = -1;
			for (int c = 0; c < CROP_COUNT; ++c)
				if (CropInSeason(c, season) && m_Food[c] > 0 && (pick < 0 || m_Food[c] > m_Food[pick])) pick = c;
			--m_Food[pick];
		}

		m_FestCropDay = day;
		m_Stats.coins += 25;
		++m_Ribbons;
		m_Sim.StoryFaction(FACTION_VILLAGE, 2.f);
		AddText(m_PX, m_PY, "+25", 1.6f, 1.4f, 0.5f);
		Toast("품평회에 제철 작물 다섯을 냈다. 상금 동전 25와 축제 리본을 받았다.");
	}
}

/* ---------- 그리기 ---------- */

// 데칼 단계 — 축제 날 광장의 좌판·만국기·출품대·모닥불
void Game::DrawFestival()
{
	if (m_Mode != MODE_TUTORIAL || !m_Sim.FestivalNow()) return;

	int h = m_Sim.Clock().Hour();

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		Place p;
		if (!World_VillagePlace(v, PL_PLAZA, &p)) continue;

		float sx, sy;
		ToScreen(p.x, p.y, &sx, &sy);
		if (sx < -m_CullX - 300.f || sx > m_CullX + 300.f || sy < -m_CullY - 200.f || sy > m_CullY + 200.f) continue;

		float mul, addR, addG, addB;
		MeshTint(p.x, p.y, sx, sy, &mul, &addR, &addG, &addB);
		float r = p.radius;

		// 좌판 둘 — 광장 왼쪽 위·오른쪽 아래
		m_R->DrawModel(m_StallModel, p.x - r, p.y - r + 1.f, 0.f, 0.f, 1.f, mul, addR, addG, addB);
		m_R->DrawModel(m_StallModel, p.x + r - 1.f, p.y + r, 0.f, 3.1416f, 1.f, mul, addR, addG, addB);

		// 만국기 — 모델이 없으면 깃발 넷
		if (m_GarlandModel >= 0)
		{
			m_R->DrawModel(m_GarlandModel, p.x - r * 0.5f, p.y, 0.f, 0.f, 1.f, mul, addR, addG, addB);
			m_R->DrawModel(m_GarlandModel, p.x + r * 0.5f, p.y, 0.f, 0.f, 1.f, mul, addR, addG, addB);
		}
		else if (m_BannerModel >= 0)
		{
			for (int k = 0; k < 4; ++k)
				m_R->DrawModel(m_BannerModel, p.x - r + 1.f + k * (2.f * r - 2.f) / 3.f, p.y - r, 0.f, 0.f, 0.9f, mul, addR,
							   addG, addB);
		}

		// 저녁 — 초롱 줄은 기둥이 없어 만국기 기둥(양 끝 ±2m, 높이 2.45m)에 같이 건다
		if (m_LanternModel >= 0 && m_GarlandModel >= 0 && h >= 17)
		{
			m_R->DrawModel(m_LanternModel, p.x - r * 0.5f, p.y, 0.f, 0.f, 1.f, mul, addR, addG, addB);
			m_R->DrawModel(m_LanternModel, p.x + r * 0.5f, p.y, 0.f, 0.f, 1.f, mul, addR, addG, addB);
		}

		// 출품대
		float fx, fy;
		if (FestPodium(v, &fx, &fy))
		{
			m_R->DrawModel(m_PodiumModel, fx, fy, 0.f, 0.f, 1.f, mul, addR, addG, addB);

			if (Dist(fx, fy, m_PX, m_PY) < 7.f)
			{
				float px, py;
				ToScreen(fx, fy, &px, &py);
				float d0 = m_R->Depth();
				m_R->SetBillboardAt(fx, fy);
				char buf[64];
				sprintf_s(buf, "[E] %s 출품대", FEST_NAME[m_Sim.Season()]);
				m_F.DrawShadowed(px - m_F.Measure(buf) * 0.5f, py + 56.f, buf, 1.3f, 1.1f, 0.6f, 0.95f);
				m_R->SetDepth(d0);
			}
		}

		// 저녁 — 큰 모닥불
		if (h >= 17 && m_BonfireModel >= 0)
			m_R->DrawModel(m_BonfireModel, p.x + r * 0.5f, p.y - r * 0.5f, 0.f, 0.f, 1.f, mul, addR, addG, addB);
	}
}

void Game::DrawFestPanel()
{
	int v = m_FestOpen;
	if (v < 0) return;

	char buf[200];
	float x0 = -300.f, top = 170.f;
	int day = m_Sim.Clock().day, season = m_Sim.Season();

	m_R->Rect(0.f, 0.f, 660.f, 380.f, 0.030f, 0.026f, 0.020f, 0.96f);
	m_R->Rect(0.f, top - 26.f, 660.f, 2.f, 0.95f, 0.70f, 0.25f, 1.f);

	sprintf_s(buf, "%s — %s 출품대", FEST_NAME[season], World_Village(v).name);
	m_FB.DrawShadowed(x0, top, buf, 1.2f, 0.95f, 0.55f);
	sprintf_s(buf, "축제 리본 %d", m_Ribbons);
	m_F.DrawShadowed(170.f, top + 4.f, buf, 1.2f, 1.0f, 0.5f);

	float best = 0.f;
	for (int i = 0; i < m_BagN; ++i)
		if (m_Bag[i].cm > best) best = m_Bag[i].cm;

	float y = top - 60.f;
	sprintf_s(buf, "1  큰 물고기 대회 — 주민 기록 %dcm · 내 가방에서 가장 큰 것 %.0fcm  %s", FestFishRecord(v), best,
			  m_FestFishDay == day ? "(냄)" : "");
	m_F.DrawShadowed(x0, y, buf, 0.95f, 0.92f, 0.80f);
	m_F.DrawShadowed(x0 + 22.f, y - 24.f, "기록을 넘으면 상금 30 · 리본", 0.6f, 0.64f, 0.6f);

	y -= 70.f;
	int have = 0;
	char list[96] = { 0 };
	size_t len = 0;
	for (int c = 0; c < CROP_COUNT; ++c)
	{
		if (!CropInSeason(c, season)) continue;
		have += m_Food[c];
		len += sprintf_s(list + len, sizeof(list) - len, "%s%s", len ? "·" : "", FoodOf(c).name);
	}

	if (season == SEASON_WINTER)
		sprintf_s(buf, "2  수확 품평회 — 겨울에는 없다");
	else
		sprintf_s(buf, "2  수확 품평회 — 제철 작물 다섯 (가진 것 %d)  %s", have, m_FestCropDay == day ? "(냄)" : "");
	m_F.DrawShadowed(x0, y, buf, 0.95f, 0.92f, 0.80f);

	if (season != SEASON_WINTER)
	{
		sprintf_s(buf, "제철: %s — 상금 25 · 리본", list);
		m_F.DrawShadowed(x0 + 22.f, y - 24.f, buf, 0.6f, 0.64f, 0.6f);
	}

	m_F.DrawShadowed(x0, -160.f, "1 · 2 내기    Q 닫기    — 축제마다 한 번씩", 0.56f, 0.60f, 0.56f);
}

// 플레이어가 낚는 물고기 — 제철이면 두 배로 잘 오른다 (GameFish.cpp FishRoll)
float Game::FishSeasonK(int kind) const
{
	if (m_Mode != MODE_TUTORIAL || kind < 0 || kind >= FISH_KIND_COUNT) return 1.f;

	return (FISH_SEASON[kind] & (1 << m_Sim.Season())) ? 2.f : 1.f;
}
