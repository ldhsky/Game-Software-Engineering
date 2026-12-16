#include "stdafx.h"
#include "SimWorld.h"

#include <cmath>
#include <cstdio>
#include <cstring>

// 농사 — 밭과 작물, 농부의 일, 과일나무, 비 (Farm.h)

static const FoodDef FOODS[FOOD_COUNT] = {
	// key       이름      날    씨앗 값  허기 체력 수확
	{ "barley", "보리", 1.0f, 2, 5, 18, 3, 2, 3 },
	{ "wheat", "밀", 1.25f, 3, 7, 20, 3, 2, 3 },
	{ "carrot", "당근", 1.5f, 4, 10, 22, 5, 2, 3 },
	{ "potato", "감자", 1.75f, 5, 12, 30, 6, 2, 4 },
	{ "cabbage", "양배추", 2.25f, 7, 18, 40, 8, 1, 2 },
	{ "pumpkin", "호박", 3.0f, 10, 32, 60, 14, 1, 1 },
	{ "apple", "사과", 0.f, 0, 6, 15, 6, 2, 4 },
	{ "pear", "배", 0.f, 0, 8, 18, 7, 2, 3 },
};

// 제철 — 비트: 1 봄 2 여름 4 가을
static const int CROP_SEASONS[CROP_COUNT] = { 1 | 4, 2 | 4, 1 | 4, 1 | 2, 1 | 4, 2 | 4 };

bool CropInSeason(int crop, int season)
{
	if (crop < 0 || crop >= CROP_COUNT || season == SEASON_WINTER) return false;

	return (CROP_SEASONS[crop] & (1 << season)) != 0;
}

const char* SeasonName(int season)
{
	static const char* const N[SEASON_COUNT] = { "봄", "여름", "가을", "겨울" };
	return N[(season >= 0 && season < SEASON_COUNT) ? season : 0];
}

bool SimWorld::FestivalNow() const
{
	int h = m_Clock.Hour();
	return SeasonDay() == SEASON_DAYS && h >= 10 && h < 20;
}

const FoodDef& FoodOf(int kind)
{
	if (kind < 0 || kind >= FOOD_COUNT) kind = 0;

	return FOODS[kind];
}

static long long TileKey(int x, int y)
{
	return ((long long)x << 32) ^ (unsigned int)y;
}

static float Dist2(float ax, float ay, float bx, float by)
{
	float dx = ax - bx, dy = ay - by;
	return sqrtf(dx * dx + dy * dy);
}

// 목적격·주격 조사 — 마지막 글자에 받침이 있는가
static bool HasBatchim(const char* word)
{
	size_t n = strlen(word);
	if (n < 3) return false;

	const unsigned char* p = (const unsigned char*)word + n - 3;
	if ((p[0] & 0xF0) != 0xE0) return false;

	int cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
	if (cp < 0xAC00 || cp > 0xD7A3) return false;

	return ((cp - 0xAC00) % 28) != 0;
}

static unsigned int TileHash(int x, int y, unsigned int s)
{
	unsigned int h = (unsigned int)x * 73856093u ^ (unsigned int)y * 19349663u ^ s * 83492791u;
	h ^= h >> 13;
	h *= 0x5bd1e995u;
	h ^= h >> 15;
	return h;
}

/* ---------- 초기화 ---------- */

