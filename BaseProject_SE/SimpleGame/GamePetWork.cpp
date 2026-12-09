#include "stdafx.h"
#include "Game.h"
#include "Iso.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// 펫이 하는 일 — 데리고 다닐 때
//   여우   가까운 과일나무에서 열매를 물어 온다. 나무가 없으면 땅을 파 씨앗을 찾는다
//   늑대   냄새로 둘레의 사냥감이 어느 쪽에 있는지 알려 준다
//   표범   새 상대를 처음 물 때 덮쳐 두 배로 문다 (GamePet.cpp PetFollow)
//   사슴   짐을 진다 — 물고기 가방이 커지고 조금 빨리 걷는다
// 사육장에 맡긴 짐승은 거름을 낸다. 거름은 그 마을 밭을 북돋고, 모아 가면 심을 때 쓴다 (1.5배 빨리)

static const float FETCH_RANGE = 20.f;	// 여우가 과일나무를 찾는 거리 (타일)

static float Rnd01()
{
	return rand() / (float)RAND_MAX;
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

// 쿼터뷰 화면 기준 방향 — 월드 (+x, +y) 는 화면 오른쪽 아래·왼쪽 아래
static const char* ScreenDir(float dx, float dy)
{
	float sx = dx - dy, sy = -(dx + dy);	// 화면 오른쪽, 화면 위
	float a = atan2f(sy, sx) * 57.2958f;

	if (a < 0.f) a += 360.f;
	static const char* const N[8] = { "오른쪽", "오른쪽 위", "위쪽", "왼쪽 위", "왼쪽", "왼쪽 아래", "아래쪽", "오른쪽 아래" };
	return N[(int)((a + 22.5f) / 45.f) % 8];
}

/* ---------- 준비 ---------- */

void Game::PetWorkInit()
{
	static const char* const CLIP[4] = { "dig", "sniff", "fetch_carry", "pounce" };

	for (int f = 0; f < 3; ++f)
		for (int c = 0; c < 4; ++c)
			m_PetClip[f][c] = (m_R && m_FamilySet[f] >= 0) ? m_R->FindClip(m_FamilySet[f], CLIP[c]) : -1;

	m_PackPart = (m_R && m_FamilySet[1] >= 0) ? m_R->FindSkinPart(m_FamilySet[1], "pack_saddle") : -1;
	m_ManureModel = m_R ? m_R->FindModel("manure_pile") : -1;
	m_Manure = 0;
	m_ManureHour = -1;
	for (int v = 0; v < VILLAGE_MAX; ++v) m_RanchManure[v] = 0;
}

bool Game::DeerActive() const
{
	return m_ActivePet >= 0 && m_ActivePet < m_PetN && m_Pets[m_ActivePet].kind == BK_DEER &&
		   m_Pets[m_ActivePet].home < 0;
}

int Game::FishBagCap() const
{
	return DeerActive() ? FISH_BAG_MAX : FISH_BAG_BASE;
}

const char* Game::PetSkill(int kind) const
{
	switch (kind)
	{
	case BK_WOLF:
		return "냄새로 사냥감 찾기";
	case BK_DEER:
		return "짐 나르기 (가방 +12 · 걸음 조금 빠름)";
	case BK_PANTHER:
		return "덮치기 (첫 공격 두 배)";
	case BK_FOX:
		return "열매·씨앗 물어 오기";
	default:
		return "";
	}
}

// 클립이 없으면 -1 — 보통 걷기·대기로 그린다
int Game::PetPoseClip(const Pet& p) const
{
	if (p.pose <= 0 || p.pose > 4) return -1;

	int fam = (p.kind == BK_DEER) ? 1 : (p.kind == BK_PANTHER ? 2 : 0);
	static const int SLOT[5] = { -1, 0, 1, 2, 3 };
	return m_PetClip[fam][SLOT[p.pose]];
}

/* ---------- 데리고 다니는 펫의 일 ---------- */

void Game::PetMoveTo(Pet& p, float gx, float gy, float speed, float dt)
{
	float dx = gx - p.x, dy = gy - p.y, d = sqrtf(dx * dx + dy * dy);
	p.vx = p.vy = 0.f;
	if (d < 0.05f) return;

	float k = (d < 0.6f) ? d / 0.6f : 1.f;
	p.vx = dx / d * speed * (0.3f + 0.7f * k);
	p.vy = dy / d * speed * (0.3f + 0.7f * k);

	float nx = p.x + p.vx * dt, ny = p.y + p.vy * dt;
	if (!MapBlocked(Tile(nx), Tile(p.y))) p.x = nx;
	if (!MapBlocked(Tile(p.x), Tile(ny))) p.y = ny;
}

// PetFollow 가 먼저 부른다. 일하는 중이면 true — 따라오기·싸우기를 건너뛴다
bool Game::PetWork(int i, float dt)
{
	Pet& p = m_Pets[i];
	char buf[160];

	if (p.poseT > 0.f)
	{
		p.poseT -= dt;
		if (p.poseT <= 0.f && p.pose == 4) p.pose = 0;
	}

	// 싸우는 중에는 일을 미룬다
	if (p.target >= 0)
	{
		if (p.task != 0)
		{
			p.task = 0;
			p.pose = 0;
		}
		return false;
	}

	if (p.task == 0)
	{
		if (p.jobCd > 0.f)
		{
			p.jobCd -= dt;
			return false;
		}

		if (p.kind == BK_FOX)
		{
			// 둘레에서 열매가 달린 가장 가까운 과일나무
			int bx = 0, by = 0;
			float bd = FETCH_RANGE;
			int cx = Tile(m_PX), cy = Tile(m_PY), R = (int)FETCH_RANGE;

			for (int y = cy - R; y <= cy + R; ++y)
			{
				for (int x = cx - R; x <= cx + R; ++x)
				{
					float d = Dist((float)x, (float)y, m_PX, m_PY);
					if (d >= bd || m_Sim.FruitTreeAt(x, y) < 0 || !m_Sim.FruitReady(x, y)) continue;

					bd = d;
					bx = x;
					by = y;
				}
			}

			p.jobCd = 80.f + Rnd01() * 40.f;

			if (bd < FETCH_RANGE)
			{
				p.task = 1;
				p.gx = (float)bx;
				p.gy = (float)by;
				p.taskT = 25.f;	// 이 안에 닿지 못하면 그만둔다
			}
			else if (Rnd01() < 0.5f)
			{
				p.task = 4;
				p.taskT = 2.2f;
				p.pose = 1;
			}
			return p.task != 0;
		}

		if (p.kind == BK_WOLF)
		{
			p.jobCd = 70.f + Rnd01() * 30.f;

			// 멀리 있는 짐승 — 가까이 있으면 이미 보인다
			int best = -1;
			float bd = 32.f;
			for (int k = 0; k < m_Beasts.Count(); ++k)
			{
				const Beast& b = m_Beasts.At(k);
				float d = Dist(b.x, b.y, m_PX, m_PY);
				if (!b.alive || d < 9.f || d >= bd) continue;

				bd = d;
				best = k;
			}

			if (best < 0) return false;

			const Beast& b = m_Beasts.At(best);
			p.task = 5;
			p.taskT = 1.6f;
			p.pose = 2;
			sprintf_s(buf, "%s%s 냄새를 맡았다 — %s으로 %d칸쯤에 %s", p.name, Batchim(p.name) ? "이" : "가",
					  ScreenDir(b.x - m_PX, b.y - m_PY), (int)bd, BeastName(b.kind));
			Toast(buf);
			return true;
		}

		return false;
	}

	p.taskT -= dt;

	switch (p.task)
	{
	case 1:	// 과일나무로
	{
		// 나무 칸은 막혀 있다 — 다가오는 쪽에서 한 칸 앞에 선다
		p.pose = 0;
		float dx = p.x - p.gx, dy = p.y - p.gy, dl = sqrtf(dx * dx + dy * dy) + 0.001f;
		PetMoveTo(p, p.gx + dx / dl, p.gy + dy / dl, 5.5f, dt);
	}
		if (Dist(p.x, p.y, p.gx, p.gy) < 1.8f)
		{
			p.task = 2;
			p.taskT = 1.6f;
			p.pose = 2;
		}
		else if (p.taskT <= 0.f)
			p.task = 3;
		break;

	case 2:	// 열매를 딴다
		p.vx = p.vy = 0.f;
		if (p.taskT > 0.f) break;

		{
			int k = m_Sim.FruitTreeAt(Tile(p.gx), Tile(p.gy));
			int n = (k >= 0) ? m_Sim.PickFruit(Tile(p.gx), Tile(p.gy)) : 0;
			p.carryKind = (k >= 0) ? FOOD_APPLE + k : FOOD_APPLE;
			p.carryN = n;
		}
		p.task = 3;
		p.taskT = 30.f;
		break;

	case 3:	// 물고 돌아온다
		p.pose = (p.carryN > 0) ? 3 : 0;
		PetMoveTo(p, m_PX - m_FaceX * 0.9f, m_PY - m_FaceY * 0.9f, 6.f, dt);

		if (Dist(p.x, p.y, m_PX, m_PY) < 1.5f || p.taskT <= 0.f)
		{
			if (p.carryN > 0)
			{
				m_Food[p.carryKind] += p.carryN;
				FarmPop(m_PX, m_PY, p.carryKind);
				sprintf_s(buf, "%s%s %s %d개를 물어 왔다.", p.name, Batchim(p.name) ? "이" : "가", FoodOf(p.carryKind).name,
						  p.carryN);
				Toast(buf);
			}

			p.carryN = 0;
			p.task = 0;
			p.pose = 0;
		}
		break;

	case 4:	// 땅을 파서 씨앗을 찾는다 — 싼 씨앗일수록 자주
	{
		p.vx = p.vy = 0.f;
		if (p.taskT > 0.f) break;

		float r = Rnd01();
		int k = (r < 0.35f) ? CROP_BARLEY : (r < 0.6f ? CROP_WHEAT : (r < 0.8f ? CROP_CARROT : (r < 0.93f ? CROP_POTATO : CROP_CABBAGE)));
		int n = 1 + (Rnd01() < 0.3f ? 1 : 0);
		m_Seeds[k] += n;

		sprintf_s(buf, "%s%s 땅을 파서 %s 씨앗 %d개를 찾았다.", p.name, Batchim(p.name) ? "이" : "가", FoodOf(k).name, n);
		Toast(buf);
		p.task = 0;
		p.pose = 0;
		break;
	}

	case 5:	// 냄새 맡기 — 잠깐 멈춰 선다
		p.vx = p.vy = 0.f;
		if (p.taskT <= 0.f)
		{
			p.task = 0;
			p.pose = 0;
		}
		break;

	default:
		p.task = 0;
		p.pose = 0;
		break;
	}

	return true;
}

/* ---------- 사육장 거름 ---------- */

// 사육장 안쪽 구석
bool Game::ManurePos(int v, float* x, float* y) const
{
	const World::Ranch& r = m_World.RanchOf(v);
	if (!r.ok) return false;

	*x = (float)r.x1 - 0.3f;
	*y = (float)r.y0 + 0.3f;
	return true;
}

// 한 시간마다 — 사육장 짐승 한 마리가 거름 하나. 짐승이 많을수록 그 마을 밭이 빨리 자란다
void Game::RanchTick()
{
	int n[VILLAGE_MAX] = {};
	for (int i = 0; i < m_PetN; ++i)
		if (m_Pets[i].home >= 0 && m_Pets[i].home < VILLAGE_MAX) ++n[m_Pets[i].home];

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		float k = 1.f + 0.08f * n[v];
		m_Sim.SetFieldBoost(v, k > 1.5f ? 1.5f : k);
	}

	int hour = SimMinutes() / 60;
	if (m_ManureHour < 0) m_ManureHour = hour;
	if (hour == m_ManureHour) return;

	int passed = hour - m_ManureHour;
	if (passed > 24) passed = 24;
	m_ManureHour = hour;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		m_RanchManure[v] += n[v] * passed;
		if (m_RanchManure[v] > MANURE_MAX) m_RanchManure[v] = MANURE_MAX;
	}
}

