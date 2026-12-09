#include "stdafx.h"
#include "Game.h"
#include "Iso.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// 농사·허기·비 — 플레이어 쪽 (밭과 작물의 상태는 SimFarm.cpp)
//   G  눈앞 칸에 맞는 일 하나 — 거두기, 시든 것 걷기, 물 주기, 심기, 열매 따기, 물 긷기, 밭 일구기
//   H  먹기 — 허기에 가장 알맞은 것부터. 먹을 것이 없으면 여관에서 사 먹는다
//   B  농사 수첩 — 1~6 으로 심을 씨앗을 고른다
//   E  농부에게 — 씨앗 사기, 마을 밭 빌리기, 거둔 것 팔기

static const float HUNGER_PER_MIN = 100.f / 1200.f;	// 배부른 뒤 스무 시간이면 바닥 — 하루 한 끼
static const float STARVE_GRACE = 120.f;				// 바닥난 뒤 두 시간은 버틴다
static const int MEAL_PRICE = 6;						// 여관 한 끼
static const float CROP_VIS = 1.3f;						// 작물 모델 배율 — 사람 모델과 같이 조금 크게
static const float POP_H = 0.24f;						// 튀어 오르는 거둔 것의 높이 (타일) — 실제 크기는 너무 작다

static float Rnd01()
{
	return rand() / (float)RAND_MAX;
}

static float Dist(float ax, float ay, float bx, float by)
{
	return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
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

static const char* Eul(const char* w)
{
	return Batchim(w) ? "을" : "를";
}

static int Tile(float v)
{
	return (int)floorf(v + 0.5f);
}

/* ---------- 준비 ---------- */

void Game::FarmLoadModels()
{
	char name[48];

	for (int k = 0; k < CROP_COUNT; ++k)
	{
		for (int s = 0; s < 3; ++s)
		{
			sprintf_s(name, "crop_%s_%d", FoodOf(k).key, s + 1);
			m_CropModel[k][s] = m_R ? m_R->FindModel(name) : -1;
		}
	}

	for (int f = 0; f < FOOD_COUNT; ++f)
	{
		sprintf_s(name, "item_%s", FoodOf(f).key);
		m_ItemModel[f] = m_R ? m_R->FindModel(name) : -1;
	}

	static const char* const TREE[FRUIT_COUNT] = { "tree_apple", "tree_pear" };
	for (int f = 0; f < FRUIT_COUNT; ++f)
	{
		m_TreeModel[f] = m_R ? m_R->FindModel(TREE[f]) : -1;
		sprintf_s(name, "%s_fruit", TREE[f]);
		m_FruitModel[f] = m_R ? m_R->FindModel(name) : -1;
	}

	m_SproutModel = m_R ? m_R->FindModel("crop_sprout") : -1;
	m_WitherModel = m_R ? m_R->FindModel("crop_withered") : -1;
	m_AppleModel = m_R ? m_R->FindModel("apple") : -1;
	m_LoafModel = m_R ? m_R->FindModel("loaf") : -1;
	m_HayModel = m_R ? m_R->FindModel("haybale") : -1;
	m_SackModel = m_R ? m_R->FindModel("sack") : -1;

	m_HoePart = (m_R && m_HumanSet >= 0) ? m_R->FindSkinPart(m_HumanSet, "weapon_hoe") : -1;
	m_CanPart = (m_R && m_HumanSet >= 0) ? m_R->FindSkinPart(m_HumanSet, "weapon_watering_can") : -1;
}

// 처음 가진 것 — 보리 씨 넷, 당근 씨 둘, 반쯤 찬 물뿌리개. 괭이는 늘 들고 다닌다
void Game::FarmInitPlayer()
{
	for (int k = 0; k < CROP_COUNT; ++k) m_Seeds[k] = 0;
	for (int f = 0; f < FOOD_COUNT; ++f) m_Food[f] = 0;

	m_Seeds[CROP_BARLEY] = 4;
	m_Seeds[CROP_CARROT] = 2;
	m_SeedSel = CROP_BARLEY;
	m_Can = CAN_MAX / 2;
	m_Hunger = 80.f;
	m_StarveMin = 0.f;
	m_StarveDmg = 0.f;
	m_HungerWarn = 0;
	m_LastMinute = -1;

	// 괭이·물뿌리개를 든 모습 — 창을 내려놓고 든다
	m_PlayerLookHoe = m_PlayerLookBare;
	m_PlayerLookCan = m_PlayerLookBare;
	if (m_HoePart >= 0 && m_PlayerLookHoe.n < 16) m_PlayerLookHoe.parts[m_PlayerLookHoe.n++] = m_HoePart;
	if (m_CanPart >= 0 && m_PlayerLookCan.n < 16) m_PlayerLookCan.parts[m_PlayerLookCan.n++] = m_CanPart;

	for (int i = 0; i < 320; ++i)
	{
		RainDrop& d = m_Drops[i];
		d.x = (Rnd01() - 0.5f) * (m_W + 300.f);
		d.y = (Rnd01() - 0.5f) * m_H;
		d.len = 14.f + Rnd01() * 18.f;
		d.endY = (Rnd01() - 0.5f) * m_H;
	}
}

/* ---------- 갱신 ---------- */

void Game::FarmUpdate(float dt)
{
	// 허기 — 게임 시각을 따른다 (배속을 올리면 그만큼 빨리 배고프다). 유적 안은 실제 시간 × 2분
	if (m_Mode == MODE_TUTORIAL)
	{
		int now = SimMinutes();
		int d = (m_LastMinute < 0) ? 0 : now - m_LastMinute;
		if (d < 0 || d > 600) d = 0;
		m_LastMinute = now;

		if (!m_Jailed && d > 0) HungerTick((float)d);
	}
	else
	{
		m_LastMinute = -1;
		HungerTick(dt * 2.f);
	}

	if (m_FarmT > 0.f) m_FarmT -= dt;

	for (int i = 0; i < 8; ++i)
		if (m_Pops[i].t < 1.f) m_Pops[i].t += dt;

	// 비 — 빗줄기는 서서히 굵어지고 서서히 가늘어진다
	bool rain = (m_Mode == MODE_TUTORIAL) && m_Sim.Raining();
	if (rain != m_WasRaining)
	{
		Toast(rain ? "비가 내린다. 밭이 모두 젖는다." : "비가 그쳤다.");
		m_WasRaining = rain;
	}

	float target = rain ? 1.f : 0.f;
	m_RainK += (target - m_RainK) * (dt * 0.5f > 1.f ? 1.f : dt * 0.5f);
	if (!rain && m_RainK < 0.01f) m_RainK = 0.f;

	if (m_RainK > 0.f)
	{
		float hw = m_W * 0.5f, hh = m_H * 0.5f;

		for (int i = 0; i < 320; ++i)
		{
			RainDrop& d = m_Drops[i];
			d.y -= 1050.f * dt;
			d.x -= 240.f * dt;

			if (d.y < d.endY)
			{
				// 떨어진 자리에 물방울이 튄다
				if (i < (int)(320 * m_RainK) && (i & 3) == 0)
				{
					Splash& s = m_Splash[m_SplashHead];
					s.x = d.x;
					s.y = d.endY;
					s.t = 0.f;
					m_SplashHead = (m_SplashHead + 1) % 48;
				}

				d.y = hh + Rnd01() * 80.f;
				d.x = (Rnd01() - 0.5f) * (m_W + 300.f) + 120.f;
				d.endY = (Rnd01() - 0.5f) * m_H * 1.1f;
			}

			if (d.x < -hw - 200.f) d.x += m_W + 300.f;
		}

		for (int i = 0; i < 48; ++i)
			if (m_Splash[i].t < 1.f) m_Splash[i].t += dt;
	}

	// 머리 위 안내 — 눈앞 칸에서 G 로 할 수 있는 일
	m_FarmHint[0] = 0;
	if (m_Mode != MODE_TUTORIAL || m_Jailed || m_FishState != FS_NONE) return;

	int tx = Tile(m_PX + m_FaceX * 0.8f), ty = Tile(m_PY + m_FaceY * 0.8f);
	int pi = m_Sim.PlotAtTile(tx, ty);
	if (pi < 0) pi = m_Sim.PlotAtTile(Tile(m_PX), Tile(m_PY));

	if (pi >= 0)
	{
		const Plot& p = m_Sim.PlotAt(pi);
		bool mine = (p.owner == PLOT_PLAYER);

		if (p.crop >= 0 && p.withered)
			sprintf_s(m_FarmHint, "[G] 시든 %s 걷기", FoodOf(p.crop).name);
		else if (p.crop >= 0 && p.flat)
			sprintf_s(m_FarmHint, "[G] 쓰러진 %s 일으키기", FoodOf(p.crop).name);
		else if (p.crop >= 0 && p.grow >= 1.f)
			sprintf_s(m_FarmHint, mine ? "[G] %s 거두기" : "[G] %s 서리 (남의 밭)", FoodOf(p.crop).name);
		else if (p.crop >= 0 && p.water <= 0.f)
			sprintf_s(m_FarmHint, "[G] 물 주기 — %s %d%%", FoodOf(p.crop).name, (int)(p.grow * 100.f));
		else if (p.crop >= 0)
			sprintf_s(m_FarmHint, "%s %d%% · 촉촉함", FoodOf(p.crop).name, (int)(p.grow * 100.f));
		else if (mine)
			sprintf_s(m_FarmHint, "[G] %s 심기 (%d)", FoodOf(m_SeedSel).name, m_Seeds[m_SeedSel]);
		return;
	}

	// 열매가 달린 나무
	for (int dy = -2; dy <= 2; ++dy)
	{
		for (int dx = -2; dx <= 2; ++dx)
		{
			int x = Tile(m_PX) + dx, y = Tile(m_PY) + dy;
			int k = m_Sim.FruitTreeAt(x, y);
			if (k < 0 || Dist((float)x, (float)y, m_PX, m_PY) > 1.7f || !m_Sim.FruitReady(x, y)) continue;

			sprintf_s(m_FarmHint, "[G] %s 따기", FoodOf(FOOD_APPLE + k).name);
			return;
		}
	}

	if (m_Can < CAN_MAX && NearWaterSource()) sprintf_s(m_FarmHint, "[G] 물뿌리개 채우기 (%d/%d)", m_Can, CAN_MAX);

	// 사육장 거름
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		const World::Ranch& r = m_World.RanchOf(v);
		if (r.ok && m_RanchManure[v] > 0 && Dist((float)r.gx, (float)r.gy, m_PX, m_PY) < 2.2f)
			sprintf_s(m_FarmHint, "[G] 거름 모으기 (%d)", m_RanchManure[v]);
	}
}

