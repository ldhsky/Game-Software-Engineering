#include "stdafx.h"
#include "Actors.h"
#include "World.h"
#include "Char.h"
#include "Level.h"

#include <cmath>

float Beasts::Rnd()
{
	m_Seed = m_Seed * 1664525u + 1013904223u;
	return ((m_Seed >> 8) & 0xFFFF) / 65535.f;
}

// 종류마다 체력·보상이 다르다. 늑대와 표범은 덤비고 사슴과 여우는 달아난다.
static void SetupCombat(Beast& b)
{
	switch (b.kind)
	{
	// 체력은 창 몇 번을 버티도록 — 밧줄로 붙잡을 틈이 있게
	case BK_WOLF:
		b.maxHp = 58;
		b.xp = 14;
		b.hostile = true;
		break;

	case BK_PANTHER:
		b.maxHp = 84;
		b.xp = 20;
		b.hostile = true;
		break;

	case BK_DEER:
		b.maxHp = 36;
		b.xp = 8;
		b.hostile = false;
		break;

	default:
		// 여우 — 사람을 보면 달아난다
		b.maxHp = 28;
		b.xp = 6;
		b.hostile = false;
		break;
	}

	b.hp = b.maxHp;
	b.alive = true;
	b.hurt = 0.f;
	b.atkCd = 0.f;
	b.prey = -2;
	b.dead = 0.f;
}

/* ---------- 마을 모드 ---------- */

// 마을 사이 땅 — 시작 마을에서 바깥 마을로 뻗은 큰길 양옆 띠에 세운다.
// 마을 울타리 가까이와 플레이어 눈앞(avoidR 안)에는 세우지 않는다.
void Beasts::Spawn(Beast& b, World& w, float px, float py, float avoidR)
{
	const Village& home = World_Village(0);

	for (int tries = 0; tries < 80; ++tries)
	{
		int v = 1 + (int)(Rnd() * (World_VillageCount() - 1)) % (World_VillageCount() - 1);
		const Village& outer = World_Village(v);

		// 큰길을 따라 t, 옆으로 side 만큼
		float t = 0.12f + Rnd() * 0.76f;
		float ax = home.x + (outer.x - home.x) * t;
		float ay = home.y + (outer.y - home.y) * t;
		float len = sqrtf((outer.x - home.x) * (outer.x - home.x) + (outer.y - home.y) * (outer.y - home.y));
		float nx = -(outer.y - home.y) / len, ny = (outer.x - home.x) / len;
		float side = (5.f + Rnd() * 34.f) * (Rnd() < 0.5f ? -1.f : 1.f);

		float x = ax + nx * side;
		float y = ay + ny * side;
		int tx = (int)floorf(x + 0.5f), ty = (int)floorf(y + 0.5f);

		float dx = x - px, dy = y - py;
		if (dx * dx + dy * dy < avoidR * avoidR) continue;

		int vi = World_NearestVillage(x, y);
		const Village& nv = World_Village(vi);
		if (sqrtf((x - nv.x) * (x - nv.x) + (y - nv.y) * (y - nv.y)) < (float)VILLAGE_R + 6.f) continue;

		if (w.Blocked(tx, ty)) continue;

		unsigned char g = w.G(tx, ty);
		float r = Rnd();

		if (g == G_MARSH || g == G_SHORE)
			b.kind = (r < 0.55f) ? BK_PANTHER : BK_FOX;
		else if (r < 0.36f)
			b.kind = BK_WOLF;
		else if (r < 0.64f)
			b.kind = BK_DEER;
		else if (r < 0.86f)
			b.kind = BK_PANTHER;
		else
			b.kind = BK_FOX;

		b.x = x;
		b.y = y;
		b.vx = 0.f;
		b.vy = 0.f;
		b.timer = Rnd() * 2.f;
		b.walk = Rnd() * 10.f;
		b.state = 0;
		b.moving = false;
		SetupCombat(b);
		return;
	}

	// 자리를 못 찾으면 이번에는 쉰다 — 다음 재배치 때 다시 시도한다
	b.alive = false;
	b.dead = 0.f;
}

void Beasts::Init(World& w, float px, float py)
{
	m_Roam = true;
	m_KeepOut = (float)VILLAGE_R - 1.f;
	m_N = ROAM_BEASTS;
	m_FX = px;
	m_FY = py;
	m_FR = 70.f;

	for (int i = 0; i < m_N; ++i) Spawn(m_B[i], w, px, py, 0.f);
}

void Beasts::Recycle(World& w, float px, float py, float dt)
{
	if (!m_Roam) return;

	for (int i = 0; i < m_N; ++i)
	{
		Beast& b = m_B[i];
		if (b.alive) continue;

		// 사냥당하면 몇 초 안에 다른 곳에서 — 화면 밖에서 태어나도록 플레이어 둘레는 피한다
		b.dead += dt;
		if (b.dead > 3.f) Spawn(b, w, px, py, 40.f);
	}
}

/* ---------- 레벨 모드 ---------- */