// G — 사육장 문이나 거름 무더기 곁이면 모아 간다
bool Game::TakeManure()
{
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		const World::Ranch& r = m_World.RanchOf(v);
		float mx, my;
		if (!r.ok || !ManurePos(v, &mx, &my) || m_RanchManure[v] <= 0) continue;
		if (Dist((float)r.gx, (float)r.gy, m_PX, m_PY) > 2.2f && Dist(mx, my, m_PX, m_PY) > 2.5f) continue;

		int n = m_RanchManure[v];
		m_Manure += n;
		m_RanchManure[v] = 0;

		char buf[128];
		sprintf_s(buf, "사육장 거름 %d을 모았다. 내 밭에 심을 때 하나씩 쓴다 — 1.5배 빨리 자란다. (가진 거름 %d)", n, m_Manure);
		Toast(buf);
		FarmAnim(PC_HARVEST, 3, 0.7f);
		return true;
	}

	return false;
}

void Game::DrawManure()
{
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		float x, y;
		if (m_RanchManure[v] <= 0 || !ManurePos(v, &x, &y)) continue;

		float sx, sy;
		ToScreen(x, y, &sx, &sy);
		if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

		float mul, addR, addG, addB;
		MeshTint(x, y, sx, sy, &mul, &addR, &addG, &addB);
		float s = 0.6f + 0.4f * m_RanchManure[v] / (float)MANURE_MAX;

		if (m_ManureModel >= 0)
			m_R->DrawModel(m_ManureModel, x, y, 0.f, 0.f, s, mul, addR, addG, addB);
		else
		{
			// 모델이 없으면 흙무더기 둘
			m_R->Ellipse(sx, sy + 2.f, 14.f * s, 6.f * s, 12, 0.22f * mul + addR, 0.15f * mul + addG, 0.08f * mul + addB, 1.f);
			m_R->Ellipse(sx - 2.f, sy + 5.f, 9.f * s, 4.5f * s, 10, 0.30f * mul + addR, 0.21f * mul + addG,
						 0.11f * mul + addB, 1.f);
		}
	}
}