// 마을 밭을 칸으로 나눈다 — 줄 단위로 농부들에게 돌아가며 맡기고, 남은 줄은 마을 땅(빌려줄 수 있음)
void SimWorld::FarmInit()
{
	m_PlotN = 0;
	m_PlotIdx.clear();
	m_Picked.clear();
	m_RainLeft = 0;
	m_TheftFact = -1;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		int x0, y0, x1, y1;
		if (!World_VillageField(v, &x0, &y0, &x1, &y1)) continue;

		int farmers[16], nf = 0;
		for (int i = 0; i < m_Count && nf < 16; ++i)
			if (m_A[i].alive && m_A[i].role == ROLE_FARMER && m_A[i].village == v) farmers[nf++] = i;

		// 농부 한 사람이 두 줄씩 — 나머지는 마을 땅
		int rows = y1 - y0 + 1;
		int farmRows = nf * 2;
		if (farmRows > rows * 3 / 4) farmRows = rows * 3 / 4;

		for (int y = y0; y <= y1; ++y)
		{
			int row = y - y0;

			for (int x = x0; x <= x1 && m_PlotN < PLOT_CAP; ++x)
			{
				if (m_W->G(x, y) != G_DIRT) continue;

				unsigned char o = m_W->O(x, y);
				if (o != O_NONE && o != O_TUFT) continue;

				Plot& p = m_Plots[m_PlotN];
				p.x = x;
				p.y = y;
				p.village = v;
				p.owner = (row < farmRows && nf > 0) ? farmers[(row / 2) % nf] : PLOT_COMMON;
				p.rentUntil = 0;
				p.crop = -1;
				p.grow = 0.f;
				p.water = 0.f;
				p.dry = 0.f;
				p.withered = false;
				p.fert = false;
				p.flat = false;

				// 농부의 밭은 이미 무언가 자라고 있다
				if (p.owner >= 0 && Rnd() < 0.8f)
				{
					p.crop = FarmerCrop(m_A[p.owner]);
					p.grow = Rnd() * 1.05f;
					if (p.grow > 1.f) p.grow = 1.f;
					p.water = Rnd() * WATER_LAST;
				}

				m_PlotIdx[TileKey(x, y)] = m_PlotN;
				++m_PlotN;
			}
		}
	}

	for (int i = 0; i < m_Count; ++i)
	{
		m_A[i].plot = -1;
		m_A[i].farmAct = 0;
		m_A[i].farmT = 0.f;
	}
}

/* ---------- 시간 ---------- */

void SimWorld::WeatherHour()
{
	int h = m_Clock.Hour();

	// 안개 — 비 없는 새벽(4~6시)에 자주, 밤에 가끔. 두세 시간 낀다
	if (m_FogLeft <= 0 && m_RainLeft <= 0)
	{
		float p = (h >= 4 && h <= 6) ? 0.22f : ((h >= 20 || h < 4) ? 0.04f : 0.f);
		if (Rnd() < p)
		{
			m_FogLeft = 120 + (int)(Rnd() * 150.f);
			LogText("안개가 끼었다.");
		}
	}

	// 폭풍이 부는 동안 매시 — 자라는 작물 일부가 쓰러진다
	if (Storming())
	{
		for (int i = 0; i < m_PlotN; ++i)
		{
			Plot& p = m_Plots[i];
			if (p.crop >= 0 && !p.withered && !p.flat && p.grow >= 0.25f && p.grow < 1.f && Rnd() < 0.07f) p.flat = true;
		}
	}

	if (m_RainLeft > 0) return;

	// 한 시간마다 3.5% — 하루에 한 번 남짓. 한두 시간에서 네 시간까지 내린다. 넷에 하나는 폭풍
	if (Rnd() < 0.035f)
	{
		m_RainLeft = 60 + (int)(Rnd() * 180.f);

		if (Rnd() < 0.25f)
		{
			m_StormLeft = 60 + (int)(Rnd() * 120.f);
			if (m_StormLeft > m_RainLeft) m_StormLeft = m_RainLeft;
			LogText("폭풍이 몰아친다.");
		}
		else
			LogText("비가 내리기 시작했다.");
	}
}

void SimWorld::RaisePlot(int i)
{
	if (i < 0 || i >= m_PlotN) return;

	m_Plots[i].flat = false;
	m_Plots[i].dry = 0.f;
}