void Game::HungerTick(float minutes)
{
	// 과일 파이를 먹었으면 허기가 절반만 닳는다
	m_Hunger -= minutes * HUNGER_PER_MIN * (m_BuffT[BUFF_FULL] > 0.f ? 0.5f : 1.f);
	if (m_Hunger < 0.f) m_Hunger = 0.f;

	if (m_Hunger > 0.f)
	{
		m_StarveMin = 0.f;
		m_StarveDmg = 0.f;

		if (m_Hunger < 30.f && m_HungerWarn < 1)
		{
			Toast("배가 고프다. H 로 무언가 먹자.");
			m_HungerWarn = 1;
		}
		if (m_Hunger >= 30.f) m_HungerWarn = 0;
		return;
	}

	if (m_HungerWarn < 2)
	{
		Toast("굶주리고 있다! 이대로 오래 가면 체력이 깎인다.");
		m_HungerWarn = 2;
	}

	// 굶은 지 두 시간이 지나면 10분마다 최대 체력의 2%씩
	m_StarveMin += minutes;
	if (m_StarveMin < STARVE_GRACE) return;

	float per10 = m_Stats.maxHp * 0.02f;
	if (per10 < 1.f) per10 = 1.f;

	m_StarveDmg += per10 * minutes / 10.f;
	int n = (int)m_StarveDmg;
	if (n <= 0) return;

	m_StarveDmg -= (float)n;
	m_Stats.hp -= n;
	m_HurtFlash = 0.35f;

	char buf[24];
	sprintf_s(buf, "-%d", n);
	AddText(m_PX, m_PY, buf, 1.1f, 0.6f, 0.3f);

	if (m_Stats.hp <= 0)
	{
		PlayerDown();
		Toast("굶주려 쓰러졌다. 누군가 죽을 떠먹여 주었다.");
	}
}

/* ---------- 행동 ---------- */

// 클립이 없으면 비슷한 동작으로 — 괭이·거두기는 공격, 물 주기는 낚싯대 든 자세, 따기는 밧줄 던지기
void Game::FarmAnim(int clip, int tool, float len)
{
	m_FarmClip = (clip >= 0 && clip < PC_COUNT) ? m_PClip[clip] : -1;
	m_FarmFallback = -1;

	if (clip == PC_HOE || clip == PC_HARVEST) m_FarmFallback = m_HClip[HC_ATTACK];
	if (clip == PC_WATER) m_FarmFallback = m_PClip[PC_HOLD];
	if (clip == PC_PICK) m_FarmFallback = m_PClip[PC_ROPE];
	if (clip == PC_COOK) m_FarmFallback = (m_PClip[PC_HARVEST] >= 0) ? m_PClip[PC_HARVEST] : m_PClip[PC_HOLD];
	if (clip == PC_SEAL) m_FarmFallback = m_PClip[PC_HOLD];

	m_FarmTool = tool;
	m_FarmT = len;
	m_VX = m_VY = 0.f;
}

void Game::FarmPop(float x, float y, int food)
{
	for (int i = 0; i < 8; ++i)
	{
		if (m_Pops[i].t < 1.f) continue;

		m_Pops[i].x = x;
		m_Pops[i].y = y;
		m_Pops[i].t = 0.f;
		m_Pops[i].food = food;
		return;
	}
}

bool Game::NearWaterSource() const
{
	int cx = Tile(m_PX), cy = Tile(m_PY);
	Game* self = const_cast<Game*>(this);

	for (int dy = -2; dy <= 2; ++dy)
	{
		for (int dx = -2; dx <= 2; ++dx)
		{
			int x = cx + dx, y = cy + dy;
			if (Dist((float)x, (float)y, m_PX, m_PY) > 1.8f) continue;

			unsigned char g = self->MapG(x, y);
			if (g == G_WATER || self->MapO(x, y) == O_WELL) return true;
		}
	}

	return false;
}

