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

// 종류마다 체력·보상이 다르다. 늑대와 멧돼지는 덤비고 사슴과 까마귀는 달아난다.
static void SetupCombat(Beast& b)
{
	switch (b.kind)
	{
	case BK_WOLF:
		b.maxHp = 26;
		b.xp = 14;
		b.hostile = true;
		break;

	case BK_BOAR:
		b.maxHp = 38;
		b.xp = 20;
		b.hostile = true;
		break;

	case BK_DEER:
		b.maxHp = 16;
		b.xp = 8;
		b.hostile = false;
		break;

	default:
		b.maxHp = 9;
		b.xp = 5;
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

// 플레이어 둘레의 고리에 세운다. 마을 안쪽에는 세우지 않고, 되도록 울타리 밖 숲에 세운다.
void Beasts::Spawn(Beast& b, World& w, float px, float py)
{
	for (int tries = 0; tries < 60; ++tries)
	{
		float ang = Rnd() * 6.2831853f;
		float dist = 18.f + Rnd() * 16.f;
		float x = px + cosf(ang) * dist;
		float y = py + sinf(ang) * dist;
		int tx = (int)floorf(x + 0.5f), ty = (int)floorf(y + 0.5f);

		if (w.Blocked(tx, ty)) continue;

		float fromCenter = sqrtf(x * x + y * y);
		if (fromCenter < VILLAGE_SAFE_R + 4.f) continue;
		if (fromCenter < (float)VILLAGE_R + 1.f && Rnd() < 0.9f) continue;

		unsigned char g = w.G(tx, ty);
		float r = Rnd();

		if (g == G_MARSH || g == G_SHORE)
			b.kind = (r < 0.55f) ? BK_BOAR : BK_CROW;
		else if (r < 0.36f)
			b.kind = BK_WOLF;
		else if (r < 0.64f)
			b.kind = BK_DEER;
		else if (r < 0.86f)
			b.kind = BK_BOAR;
		else
			b.kind = BK_CROW;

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
	m_N = MAX_BEASTS;

	for (int i = 0; i < m_N; ++i) Spawn(m_B[i], w, px, py);
}

void Beasts::Recycle(World& w, float px, float py, float dt)
{
	if (!m_Roam) return;

	for (int i = 0; i < m_N; ++i)
	{
		Beast& b = m_B[i];

		if (!b.alive)
		{
			b.dead += dt;
			if (b.dead > 7.f) Spawn(b, w, px, py);
			continue;
		}

		float dx = px - b.x, dy = py - b.y;
		if (dx * dx + dy * dy > 48.f * 48.f) Spawn(b, w, px, py);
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
			b.kind = BK_BOAR;
		else if (r < 0.88f)
			b.kind = BK_DEER;
		else
			b.kind = BK_CROW;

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
		case BK_BOAR:
			speed = 2.2f;
			break;
		default:
			speed = 3.0f;
			break;
		}

		float tx = 0.f, ty = 0.f;
		int id = -2;
		bool seen = prey(pctx, b.x, b.y, b.hostile ? 11.f : 9.f, &tx, &ty, &id);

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
			float r = sqrtf(b.x * b.x + b.y * b.y);

			if (r < m_KeepOut && r > 0.01f)
			{
				b.vx = b.x / r;
				b.vy = b.y / r;
			}
		}

		b.moving = (fabsf(b.vx) + fabsf(b.vy)) > 0.01f;
		if (!b.moving) continue;

		b.walk += dt;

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