void Beasts::InitLevel(const std::vector<SpawnPoint>& spawns, unsigned int seed)
{
	m_Seed = seed ? seed : 7u;
	m_Roam = false;
	m_KeepOut = 0.f;
	m_N = 0;

	for (size_t i = 0; i < spawns.size() && m_N < MAX_BEASTS; ++i)
	{
		if (spawns[i].tag != 0) continue;

		Beast& b = m_B[m_N++];
		b.x = spawns[i].x + 0.5f;
		b.y = spawns[i].y + 0.5f;
		b.vx = 0.f;
		b.vy = 0.f;
		b.timer = Rnd() * 2.f;
		b.walk = Rnd() * 10.f;
		b.state = 0;
		b.moving = false;

		float r = Rnd();
		if (r < 0.42f)
			b.kind = BK_WOLF;
		else if (r < 0.66f)
			b.kind = BK_PANTHER;
		else if (r < 0.88f)
			b.kind = BK_DEER;
		else
			b.kind = BK_FOX;

		SetupCombat(b);
	}
}

/* ---------- 공통 ---------- */

int Beasts::AliveCount() const
{
	int n = 0;
	for (int i = 0; i < m_N; ++i)
		if (m_B[i].alive) ++n;

	return n;
}

int Beasts::HostileAlive() const
{
	int n = 0;
	for (int i = 0; i < m_N; ++i)
		if (m_B[i].alive && m_B[i].hostile) ++n;

	return n;
}

// 사나운 놈은 가장 가까운 사냥감에게 덤비고, 순한 놈은 가까운 누구에게서든 달아난다.
// 사냥감이 플레이어인지 주민인지는 조회 함수가 정한다 — 짐승은 가리지 않는다.
void Beasts::Update(float dt, BlockFn blocked, void* bctx, PreyFn prey, void* pctx)
{
	for (int i = 0; i < m_N; ++i)
	{
		Beast& b = m_B[i];
		if (!b.alive) continue;

		// 멀리 있는 짐승은 제자리에서 기다린다
		if (m_Roam && m_FR > 0.f)
		{
			float fx = b.x - m_FX, fy = b.y - m_FY;
			if (fx * fx + fy * fy > m_FR * m_FR) continue;
		}

		if (b.hurt > 0.f) b.hurt -= dt;
		if (b.atkCd > 0.f) b.atkCd -= dt;

		float speed = 1.6f;

		switch (b.kind)
		{
		case BK_WOLF:
			speed = 3.0f;
			break;
		case BK_DEER:
			speed = 3.4f;
			break;
		case BK_PANTHER:
			speed = 2.2f;
			break;
		default:
			speed = 3.0f;
			break;
		}

		float tx = 0.f, ty = 0.f;
		int id = -2;
		bool seen = prey(pctx, b.x, b.y, b.hostile ? 11.f * m_Sight : 9.f, &tx, &ty, &id);

		b.prey = (seen && b.hostile) ? id : -2;
		b.timer -= dt;

		float dx = tx - b.x;
		float dy = ty - b.y;
		float d = sqrtf(dx * dx + dy * dy);
		if (d < 0.0001f) d = 0.0001f;

		if (seen && b.hostile)
		{
			// 덤비는 쪽 — 사거리 안으로 들어오면 멈춰 서서 문다
			b.state = 1;

			if (d > 0.95f)
			{
				b.vx = dx / d;
				b.vy = dy / d;
			}
			else
			{
				b.vx = 0.f;
				b.vy = 0.f;
			}
		}
		else if (seen)
		{
			b.state = 2;
			b.vx = -dx / d;
			b.vy = -dy / d;
			speed *= 1.4f;
		}
		else if (b.timer <= 0.f || b.state != 0)
		{
			b.state = 0;
			b.timer = 1.4f + Rnd() * 3.0f;

			if (Rnd() < 0.34f)
			{
				b.vx = 0.f;
				b.vy = 0.f;
			}
			else
			{
				float a = Rnd() * 6.2831853f;
				b.vx = cosf(a);
				b.vy = sinf(a);
			}
		}

		// 쫓는 것이 없으면 울타리 안으로 들어오지 않는다 — 마을 밖으로 돌려보낸다
		if (!seen && m_KeepOut > 0.f)
		{
			const Village& nv = World_Village(World_NearestVillage(b.x, b.y));
			float ox = b.x - nv.x, oy = b.y - nv.y;
			float r = sqrtf(ox * ox + oy * oy);

			if (r < m_KeepOut && r > 0.01f)
			{
				b.vx = ox / r;
				b.vy = oy / r;
			}
		}

		b.moving = (fabsf(b.vx) + fabsf(b.vy)) > 0.01f;
		if (!b.moving) continue;

		b.walk += dt;

		// 체력이 3할 아래로 떨어지면 지쳐 비틀거린다 — 밧줄이 잘 걸린다
		if (b.hp * 10 <= b.maxHp * 3) speed *= 0.55f;

		float nx = b.x + b.vx * speed * dt;
		float ny = b.y + b.vy * speed * dt;

		if (!blocked(bctx, (int)floorf(nx + 0.5f), (int)floorf(b.y + 0.5f)))
			b.x = nx;
		else
			b.vx = -b.vx;

		if (!blocked(bctx, (int)floorf(b.x + 0.5f), (int)floorf(ny + 0.5f)))
			b.y = ny;
		else
			b.vy = -b.vy;
	}
}