bool Game::Tillable(int x, int y, const char** why)
{
	*why = 0;

	if (World_VillageAt((float)x, (float)y) >= 0)
	{
		*why = "마을 안 땅은 함부로 일굴 수 없다. 농부에게 밭을 빌리자.";
		return false;
	}

	unsigned char g = MapG(x, y), o = MapO(x, y);
	if (g != G_GRASS && g != G_DIRT)
	{
		*why = "여기는 밭을 일굴 수 없는 땅이다.";
		return false;
	}

	if ((o != O_NONE && o != O_TUFT && o != O_FLOWER) || MapBlocked(x, y))
	{
		*why = "걸리는 것이 있어 일굴 수 없다.";
		return false;
	}

	if (m_Sim.WildPlotCount() >= WILD_PLOT_MAX)
	{
		*why = "들판 밭은 더 늘릴 수 없다. 마을 밭을 빌리자.";
		return false;
	}

	return true;
}

int Game::FoodTotal() const
{
	int n = 0;
	for (int f = 0; f < FOOD_COUNT; ++f) n += m_Food[f];

	return n;
}

void Game::FarmKey()
{
	if (m_Mode != MODE_TUTORIAL || m_FarmT > 0.f) return;

	char buf[200];
	int tx = Tile(m_PX + m_FaceX * 0.8f), ty = Tile(m_PY + m_FaceY * 0.8f);
	int pi = m_Sim.PlotAtTile(tx, ty);

	if (pi < 0)
	{
		int cx = Tile(m_PX), cy = Tile(m_PY);
		pi = m_Sim.PlotAtTile(cx, cy);
		if (pi >= 0)
		{
			tx = cx;
			ty = cy;
		}
	}

	/* 밭 */
	if (pi >= 0)
	{
		const Plot& p = m_Sim.PlotAt(pi);
		bool mine = (p.owner == PLOT_PLAYER);

		if (p.crop >= 0 && p.withered)
		{
			sprintf_s(buf, "시든 %s%s 걷어냈다.", FoodOf(p.crop).name, Eul(FoodOf(p.crop).name));
			m_Sim.ClearPlot(pi);
			FarmAnim(PC_HOE, 1, 0.6f);
			Toast(buf);
			return;
		}

		// 폭풍에 쓰러진 작물 — 누구 밭이든 일으켜 줄 수 있다
		if (p.crop >= 0 && p.flat)
		{
			m_Sim.RaisePlot(pi);
			FarmAnim(PC_HARVEST, 3, 0.6f);
			sprintf_s(buf, "쓰러진 %s%s 일으켜 세웠다. 다시 자란다.", FoodOf(p.crop).name, Eul(FoodOf(p.crop).name));
			Toast(buf);
			return;
		}

		if (p.crop >= 0 && p.grow >= 1.f)
		{
			int crop = 0;
			bool seen = false;
			int n = m_Sim.HarvestPlot(pi, &crop, &seen);
			if (n <= 0) return;

			m_Food[crop] += n;
			FarmPop((float)tx, (float)ty, crop);
			FarmAnim(PC_HARVEST, 3, 0.7f);

			const char* nm = FoodOf(crop).name;
			if (mine)
				sprintf_s(buf, "%s %d개를 거뒀다.", nm, n);
			else if (seen)
				sprintf_s(buf, "%s %d개를 서리했다… 누군가 봤다!", nm, n);
			else
				sprintf_s(buf, "%s %d개를 몰래 서리했다.", nm, n);
			Toast(buf);

			sprintf_s(buf, "+%d %s", n, nm);
			AddText((float)tx, (float)ty, buf, 0.9f, 1.3f, 0.6f);
			return;
		}

		if (p.crop >= 0)
		{
			if (p.water <= 0.f && m_Can > 0)
			{
				m_Sim.WaterPlot(pi);
				--m_Can;
				FarmAnim(PC_WATER, 2, 0.8f);
				SpawnPuff((float)tx, (float)ty, 1);

				sprintf_s(buf, "물을 줬다. (물뿌리개 %d/%d)", m_Can, CAN_MAX);
				Toast(buf);
				return;
			}

			if (m_Can < CAN_MAX && NearWaterSource())
			{
				m_Can = CAN_MAX;
				FarmAnim(PC_WATER, 2, 0.6f);
				Toast("물뿌리개에 물을 가득 채웠다.");
				return;
			}

			if (p.water <= 0.f)
			{
				Toast("물뿌리개가 비었다. 물가나 우물 곁에서 G 로 물을 긷자.");
				return;
			}

			int hours = (int)((1.f - p.grow) * FoodOf(p.crop).days * 24.f + 0.99f);
			sprintf_s(buf, "%s — %d%% 자람. 물기가 있는 채로 %d시간쯤 더.", FoodOf(p.crop).name, (int)(p.grow * 100.f),
					  hours);
			Toast(buf);
			return;
		}

		// 빈 밭
		if (!mine)
		{
			if (p.owner >= 0)
				sprintf_s(buf, "%s의 밭이다.", m_Sim.At(p.owner).name);
			else
				sprintf_s(buf, "마을 밭이다. 농부에게 빌리면 심을 수 있다. (E)");
			Toast(buf);
			return;
		}

		// 겨울에는 언 땅이라 심을 수 없다
		if (m_Sim.Season() == SEASON_WINTER)
		{
			Toast("겨울이라 땅이 얼었다. 봄이 오면 심자.");
			return;
		}

		if (m_Seeds[m_SeedSel] <= 0)
		{
			// 고른 씨앗이 떨어졌으면 남은 씨앗으로 바꾼다
			int k = -1;
			for (int c = 0; c < CROP_COUNT && k < 0; ++c)
				if (m_Seeds[c] > 0) k = c;

			if (k < 0)
			{
				Toast("씨앗이 없다. 농부에게서 사자.");
				return;
			}

			m_SeedSel = k;
		}

		m_Sim.PlantPlot(pi, m_SeedSel);
		--m_Seeds[m_SeedSel];
		FarmAnim(PC_HOE, 1, 0.6f);

		// 거름이 있으면 하나 쓴다
		bool fert = m_Manure > 0;
		if (fert)
		{
			m_Sim.FertilizePlot(pi);
			--m_Manure;
		}

		const char* nm = FoodOf(m_SeedSel).name;
		if (m_Sim.Raining())
			sprintf_s(buf, "%s 씨앗을 심었다%s. 비가 와서 물은 안 줘도 된다. (남은 씨앗 %d)", nm, fert ? " — 거름도 줬다" : "",
					  m_Seeds[m_SeedSel]);
		else
			sprintf_s(buf, "%s 씨앗을 심었다%s. 물을 주자. (남은 씨앗 %d)", nm, fert ? " — 거름도 줬다" : "", m_Seeds[m_SeedSel]);

		if (!CropInSeason(m_SeedSel, m_Sim.Season()))
			sprintf_s(buf, "%s 씨앗을 심었다%s — %s에는 제철이 아니라 절반 빠르기로 자란다. (남은 씨앗 %d)", nm,
					  fert ? " (거름)" : "", SeasonName(m_Sim.Season()), m_Seeds[m_SeedSel]);
		Toast(buf);
		return;
	}

	/* 과일나무 — 둘레에서 가장 가까운, 열매가 달린 나무 */
	int bx = 0, by = 0, kind = -1;
	bool bare = false;
	float bd = 1.7f;

	for (int dy = -2; dy <= 2; ++dy)
	{
		for (int dx = -2; dx <= 2; ++dx)
		{
			int x = Tile(m_PX) + dx, y = Tile(m_PY) + dy;
			int k = m_Sim.FruitTreeAt(x, y);
			float d = Dist((float)x, (float)y, m_PX, m_PY);
			if (k < 0 || d > bd) continue;

			if (!m_Sim.FruitReady(x, y))
			{
				bare = true;
				continue;
			}

			bd = d;
			bx = x;
			by = y;
			kind = k;
		}
	}

	if (kind >= 0)
	{
		int n = m_Sim.PickFruit(bx, by);
		int food = FOOD_APPLE + kind;
		m_Food[food] += n;
		FarmPop((float)bx, (float)by, food);
		FarmAnim(PC_PICK, 3, 0.7f);

		float dx = bx - m_PX, dy = by - m_PY, d = sqrtf(dx * dx + dy * dy);
		if (d > 0.01f)
		{
			m_FaceX = dx / d;
			m_FaceY = dy / d;
		}

		sprintf_s(buf, "%s %d개를 땄다.", FoodOf(food).name, n);
		Toast(buf);
		sprintf_s(buf, "+%d %s", n, FoodOf(food).name);
		AddText((float)bx, (float)by, buf, 0.9f, 1.3f, 0.6f);
		return;
	}

	/* 사육장 거름 */
	if (TakeManure()) return;

	/* 물 긷기 */
	if (m_Can < CAN_MAX && NearWaterSource())
	{
		m_Can = CAN_MAX;
		FarmAnim(PC_WATER, 2, 0.6f);
		Toast("물뿌리개에 물을 가득 채웠다.");
		return;
	}

	if (bare)
	{
		Toast("열매를 다 땄다. 이틀쯤 지나면 다시 열린다.");
		return;
	}

	/* 밭 일구기 */
	const char* why = 0;
	if (!Tillable(tx, ty, &why))
	{
		Toast(why ? why : "여기서는 할 수 있는 일이 없다.");
		return;
	}

	if (m_Sim.TillPlot(tx, ty) < 0)
	{
		Toast("더는 밭을 일굴 수 없다.");
		return;
	}

	FarmAnim(PC_HOE, 1, 0.7f);
	SpawnPuff((float)tx, (float)ty, 0);
	sprintf_s(buf, "밭을 일궜다. (들판 밭 %d/%d)  G 로 %s 씨앗을 심자 — 씨앗은 B 에서 고른다.", m_Sim.WildPlotCount(),
			  WILD_PLOT_MAX, FoodOf(m_SeedSel).name);
	Toast(buf);
}