void SimWorld::FarmMinute()
{
	bool rain = m_RainLeft > 0;
	if (m_FishDrought > 0) --m_FishDrought;

	if (m_StormLeft > 0 && --m_StormLeft == 0) LogText("폭풍이 지나갔다.");
	if (m_FogLeft > 0 && --m_FogLeft == 0) LogText("안개가 걷혔다.");
	if (rain && --m_RainLeft == 0) LogText("비가 그쳤다.");

	int now = NowStamp();
	int season = Season();

	// 철이 바뀌는 첫 순간
	if (m_Clock.minute == 0 && SeasonDay() == 1)
	{
		char buf[64];
		sprintf_s(buf, "%s이 왔다.", SeasonName(season));
		if (season == SEASON_SUMMER) sprintf_s(buf, "여름이 왔다.");
		if (season == SEASON_WINTER) sprintf_s(buf, "겨울이 왔다. 밭이 언다.");
		LogText(buf);
	}

	for (int i = 0; i < m_PlotN; ++i)
	{
		Plot& p = m_Plots[i];

		// 빌린 기한이 지났다 — 밭은 마을로, 남은 작물도 마을 것이 된다
		if (p.owner == PLOT_PLAYER && p.rentUntil > 0 && now >= p.rentUntil)
		{
			p.owner = PLOT_COMMON;
			p.rentUntil = 0;
		}

		if (rain) p.water = WATER_LAST;

		if (p.crop < 0 || p.withered) continue;

		// 겨울 — 언 밭에서는 자라지도 마르지도 않는다
		if (season == SEASON_WINTER) continue;

		// 쓰러진 작물은 자라지 않는다 — 오래 두면 시든다
		if (p.flat)
		{
			p.dry += 1.f;
			if (p.dry >= WITHER_AFTER) p.withered = true;
			continue;
		}

		if (p.water > 0.f)
		{
			p.water -= 1.f;
			p.dry = 0.f;

			if (p.grow < 1.f)
			{
				// 거름과, 사육장 짐승이 북돋운 마을 밭, 제철 (아니면 절반)
				float k = (p.fert ? 1.5f : 1.f) * ((p.village >= 0) ? m_FieldBoost[p.village] : 1.f) *
						  (CropInSeason(p.crop, season) ? 1.f : 0.5f);
				p.grow += k / (FOODS[p.crop].days * 1440.f);
				if (p.grow > 1.f) p.grow = 1.f;
			}
		}
		else if (p.grow < 1.f)
		{
			// 다 익은 것은 마르지 않는다. 자라는 중에 오래 마르면 시든다
			p.dry += 1.f;
			if (p.dry >= WITHER_AFTER) p.withered = true;
		}
	}
}

/* ---------- 플레이어 쪽 ---------- */

int SimWorld::PlotAtTile(int x, int y) const
{
	auto it = m_PlotIdx.find(TileKey(x, y));
	return (it == m_PlotIdx.end()) ? -1 : it->second;
}

int SimWorld::WildPlotCount() const
{
	int n = 0;
	for (int i = 0; i < m_PlotN; ++i)
		if (m_Plots[i].village < 0) ++n;

	return n;
}

int SimWorld::TillPlot(int x, int y)
{
	if (m_PlotN >= PLOT_CAP || PlotAtTile(x, y) >= 0) return -1;
	if (WildPlotCount() >= WILD_PLOT_MAX) return -1;

	Plot& p = m_Plots[m_PlotN];
	memset(&p, 0, sizeof(p));
	p.x = x;
	p.y = y;
	p.village = -1;
	p.owner = PLOT_PLAYER;
	p.crop = -1;
	p.water = m_RainLeft > 0 ? WATER_LAST : 0.f;

	m_PlotIdx[TileKey(x, y)] = m_PlotN;
	return m_PlotN++;
}

bool SimWorld::PlantPlot(int i, int crop)
{
	if (i < 0 || i >= m_PlotN || crop < 0 || crop >= CROP_COUNT) return false;

	Plot& p = m_Plots[i];
	if (p.crop >= 0) return false;

	p.crop = crop;
	p.grow = 0.f;
	p.dry = 0.f;
	p.withered = false;
	return true;
}

void SimWorld::WaterPlot(int i)
{
	if (i < 0 || i >= m_PlotN) return;

	m_Plots[i].water = WATER_LAST;
	m_Plots[i].dry = 0.f;
}

void SimWorld::ClearPlot(int i)
{
	if (i < 0 || i >= m_PlotN) return;

	Plot& p = m_Plots[i];
	p.crop = -1;
	p.grow = 0.f;
	p.dry = 0.f;
	p.withered = false;
	p.fert = false;
	p.flat = false;
}