/* ---------- 먹기 ---------- */

bool Game::EatFood(int kind)
{
	if (kind < 0 || kind >= FOOD_COUNT || m_Food[kind] <= 0) return false;

	const FoodDef& F = FoodOf(kind);
	--m_Food[kind];

	m_Hunger += (float)F.food;
	if (m_Hunger > 100.f) m_Hunger = 100.f;

	m_Stats.hp += F.heal;
	if (m_Stats.hp > m_Stats.maxHp) m_Stats.hp = m_Stats.maxHp;
	m_FishHp = m_Stats.hp;

	char buf[96];
	sprintf_s(buf, "%s%s 먹었다. (허기 +%d)", F.name, Eul(F.name), F.food);
	Toast(buf);
	sprintf_s(buf, "+%d", F.heal);
	AddText(m_PX, m_PY, buf, 0.6f, 1.5f, 0.7f);

	FarmAnim(PC_EAT, 0, 0.8f);
	return true;
}

void Game::EatKey()
{
	if (m_FarmT > 0.f) return;

	if (m_Hunger >= 95.f)
	{
		Toast("배가 부르다.");
		return;
	}

	// 모자란 만큼에 가장 가까운 것 — 남기지도 모자라지도 않게
	float need = 100.f - m_Hunger;
	int pick = -1;
	float gap = 1e9f;

	for (int f = 0; f < FOOD_COUNT; ++f)
	{
		if (m_Food[f] <= 0) continue;

		float g = fabsf(FoodOf(f).food - need);
		if (g < gap)
		{
			gap = g;
			pick = f;
		}
	}

	// 요리가 있으면 요리 먼저 — 같은 셈으로 가장 알맞은 것
	int dish = -1;
	float dgap = 1e9f;
	for (int d = 0; d < DISH_COUNT; ++d)
	{
		if (m_Dish[d] <= 0) continue;

		float g = fabsf(DishOf(d).food - need);
		if (g < dgap)
		{
			dgap = g;
			dish = d;
		}
	}

	if (dish >= 0)
	{
		EatDish(dish);
		return;
	}

	if (pick >= 0)
	{
		EatFood(pick);
		return;
	}

	// 거둔 것이 없으면 물고기
	if (m_BagN > 0)
	{
		FishPanelKey('1');
		return;
	}

	// 여관 주인 곁이면 한 끼 사 먹는다
	static const int INN[1] = { ROLE_INNKEEP };
	int who = FishNearAgent(2.6f, INN, 1);

	if (who >= 0)
	{
		if (m_Stats.coins < MEAL_PRICE)
		{
			Toast("한 끼 값이 모자라다. (동전 6)");
			return;
		}

		m_Stats.coins -= MEAL_PRICE;
		m_Sim.PayAgent(who, MEAL_PRICE);
		m_Hunger = 100.f;
		m_Stats.hp += 10;
		if (m_Stats.hp > m_Stats.maxHp) m_Stats.hp = m_Stats.maxHp;
		m_FishHp = m_Stats.hp;

		char buf[128];
		sprintf_s(buf, "%s에게 따뜻한 한 끼를 사 먹었다. (동전 -%d)", m_Sim.At(who).name, MEAL_PRICE);
		Toast(buf);
		FarmAnim(PC_EAT, 0, 0.8f);
		return;
	}

	Toast("먹을 것이 없다. 밭·과일나무·낚시로 구하거나 여관 주인에게 사 먹자.");
}

/* ---------- 수첩과 농부 가게 ---------- */

void Game::FarmPanelKey(unsigned char key)
{
	int k = key - '1';
	if (k < 0 || k >= CROP_COUNT) return;

	m_SeedSel = k;

	char buf[96];
	sprintf_s(buf, "심을 씨앗: %s (%d개)", FoodOf(k).name, m_Seeds[k]);
	Toast(buf);
}

bool Game::FarmShopTalk(int agent)
{
	if (m_Mode != MODE_TUTORIAL || agent < 0 || agent >= m_Sim.Count()) return false;
	if (m_Sim.At(agent).role != ROLE_FARMER) return false;

	m_ShopAgent = agent;
	m_ShopSel = 0;
	m_VX = m_VY = 0.f;
	m_Sim.Hold(agent, true, m_PX, m_PY);
	return true;
}

// 줄 — 0..5 씨앗, 6 밭 빌리기, 7 거둔 것 팔기
void Game::ShopKey(unsigned char key)
{
	int ag = m_ShopAgent;
	if (ag < 0) return;

	char buf[200];
	const int ROWS = CROP_COUNT + 2;

	if (key == 'q' || key == 9 || !m_Sim.At(ag).alive)
	{
		m_Sim.Hold(ag, false, m_PX, m_PY);
		m_ShopAgent = -1;
		return;
	}

	if (key == 'w' && m_ShopSel > 0) --m_ShopSel;
	if (key == 's' && m_ShopSel + 1 < ROWS) ++m_ShopSel;

	if (key != 'e' && key != 'x') return;

	int sel = m_ShopSel;

	// 씨앗 — E 하나, X 다섯
	if (sel < CROP_COUNT)
	{
		int n = (key == 'x') ? 5 : 1;
		int price = FoodOf(sel).seed * n;

		if (m_Stats.coins < price)
		{
			sprintf_s(buf, "동전이 모자라다. (%d 필요)", price);
			Toast(buf);
			return;
		}

		m_Stats.coins -= price;
		m_Sim.PayAgent(ag, price);
		m_Seeds[sel] += n;
		m_SeedSel = sel;

		sprintf_s(buf, "%s 씨앗 %d개를 샀다. (동전 -%d)", FoodOf(sel).name, n, price);
		Toast(buf);
		return;
	}

	// 마을 밭 빌리기
	if (sel == CROP_COUNT)
	{
		int v = m_Sim.At(ag).village;

		if (!m_Sim.HasField(v))
		{
			Toast("이 마을에는 빌려줄 밭이 없다.");
			return;
		}

		if (m_Stats.coins < RENT_PRICE)
		{
			sprintf_s(buf, "동전이 모자라다. (%d 필요)", RENT_PRICE);
			Toast(buf);
			return;
		}

		int n = m_Sim.RentPlots(v, RENT_TILES, RENT_DAYS * 1440);
		if (n <= 0)
		{
			Toast("지금은 비어 있는 마을 밭이 없다.");
			return;
		}

		m_Stats.coins -= RENT_PRICE;
		m_Sim.PayAgent(ag, RENT_PRICE);

		sprintf_s(buf, "%s 밭 %d칸을 %d일 동안 빌렸다. 금빛 테두리가 내 밭이다. (동전 -%d)", World_Village(v).name, n,
				  RENT_DAYS, RENT_PRICE);
		Toast(buf);
		return;
	}

	// 거둔 것 모두 팔기
	int total = 0, count = 0;
	for (int f = 0; f < FOOD_COUNT; ++f)
	{
		total += FoodOf(f).price * m_Food[f];
		count += m_Food[f];
		m_Food[f] = 0;
	}

	if (count == 0)
	{
		Toast("팔 것이 없다.");
		return;
	}

	m_Stats.coins += total;
	sprintf_s(buf, "%s에게 %d개를 팔았다. 동전 +%d", m_Sim.At(ag).name, count, total);
	Toast(buf);
	sprintf_s(buf, "+%d", total);
	AddText(m_PX, m_PY, buf, 1.6f, 1.4f, 0.5f);
}

/* ---------- 주민 ---------- */

int Game::NpcFarmClip(int act) const
{
	if (act == 1) return m_PClip[PC_HOE];
	if (act == 2) return m_PClip[PC_WATER];
	if (act == 3) return m_PClip[PC_HARVEST];

	return -1;
}

// 손에 든 것을 빼고 part 를 쥐여 준다 (-1 이면 맨손)
void Game::NpcHoldPart(HumanLook& look, int part) const
{
	int n = 0;
	for (int i = 0; i < look.n; ++i)
	{
		bool held = (look.parts[i] == m_HoePart || look.parts[i] == m_CanPart);
		for (int w = 0; w < 8; ++w)
			if (look.parts[i] == m_WeaponPart[w]) held = true;
		if (!held) look.parts[n++] = look.parts[i];
	}

	look.n = n;
	if (part >= 0 && look.n < 16) look.parts[look.n++] = part;
}

/* ---------- 그리기 ---------- */

// 과일나무 — 전용 모델이 없으면 참나무에 사과 모델을 매단다
bool Game::DrawFruitTree(int tx, int ty, float x, float y, float yaw, float scale, float mul, float addR, float addG,
						 float addB, float swX, float swY)
{
	int kind = m_Sim.FruitTreeAt(tx, ty);
	if (kind < 0) return false;

	int id = (m_TreeModel[kind] >= 0) ? m_TreeModel[kind] : m_Model[MD_OAK];

	// 겨울 — 잎 진 과일나무 (모델이 없으면 색만)
	int sid = SeasonLook(3 + kind, &mul, &addR, &addG, &addB);
	if (sid >= 0) id = sid;
	if (id < 0) return false;

	m_R->DrawModel(id, x, y, 0.f, yaw, scale, mul, addR, addG, addB, 1.f, swX, swY);

	if (!m_Sim.FruitReady(tx, ty)) return true;

	if (m_FruitModel[kind] >= 0)
	{
		m_R->DrawModel(m_FruitModel[kind], x, y, 0.f, yaw, scale, mul, addR, addG, addB, 1.f, swX, swY);
		return true;
	}

	if (m_AppleModel < 0) return true;

	// 가지 끝에 여섯 알. 배는 노르스름하게
	float top = m_R->ModelTop(id) * scale;
	float at = m_R->ModelTop(m_AppleModel);
	float fs = (at > 0.001f) ? 0.17f / at : 1.f;
	float pr = (kind == FRUIT_PEAR) ? 0.16f : 0.f, pg = (kind == FRUIT_PEAR) ? 0.15f : 0.f;

	for (int i = 0; i < 6; ++i)
	{
		float a = yaw + i * 1.047f + (i & 1) * 0.4f;
		float r = (0.30f + 0.06f * (i % 3)) * scale;
		float z = top * (0.48f + 0.07f * (i % 3));
		float w = (z / (top > 0.01f ? top : 1.f));
		w *= w;

		m_R->DrawModel(m_AppleModel, x + cosf(a) * r + swX * w, y + sinf(a) * r + swY * w, z, a, fs, mul, addR + pr,
					   addG + pg, addB, 1.f);
	}

	return true;
}