int SimWorld::HarvestPlot(int i, int* crop, bool* seen)
{
	*seen = false;
	if (i < 0 || i >= m_PlotN) return 0;

	Plot& p = m_Plots[i];
	if (p.crop < 0 || p.withered || p.grow < 1.f) return 0;

	const FoodDef& F = FOODS[p.crop];
	int n = F.yieldMin + (int)(Rnd() * (F.yieldMax - F.yieldMin + 1));
	if (n > F.yieldMax) n = F.yieldMax;

	*crop = p.crop;

	// 남의 밭 — 서리
	if (p.owner != PLOT_PLAYER)
	{
		char buf[96];
		sprintf_s(buf, "밭에서 %s", F.name);
		*seen = PlayerSteal((float)p.x, (float)p.y, p.owner, buf);
	}

	ClearPlot(i);
	return n;
}

bool SimWorld::HasField(int village) const
{
	for (int i = 0; i < m_PlotN; ++i)
		if (m_Plots[i].village == village) return true;

	return false;
}

int SimWorld::RentPlots(int village, int tiles, int minutes)
{
	int until = NowStamp() + minutes, n = 0;

	// 이미 빌린 칸은 기한을 늘린다
	for (int i = 0; i < m_PlotN; ++i)
	{
		Plot& p = m_Plots[i];
		if (p.village == village && p.owner == PLOT_PLAYER && p.rentUntil > 0)
		{
			p.rentUntil = until;
			++n;
		}
	}

	// 모자라면 빈 마을 땅을 더 — 비어 있는 칸부터
	for (int pass = 0; pass < 2 && n < tiles; ++pass)
	{
		for (int i = 0; i < m_PlotN && n < tiles; ++i)
		{
			Plot& p = m_Plots[i];
			if (p.village != village || p.owner != PLOT_COMMON) continue;
			if (pass == 0 && p.crop >= 0) continue;

			p.owner = PLOT_PLAYER;
			p.rentUntil = until;
			++n;
		}
	}

	return n;
}

int SimWorld::RentedIn(int village, int* minutesLeft) const
{
	int n = 0, left = 0, now = NowStamp();

	for (int i = 0; i < m_PlotN; ++i)
	{
		const Plot& p = m_Plots[i];
		if (p.owner != PLOT_PLAYER || p.rentUntil <= 0) continue;
		if (village >= 0 && p.village != village) continue;

		++n;
		if (p.rentUntil - now > left) left = p.rentUntil - now;
	}

	if (minutesLeft) *minutesLeft = left;
	return n;
}

/* ---------- 과일나무 ---------- */

// 마을 밖 활엽수 다섯 그루에 한 그루꼴
int SimWorld::FruitTreeAt(int x, int y) const
{
	if (!m_W || m_W->O(x, y) != O_TREE) return -1;
	if (World_VillageAt((float)x, (float)y) >= 0) return -1;

	unsigned int h = TileHash(x, y, 911u);
	if (h % 100 >= 20) return -1;

	return ((h >> 8) % 3 == 0) ? FRUIT_PEAR : FRUIT_APPLE;
}

bool SimWorld::FruitReady(int x, int y) const
{
	// 겨울에는 열매가 열리지 않는다
	if (Season() == SEASON_WINTER) return false;

	auto it = m_Picked.find(TileKey(x, y));
	return it == m_Picked.end() || NowStamp() - it->second >= FRUIT_REGROW;
}

int SimWorld::PickFruit(int x, int y)
{
	int k = FruitTreeAt(x, y);
	if (k < 0 || !FruitReady(x, y)) return 0;

	m_Picked[TileKey(x, y)] = NowStamp();

	const FoodDef& F = FOODS[FOOD_APPLE + k];
	return F.yieldMin + (int)(Rnd() * (F.yieldMax - F.yieldMin + 1));
}

/* ---------- 서리 ---------- */