void Game::DrawCrop(const Plot& p, float mul, float addR, float addG, float addB)
{
	int st = PlotStage(p);
	if (st < 0) return;

	unsigned int h = (unsigned int)(p.x * 7919 + p.y * 104729);
	float yaw = (h % 360) * 0.0174533f;
	float x = (float)p.x, y = (float)p.y;
	float wind = sinf(m_Time * 0.95f + p.x * 0.7f + p.y * 0.4f);
	float swX = wind * 0.05f, swY = -wind * 0.035f;

	if (p.flat && !p.withered)
	{
		// 쓰러진 작물 — 모델이 없으면 낮게 깔린 풀
		int id = (m_FlatModel >= 0) ? m_FlatModel : m_Model[MD_GRASS2];
		float s = (m_FlatModel >= 0) ? 1.f : 0.4f;
		m_R->DrawModel(id, x, y, 0.f, yaw, s, mul * 0.8f, addR + 0.04f, addG + 0.02f, addB, 1.f, swX * 0.2f, swY * 0.2f);
		return;
	}

	if (p.withered)
	{
		int id = (m_WitherModel >= 0) ? m_WitherModel : m_Model[MD_GRASS1];
		float s = (m_WitherModel >= 0) ? CROP_VIS : 0.6f;
		m_R->DrawModel(id, x, y, 0.f, yaw, s, mul * 0.55f, addR + 0.10f, addG + 0.05f, addB, 1.f, swX * 0.3f, swY * 0.3f);
		return;
	}

	if (st == 0)
	{
		// 씨앗 — 흙 위의 작은 점 셋
		float sx, sy;
		ToScreen(x, y, &sx, &sy);
		for (int i = 0; i < 3; ++i)
			m_R->Ellipse(sx - 9.f + i * 9.f, sy + ((i & 1) ? 2.f : -2.f), 2.2f, 1.4f, 6, 0.36f * mul + addR,
						 0.30f * mul + addG, 0.18f * mul + addB, 0.9f);
		return;
	}

	if (st == 1)
	{
		int id = (m_SproutModel >= 0) ? m_SproutModel : m_Model[MD_GRASS1];
		float s = (m_SproutModel >= 0) ? CROP_VIS : 0.35f;
		m_R->DrawModel(id, x, y, 0.f, yaw, s, mul, addR, addG + 0.03f, addB, 1.f, swX * 0.4f, swY * 0.4f);
		return;
	}

	int k = p.crop;
	int own = m_CropModel[k][st == 2 ? 0 : 1];

	if (own >= 0)
	{
		m_R->DrawModel(own, x, y, 0.f, yaw, CROP_VIS, mul, addR, addG, addB, 1.f, swX, swY);
		return;
	}

	// 전용 모델이 없을 때 — 풀·고사리·덤불로 대신한다
	bool grain = (k == CROP_BARLEY || k == CROP_WHEAT);

	if (st == 2)
	{
		int id = grain ? m_Model[MD_GRASS2] : (k == CROP_CARROT ? m_Model[MD_FERN] : m_Model[MD_BUSH]);
		float s = grain ? 0.55f : (k == CROP_CARROT ? 0.45f : 0.33f);
		m_R->DrawModel(id, x, y, 0.f, yaw, s, mul, addR, addG + 0.02f, addB, 1.f, swX, swY);
		return;
	}

	switch (k)
	{
	case CROP_BARLEY:
	case CROP_WHEAT:
	{
		// 누렇게 익은 이삭
		float g = (k == CROP_WHEAT) ? 0.06f : 0.f;
		m_R->DrawModel(m_Model[MD_GRASS2], x, y, 0.f, yaw, 0.9f + g, mul, addR + 0.18f + g, addG + 0.12f + g,
					   addB - 0.02f, 1.f, swX * 1.2f, swY * 1.2f);
		break;
	}
	case CROP_CARROT:
		m_R->DrawModel(m_Model[MD_FERN], x, y, 0.f, yaw, 0.55f, mul, addR, addG + 0.03f, addB, 1.f, swX, swY);
		if (m_AppleModel >= 0)
			m_R->DrawModel(m_AppleModel, x + 0.08f, y + 0.08f, 0.f, yaw, 0.9f, mul, addR + 0.28f, addG + 0.10f,
						   addB - 0.05f);
		break;
	case CROP_POTATO:
		m_R->DrawModel(m_Model[MD_BUSH], x, y, 0.f, yaw, 0.42f, mul * 0.95f, addR + 0.04f, addG + 0.03f, addB, 1.f,
					   swX * 0.5f, swY * 0.5f);
		break;
	case CROP_CABBAGE:
		m_R->DrawModel(m_Model[MD_BUSH], x, y, 0.f, yaw, 0.46f, mul * 1.1f, addR + 0.02f, addG + 0.08f, addB + 0.03f,
					   1.f, swX * 0.3f, swY * 0.3f);
		break;
	case CROP_PUMPKIN:
		m_R->DrawModel(m_Model[MD_BUSH], x, y, 0.f, yaw, 0.32f, mul, addR, addG, addB, 1.f, swX * 0.4f, swY * 0.4f);
		if (m_AppleModel >= 0)
		{
			float at = m_R->ModelTop(m_AppleModel);
			float fs = (at > 0.001f) ? 0.34f / at : 2.4f;
			m_R->DrawModel(m_AppleModel, x + 0.12f, y + 0.1f, 0.f, yaw, fs, mul, addR + 0.32f, addG + 0.12f,
						   addB - 0.06f);
		}
		break;
	default:
		break;
	}
}