// 본 사람이 없으면 아무도 모른다. 보았으면 절도 소문 — 순찰병이 알게 되면 수배된다
bool SimWorld::PlayerSteal(float x, float y, int owner, const char* what)
{
	bool ownerOk = owner >= 0 && owner < m_Count && m_A[owner].alive;
	int here = World_VillageAt(x, y);
	if (here < 0) here = World_NearestVillage(x, y);

	int witnesses = 0, shout = -1;
	float best = 1e9f;

	for (int j = 0; j < m_Count; ++j)
	{
		const Agent& w = m_A[j];
		if (!Visible(j) || w.state == ST_DOWNED || w.age == AGE_CHILD) continue;

		// 제 밭이면 더 멀리서도 알아본다
		float d = Dist2(w.x, w.y, x, y);
		if (d > ((j == owner) ? 12.f : 8.f)) continue;

		++witnesses;
		if (d < best)
		{
			best = d;
			shout = j;
		}
	}

	m_Player.karma -= witnesses ? 1.5f : 0.4f;
	if (m_Player.karma < -100.f) m_Player.karma = -100.f;

	if (witnesses == 0) return false;

	// 같은 마을에서 잇달아 서리하면 소문 한 건으로 모은다
	int now = NowStamp();
	int f = m_TheftFact;

	if (f < 0 || m_TheftVillage != here || now - m_TheftStamp > 60 || !m_Facts[f].used || m_Facts[f].resolved)
	{
		char buf[160];
		const char* who = ownerOk ? m_A[owner].name : "마을";
		sprintf_s(buf, "이름 모를 길손이 %s의 %s%s 서리했다", who, what, HasBatchim(what) ? "을" : "를");
		f = NewFact(FK_PLAYER, here, -1, CR_THEFT, 4.f, buf);
		m_TheftFact = f;
		m_TheftVillage = here;
		ApplyFactionDelta(FACTION_VILLAGE, -1.5f);
	}

	m_TheftStamp = now;

	// 본 사람이 알고 (순찰병이면 그 자리에서 수배), 주인과 본 사람은 성격 따라 알리러 간다
	WitnessFact(f, x, y, 8.f, -1, -1);

	if (ownerOk && Visible(owner) && Dist2(m_A[owner].x, m_A[owner].y, x, y) <= 12.f)
	{
		Agent& o = m_A[owner];
		Learn(o, f);
		WantReport(o, f, 0.45f);
		m_PlayerBond[owner] -= 12.f;
		if (m_PlayerBond[owner] < -100.f) m_PlayerBond[owner] = -100.f;
	}

	for (int j = 0; j < m_Count; ++j)
	{
		Agent& w = m_A[j];
		if (j == owner || !Visible(j) || w.role == ROLE_GUARD || w.role == ROLE_JAILER) continue;
		if (Dist2(w.x, w.y, x, y) > 8.f) continue;

		WantReport(w, f, 0.1f);
	}

	if (shout >= 0) Say(m_A[shout], (shout == owner) ? "내 밭에서 뭐 하는 거요!" : "도둑이야!");

	return true;
}

/* ---------- 농부의 일 ---------- */

// 마을 생업 따라 — 보리밭 마을은 곡식 위주. 제철인 것으로 몇 번 다시 고른다
int SimWorld::FarmerCrop(const Agent& a)
{
	int season = Season();
	int c = FarmerCropRoll(a);
	for (int t = 0; t < 6 && !CropInSeason(c, season); ++t) c = FarmerCropRoll(a);

	return c;
}

int SimWorld::FarmerCropRoll(const Agent& a)
{
	float r = Rnd();

	if (a.village == 3)
	{
		if (r < 0.35f) return CROP_BARLEY;
		if (r < 0.6f) return CROP_WHEAT;
		if (r < 0.75f) return CROP_POTATO;
		if (r < 0.88f) return CROP_CARROT;
		if (r < 0.96f) return CROP_CABBAGE;
		return CROP_PUMPKIN;
	}

	static const float W[CROP_COUNT] = { 0.2f, 0.15f, 0.2f, 0.2f, 0.15f, 0.1f };
	for (int k = 0; k < CROP_COUNT; ++k)
	{
		r -= W[k];
		if (r <= 0.f) return k;
	}

	return CROP_CARROT;
}

// 손볼 밭 — 거둘 것(시든 것), 빈 밭, 마른 밭 순서. 같은 순위면 가까운 쪽
int SimWorld::PickPlot(const Agent& a) const
{
	int best = -1, bestRank = 0;
	float bestD = 1e9f;
	bool rain = m_RainLeft > 0;

	for (int i = 0; i < m_PlotN; ++i)
	{
		const Plot& p = m_Plots[i];
		if (p.owner != a.id) continue;

		int rank = 0;
		if (p.crop >= 0 && (p.withered || p.flat || p.grow >= 1.f))
			rank = 3;
		else if (p.crop < 0 && Season() != SEASON_WINTER)	// 겨울에는 심지 않는다
			rank = 2;
		else if (p.water <= 60.f && !rain)
			rank = 1;

		if (rank == 0) continue;

		float d = Dist2(a.x, a.y, (float)p.x, (float)p.y);
		if (rank > bestRank || (rank == bestRank && d < bestD))
		{
			best = i;
			bestRank = rank;
			bestD = d;
		}
	}

	return best;
}

void SimWorld::FarmerAct(Agent& a, Plot& p)
{
	if (p.crop >= 0 && p.flat && !p.withered)
	{
		p.flat = false;
		p.dry = 0.f;
		if (Rnd() < 0.4f) Say(a, "바람에 다 쓰러졌네…");
		return;
	}

	if (p.crop >= 0 && p.withered)
	{
		p.crop = -1;
		p.withered = false;
		p.fert = false;
		p.flat = false;
		if (Rnd() < 0.4f) Say(a, "물을 못 줬더니 다 말라 버렸군.");
		return;
	}

	if (p.crop >= 0 && p.grow >= 1.f)
	{
		// 거둔 것 — 반은 먹고 반은 판다
		const FoodDef& F = FOODS[p.crop];
		int n = F.yieldMin + (int)(Rnd() * (F.yieldMax - F.yieldMin + 1));
		a.wealth += (F.price * n) / 2 + 1;
		a.need[ND_HUNGER] = (a.need[ND_HUNGER] > 6.f) ? a.need[ND_HUNGER] - 6.f : 0.f;
		a.need[ND_MEANING] = (a.need[ND_MEANING] > 5.f) ? a.need[ND_MEANING] - 5.f : 0.f;

		if (Rnd() < 0.3f)
		{
			char buf[80];
			sprintf_s(buf, "%s%s 잘 여물었다.", F.name, HasBatchim(F.name) ? "이" : "가");
			Say(a, buf);
		}

		p.crop = -1;
		p.grow = 0.f;
		p.fert = false;
		return;
	}

	if (p.crop < 0)
	{
		p.crop = FarmerCrop(a);
		p.grow = 0.f;
		p.dry = 0.f;
		p.withered = false;
		p.water = (m_RainLeft > 0) ? WATER_LAST : p.water;
		return;
	}

	p.water = WATER_LAST;
	p.dry = 0.f;
}

// 일하는 동안 매 분 — 손볼 밭으로 걸어가 몇 분 일하고, 다음 밭으로
void SimWorld::FarmTick(Agent& a)
{
	if (a.state != ST_PERFORM) return;

	if (a.plot < 0 || a.plot >= m_PlotN || m_Plots[a.plot].owner != a.id) a.plot = PickPlot(a);

	if (a.plot < 0)
	{
		a.farmAct = 0;
		return;
	}

	Plot& p = m_Plots[a.plot];

	// 밭 바로 아래 칸에 서서 위를 보고 일한다
	float sx = (float)p.x, sy = (float)p.y + 1.f;
	if (Dist2(a.x, a.y, sx, sy) > 1.3f && Dist2(a.x, a.y, (float)p.x, (float)p.y) > 1.3f)
	{
		a.farmAct = 0;
		a.farmT = 0.f;
		if (!TravelTo(a, sx, sy)) a.plot = -1;
		return;
	}

	float dx = (float)p.x - a.x, dy = (float)p.y - a.y;
	float d = sqrtf(dx * dx + dy * dy);
	if (d > 0.01f)
	{
		a.dirX = dx / d;
		a.dirY = dy / d;
	}

	a.farmAct = (p.crop >= 0 && (p.withered || p.flat || p.grow >= 1.f)) ? 3 : (p.crop < 0 ? 1 : 2);
	a.farmT += 1.f;

	// 부지런한 사람일수록 손이 빠르다
	float need = 6.f - a.trait[TR_DISCIPLINE] / 100.f * 3.f;
	if (a.farmT < need) return;

	FarmerAct(a, p);
	a.farmT = 0.f;
	a.plot = PickPlot(a);
	if (a.plot < 0) a.farmAct = 0;
}

int SimWorld::FarmingAt(int i) const
{
	if (i < 0 || i >= m_Count) return 0;

	const Agent& a = m_A[i];
	if (a.role != ROLE_FARMER || a.goal != GOAL_WORK || a.state != ST_PERFORM || a.moving) return 0;

	return a.farmAct;
}