// 데칼 패스에서 — 밭 흙, 고랑, 작물, 거둔 것이 튀어 오르는 모습
void Game::DrawFarm()
{
	if (m_Mode != MODE_TUTORIAL) return;

	float d0 = m_R->Depth();
	bool nearPlayer = false;

	for (int i = 0; i < m_Sim.PlotCount(); ++i)
	{
		const Plot& p = m_Sim.PlotAt(i);
		float x = (float)p.x, y = (float)p.y;

		float sx, sy;
		ToScreen(x, y, &sx, &sy);
		if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

		float t = FogT(x, y);
		if (t > 0.9f) continue;
		float a = 1.f - t;

		float mul, addR, addG, addB;
		MeshTint(x, y, sx, sy, &mul, &addR, &addG, &addB);

		bool wet = p.water > 0.f;
		bool mine = (p.owner == PLOT_PLAYER);
		bool frozen = (m_Sim.Season() == SEASON_WINTER);
		float cr = wet ? 0.15f : 0.29f, cg = wet ? 0.11f : 0.20f, cb = wet ? 0.08f : 0.12f;

		// 겨울 — 서리 앉은 언 흙
		if (frozen)
		{
			cr = 0.52f;
			cg = 0.55f;
			cb = 0.60f;
		}

		m_R->SetDepth(d0);

		// 내 밭은 금빛 테두리
		if (mine) m_R->Diamond(sx, sy, Iso::TILE_W * 1.0f, Iso::TILE_H * 1.0f, 0.70f, 0.56f, 0.22f, 0.42f * a);

		m_R->Diamond(sx, sy, Iso::TILE_W * 0.9f, Iso::TILE_H * 0.9f, cr * mul + addR, cg * mul + addG,
					 cb * mul + addB, 0.94f * a);

		// 고랑 셋 — 월드 x 방향으로
		for (int k = -1; k <= 1; ++k)
		{
			float ax, ay, bx, by;
			ToScreen(x - 0.38f, y + k * 0.27f, &ax, &ay);
			ToScreen(x + 0.38f, y + k * 0.27f, &bx, &by);
			m_R->Quad(ax, ay - 1.3f, bx, by - 1.3f, bx, by + 1.3f, ax, ay + 1.3f, cr * 0.55f * mul + addR,
					  cg * 0.55f * mul + addG, cb * 0.55f * mul + addB, 0.8f * a);
		}

		if (frozen && p.crop < 0 && m_FrozenModel >= 0)
			m_R->DrawModel(m_FrozenModel, x, y, 0.f, 0.f, 1.f, mul, addR, addG, addB);
		else
			DrawCrop(p, mul, addR + (frozen ? 0.10f : 0.f), addG + (frozen ? 0.11f : 0.f), addB + (frozen ? 0.14f : 0.f));

		// 다 익은 내 작물 — 가까이 오면 위에서 반짝인다
		if (mine && p.crop >= 0 && p.grow >= 1.f && !p.withered && Dist(x, y, m_PX, m_PY) < 9.f)
		{
			nearPlayer = true;
			float b = 0.6f + 0.4f * sinf(m_Time * 4.f + i);
			m_R->SetBillboardAt(x, y);
			m_R->Diamond(sx, sy + 30.f + 3.f * sinf(m_Time * 2.f + i), 7.f, 9.f, 1.5f * b, 1.3f * b, 0.5f * b, 0.85f);
		}
	}

	if (nearPlayer) m_R->SetDepth(d0);

	// 거둔 것이 손 위로 튀어 오른다
	for (int i = 0; i < 8; ++i)
	{
		const FarmPopFx& f = m_Pops[i];
		if (f.t >= 0.8f) continue;

		float k = f.t / 0.8f;
		int id = m_ItemModel[f.food];

		if (id < 0)
		{
			bool grain = (f.food == CROP_BARLEY || f.food == CROP_WHEAT);
			id = grain ? m_LoafModel : (f.food == CROP_POTATO ? m_SackModel : m_AppleModel);
		}

		// 모델 높이와 상관없이 같은 크기로 보이게
		float top = m_R->ModelTop(id);
		float s = (top > 0.001f) ? POP_H / top : 1.f;

		float sx, sy;
		ToScreen(f.x, f.y, &sx, &sy);
		float mul, addR, addG, addB;
		MeshTint(f.x, f.y, sx, sy, &mul, &addR, &addG, &addB);

		float pr = 0.f, pg = 0.f;
		if (m_ItemModel[f.food] < 0 && f.food == CROP_CARROT) pr = 0.28f, pg = 0.1f;
		if (m_ItemModel[f.food] < 0 && f.food == CROP_PUMPKIN) pr = 0.32f, pg = 0.12f;
		if (m_ItemModel[f.food] < 0 && f.food == FOOD_PEAR) pr = 0.16f, pg = 0.15f;
		if (m_ItemModel[f.food] < 0 && f.food == CROP_CABBAGE) pg = 0.2f;

		m_R->DrawModel(id, f.x, f.y, 0.3f + k * 1.1f, m_Time * 3.f, s * (1.f + 0.3f * k), mul, addR + pr, addG + pg,
					   addB, 1.f - k * k);
	}
}

// 오버레이 — 화면 좌표. 확대해도 화면 전체에 내리도록 1/확대 를 곱한다 (DrawMotes 와 같다)
void Game::DrawRain()
{
	if (m_RainK <= 0.f) return;

	float iz = 1.f / m_Zoom, k = m_RainK;

	// 하늘이 어두워진다
	m_R->Rect(0.f, 0.f, (m_W + 40.f) * iz, (m_H + 40.f) * iz, 0.05f, 0.07f, 0.10f, 0.22f * k);

	int n = (int)(320 * k);
	float w = 0.75f * iz;

	for (int i = 0; i < n; ++i)
	{
		const RainDrop& d = m_Drops[i];
		float x0 = d.x * iz, y0 = d.y * iz;
		float x1 = (d.x + d.len * 0.23f) * iz, y1 = (d.y + d.len) * iz;
		m_R->Quad(x0 - w, y0, x0 + w, y0, x1 + w, y1, x1 - w, y1, 0.66f, 0.74f, 0.86f, 0.30f * k);
	}

	for (int i = 0; i < 48; ++i)
	{
		const Splash& s = m_Splash[i];
		if (s.t >= 0.32f) continue;

		float q = s.t / 0.32f;
		m_R->Ellipse(s.x * iz, s.y * iz, (2.f + q * 9.f) * iz, (1.f + q * 3.5f) * iz, 10, 0.70f, 0.80f, 0.92f,
					 (1.f - q) * 0.32f * k);
	}
}

// 허기 막대 — 펫 체력 막대 오른쪽. 머리 위 농사 안내도 여기서
void Game::DrawHunger()
{
	float hw = m_W * 0.5f, hh = m_H * 0.5f;
	const float bw = 110.f, x0 = -hw + 214.f;
	float k = m_Hunger / 100.f;
	char buf[96];

	float r = 0.86f, g = 0.58f, b = 0.20f;
	if (k < 0.3f)
	{
		r = 0.92f;
		g = 0.30f;
		b = 0.16f;
	}

	float blink = (k <= 0.f) ? 0.55f + 0.45f * sinf(m_Time * 7.f) : 1.f;

	m_R->Rect(x0 + bw * 0.5f, -hh + 100.f, bw + 4.f, 10.f, 0.02f, 0.03f, 0.03f, 0.80f);
	m_R->Rect(x0 + bw * k * 0.5f, -hh + 100.f, bw * k, 7.f, r, g, b, 0.98f);

	const char* st = (k >= 0.7f) ? "배부름" : (k >= 0.3f ? "보통" : (k > 0.f ? "배고픔" : "굶주림!"));

	// 먹은 요리의 힘 — 남은 초
	char bufB[96] = { 0 };
	size_t bl = 0;
	for (int b = 0; b < BUFF_COUNT; ++b)
		if (m_BuffT[b] > 0.f) bl += sprintf_s(bufB + bl, sizeof(bufB) - bl, "   %s %d초", BuffName(b), (int)m_BuffT[b]);
	if (bl > 0) m_F.DrawShadowed(x0, -hh + 136.f, bufB, 0.9f, 1.2f, 0.7f);
	if (m_Mode == MODE_TUTORIAL)
		sprintf_s(buf, "허기 · %s    %s %d일째%s%s%s", st, SeasonName(m_Sim.Season()), m_Sim.SeasonDay(),
				  m_Sim.FestivalNow() ? " · 축제" : "", WeatherName()[0] ? " · " : "", WeatherName());
	else
		sprintf_s(buf, "허기 · %s", st);
	m_F.DrawShadowed(x0, -hh + 116.f, buf, r * blink, g * blink + 0.2f, b * blink + 0.2f);

	// 머리 위 안내 (짐승지기 안내와 같은 자리, 조금 위)
	if (m_FarmHint[0] && m_State == GS_PLAY && m_ShopAgent < 0 && m_KeeperOpen < 0)
	{
		float sx, sy;
		ToScreen(m_PX, m_PY, &sx, &sy);
		m_F.DrawShadowed(sx * m_Zoom - m_F.Measure(m_FarmHint) * 0.5f, sy * m_Zoom + 82.f * m_Zoom, m_FarmHint, 0.80f,
						 0.92f, 0.62f, 0.9f);
	}
}

void Game::DrawFarmPanel()
{
	char buf[200];
	float x0 = -300.f, top = 200.f;

	m_R->Rect(0.f, 0.f, 660.f, 460.f, 0.024f, 0.032f, 0.036f, 0.96f);
	m_R->Rect(0.f, top - 26.f, 660.f, 2.f, 0.46f, 0.62f, 0.26f, 1.f);

	m_FB.DrawShadowed(x0, top, "농사 수첩", 0.84f, 1.0f, 0.62f);
	sprintf_s(buf, "허기 %d / 100     물뿌리개 %d / %d     거름 %d", (int)m_Hunger, m_Can, CAN_MAX, m_Manure);
	m_F.DrawShadowed(-110.f, top + 4.f, buf, 1.0f, 0.86f, 0.55f);

	float y = top - 56.f;
	m_F.DrawShadowed(x0, y, "씨앗 — 1~6 으로 심을 것을 고른다", 0.62f, 0.66f, 0.62f);
	y -= 26.f;

	for (int k = 0; k < CROP_COUNT; ++k, y -= 22.f)
	{
		const FoodDef& F = FoodOf(k);
		bool on = (m_SeedSel == k);
		if (on) m_R->Rect(0.f, y - 8.f, 620.f, 22.f, 0.12f, 0.18f, 0.08f, 0.9f);

		sprintf_s(buf, "%d  %s 씨앗  %d개      %.1f일     팔 때 %d     허기 +%d   %s", k + 1, F.name, m_Seeds[k], F.days,
				  F.price, F.food, CropInSeason(k, m_Sim.Season()) ? "제철" : "");
		float c = on ? 1.2f : (m_Seeds[k] > 0 ? 0.86f : 0.5f);
		m_F.DrawShadowed(x0, y, buf, c * 0.9f, c, c * 0.8f);
	}

	y -= 12.f;
	m_F.DrawShadowed(x0, y, "거둔 것", 0.62f, 0.66f, 0.62f);
	y -= 24.f;

	if (FoodTotal() == 0) m_F.DrawShadowed(x0, y, "  아직 없다.", 0.46f, 0.48f, 0.46f);

	float cx = x0;
	for (int f = 0; f < FOOD_COUNT; ++f)
	{
		if (m_Food[f] <= 0) continue;

		sprintf_s(buf, "%s %d", FoodOf(f).name, m_Food[f]);
		m_F.DrawShadowed(cx, y, buf, 0.92f, 0.90f, 0.78f);
		cx += m_F.Measure(buf) + 26.f;
		if (cx > 260.f)
		{
			cx = x0;
			y -= 22.f;
		}
	}

	// 요리
	bool anyDish = false;
	cx = x0;
	y -= 26.f;
	for (int d = 0; d < DISH_COUNT; ++d)
	{
		if (m_Dish[d] <= 0) continue;

		anyDish = true;
		sprintf_s(buf, "%s %d", DishOf(d).name, m_Dish[d]);
		m_F.DrawShadowed(cx, y, buf, 1.05f, 0.92f, 0.70f);
		cx += m_F.Measure(buf) + 26.f;
		if (cx > 260.f)
		{
			cx = x0;
			y -= 22.f;
		}
	}
	if (!anyDish) m_F.DrawShadowed(x0, y, "  요리 없음 — V 로 모닥불을 피우거나 여관에서 요리한다", 0.46f, 0.48f, 0.46f);

	y -= 34.f;
	int left = 0;
	int rented = m_Sim.RentedIn(-1, &left);
	if (rented > 0)
		sprintf_s(buf, "빌린 밭 %d칸 — %d시간 남음      들판 밭 %d / %d", rented, (left + 59) / 60, m_Sim.WildPlotCount(),
				  WILD_PLOT_MAX);
	else
		sprintf_s(buf, "빌린 밭 없음      들판 밭 %d / %d", m_Sim.WildPlotCount(), WILD_PLOT_MAX);
	m_F.DrawShadowed(x0, y, buf, 0.74f, 0.80f, 0.70f);

	m_F.DrawShadowed(x0, -186.f, "G 일구기·심기·물 주기·거두기·따기   H 먹기   물은 물가·우물에서 G   비가 오면 밭이 모두 젖는다",
					 0.52f, 0.56f, 0.52f);
	m_F.DrawShadowed(x0, -208.f, "남의 밭에서 거두면 서리 — 보는 눈이 있으면 절도로 소문이 난다.   B 닫기", 0.52f, 0.56f,
					 0.52f);
}

void Game::DrawShopPanel()
{
	int ag = m_ShopAgent;
	if (ag < 0) return;

	char buf[200];
	float x0 = -300.f, top = 190.f;
	const Agent& a = m_Sim.At(ag);
	int v = a.village;

	m_R->Rect(0.f, 0.f, 660.f, 440.f, 0.024f, 0.032f, 0.036f, 0.96f);
	m_R->Rect(0.f, top - 26.f, 660.f, 2.f, 0.46f, 0.62f, 0.26f, 1.f);

	sprintf_s(buf, "농부 %s", a.name);
	m_FB.DrawShadowed(x0, top, buf, 0.84f, 1.0f, 0.62f);
	sprintf_s(buf, "동전 %d", m_Stats.coins);
	m_F.DrawShadowed(200.f, top + 4.f, buf, 1.2f, 1.05f, 0.5f);

	float y = top - 56.f;

	for (int r = 0; r < CROP_COUNT + 2; ++r, y -= 26.f)
	{
		bool on = (m_ShopSel == r);
		if (on) m_R->Rect(0.f, y - 8.f, 620.f, 24.f, 0.12f, 0.18f, 0.08f, 0.9f);

		if (r < CROP_COUNT)
		{
			const FoodDef& F = FoodOf(r);
			sprintf_s(buf, "  %s 씨앗      %d 동전   (5개 %d)      %.1f일에 익음     가진 것 %d", F.name, F.seed, F.seed * 5,
					  F.days, m_Seeds[r]);
		}
		else if (r == CROP_COUNT)
		{
			int left = 0;
			int n = m_Sim.RentedIn(v, &left);
			if (!m_Sim.HasField(v))
				sprintf_s(buf, "  밭 빌리기 — 이 마을에는 밭이 없다");
			else if (n > 0)
				sprintf_s(buf, "  밭 빌리기 — %d칸 · %d일 · %d 동전   (빌린 %d칸, %d시간 남음 — 늘린다)", RENT_TILES,
						  RENT_DAYS, RENT_PRICE, n, (left + 59) / 60);
			else
				sprintf_s(buf, "  밭 빌리기 — %d칸 · %d일 · %d 동전", RENT_TILES, RENT_DAYS, RENT_PRICE);
		}
		else
		{
			int total = 0;
			for (int f = 0; f < FOOD_COUNT; ++f) total += FoodOf(f).price * m_Food[f];
			sprintf_s(buf, "  거둔 것 모두 팔기 — %d개, %d 동전", FoodTotal(), total);
		}

		float c = on ? 1.2f : 0.82f;
		m_F.DrawShadowed(x0, y, buf, c * 0.92f, c, c * 0.84f);
	}

	m_F.DrawShadowed(x0, -186.f, "빌린 밭은 기한이 지나면 마을로 돌아간다 — 남은 작물도 함께.", 0.52f, 0.56f, 0.52f);
	m_F.DrawShadowed(x0, -208.f, "W/S 고르기    E 사기·빌리기·팔기    X 씨앗 5개    Q 닫기", 0.56f, 0.60f, 0.56f);
}
