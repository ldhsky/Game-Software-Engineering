#include "stdafx.h"
#include "Game.h"
#include "Iso.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// 현상금 — 두 방향
//   잡는 쪽: 마을 광장의 현상금 게시판(E)에 수배된 주민이 붙는다. 지치게 만든 수배자에게 Q 로 밧줄을 걸어
//            끌고 가 순찰병 곁에서 E 로 넘기면 현상금을 받는다.
//   쫓기는 쪽: 플레이어가 수배되면 현상금이 붙는다. 마을 밖에 나가 있으면 현상금 사냥꾼이 석궁을 들고 쫓아온다.
//            쓰러뜨리면 그의 돈주머니를, 그에게 쓰러지면 현상금을 건 마을 감옥으로 끌려간다.

static const float BIND_RANGE = 2.4f;
static const float HUNTER_RANGE = 7.5f;		// 이 안이면 멈춰 서서 겨눈다
static const float BOLT_SPEED = 13.f;		// 타일/초
static const int BOUNTY_MIN = 25;			// 이만큼 현상금이 붙어야 사냥꾼이 온다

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

/* ---------- 준비 ---------- */

void Game::BountyInit()
{
	m_BoardModel = m_R ? m_R->FindModel("bounty_board") : -1;
	if (m_BoardModel < 0 && m_R) m_BoardModel = m_R->FindModel("lectern_ledger");
	m_PosterModel = m_R ? m_R->FindModel("wanted_poster") : -1;

	bool skin = (m_R && m_HumanSet >= 0);
	m_CrossbowPart = skin ? m_R->FindSkinPart(m_HumanSet, "weapon_crossbow") : -1;
	m_HunterHatPart = skin ? m_R->FindSkinPart(m_HumanSet, "hat_bounty_hunter") : -1;
	m_HClipAim = skin ? m_R->FindClip(m_HumanSet, "crossbow_aim") : -1;
	m_HClipFire = skin ? m_R->FindClip(m_HumanSet, "crossbow_fire") : -1;
	m_HClipBound = skin ? m_R->FindClip(m_HumanSet, "bound_idle") : -1;
	m_HClipDrag = skin ? m_R->FindClip(m_HumanSet, "drag_walk") : -1;

	// 사냥꾼 — 검붉은 행색에 석궁 (없으면 도끼)
	Agent fake{};
	fake.role = ROLE_PEDDLER;
	fake.age = AGE_ADULT;

	CharStyle st = MakeStyle(0.20f, 0.12f, 0.10f, 2, 0, false, 909u);
	BuildHumanLook(&fake, st, 909u, &m_HunterLook);
	NpcHoldPart(m_HunterLook, (m_CrossbowPart >= 0) ? m_CrossbowPart : m_WeaponPart[1]);
	if (m_HunterHatPart >= 0 && m_HunterLook.n < 16) m_HunterLook.parts[m_HunterLook.n++] = m_HunterHatPart;
	m_HunterAnim = AnimState();

	m_Hunter.on = false;
	m_HunterN = 0;
	m_HunterCd = 90.f;
	for (int i = 0; i < 8; ++i) m_Bolts[i].on = false;
	m_BoardOpen = -1;
}

/* ---------- 게시판 ---------- */

// 광장 모서리 — 오른쪽 위 (벤치 반대편)
bool Game::BoardPos(int v, float* x, float* y) const
{
	Place p;
	if (!World_VillagePlace(v, PL_PLAZA, &p)) return false;

	*x = floorf(p.x + p.radius + 1.5f);
	*y = floorf(p.y - p.radius - 1.5f);
	return true;
}

int Game::BoardNear(float range) const
{
	if (m_Mode != MODE_TUTORIAL) return -1;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		float bx, by;
		if (BoardPos(v, &bx, &by) && Dist(bx, by, m_PX, m_PY) < range) return v;
	}

	return -1;
}

void Game::BoardKey(unsigned char key)
{
	if (key == 'q' || key == 9 || key == 'e') m_BoardOpen = -1;
}

/* ---------- 묶기와 넘기기 ---------- */

// 밧줄이 닿는 수배자 — 가장 가까운 사람
int Game::BindCandidate() const
{
	if (m_Mode != MODE_TUTORIAL) return -1;

	int best = -1;
	float bd = BIND_RANGE;

	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		const Agent& a = m_Sim.At(i);
		if (!a.alive || a.crime < 0 || a.bound || a.goal == GOAL_JAILED || a.state == ST_INSIDE) continue;

		float d = Dist(a.x, a.y, m_PX, m_PY);
		if (d < bd)
		{
			bd = d;
			best = i;
		}
	}

	return best;
}

// Q — 짐승이 없을 때. 수배자가 곁에 없으면 false
bool Game::BindWanted()
{
	int k = BindCandidate();
	if (k < 0) return false;

	const Agent& a = m_Sim.At(k);
	char buf[200];
	int r = m_Sim.PlayerBind(k);

	if (r == 2)
	{
		sprintf_s(buf, "%s%s 아직 힘이 남아 뿌리친다. F 로 쳐서 지치게 만들자. (체력 6할 아래)", a.name,
				  Batchim(a.name) ? "은" : "는");
		Toast(buf);
		return true;
	}

	if (r != 0) return false;

	float dx = a.x - m_PX, dy = a.y - m_PY, d = sqrtf(dx * dx + dy * dy) + 0.001f;
	m_FaceX = dx / d;
	m_FaceY = dy / d;
	m_PlayerAnim.attack = 0.5f;
	m_PlayerAnim.attackRate = 1.6f;
	m_RopeCd = 0.6f;

	sprintf_s(buf, "%s%s 묶었다. 순찰병 곁으로 끌고 가 E 로 넘기자. (현상금 %d)", a.name, Batchim(a.name) ? "을" : "를",
			  m_Sim.VillagerBounty(k));
	Toast(buf);
	return true;
}

// E — 끌고 온 수배자가 있고 순찰병·간수가 곁에 있으면 넘긴다
bool Game::DeliverToGuard()
{
	if (m_Mode != MODE_TUTORIAL || m_Sim.BoundCount() == 0) return false;

	int guard = -1;
	float gd = 2.6f;

	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		const Agent& a = m_Sim.At(i);
		if (!m_Sim.Targetable(i) || (a.role != ROLE_GUARD && a.role != ROLE_JAILER)) continue;

		float d = Dist(a.x, a.y, m_PX, m_PY);
		if (d < gd)
		{
			gd = d;
			guard = i;
		}
	}

	if (guard < 0) return false;

	int n = m_Sim.BoundCount();
	int reward = m_Sim.DeliverBound(guard);
	if (reward <= 0) return false;

	m_Stats.coins += reward;
	StatsGainXp(&m_Stats, 15 * n);

	char buf[160];
	sprintf_s(buf, "%s에게 수배자 %d명을 넘겼다. 현상금 동전 +%d", m_Sim.At(guard).name, n, reward);
	Toast(buf);
	sprintf_s(buf, "+%d", reward);
	AddText(m_PX, m_PY, buf, 1.6f, 1.4f, 0.5f);
	return true;
}

/* ---------- 현상금 사냥꾼 ---------- */

void Game::HunterSpawn()
{
	int v = m_Sim.PlayerBountyVillage();
	if (v < 0) return;

	// 플레이어에게서 15칸 떨어진, 막히지 않은 마을 밖 자리
	float a0 = Rnd01() * 6.2832f;
	for (int t = 0; t < 12; ++t)
	{
		float a = a0 + t * 0.5236f;
		float x = m_PX + cosf(a) * 15.f, y = m_PY + sinf(a) * 15.f;
		if (MapBlocked(Tile(x), Tile(y)) || World_VillageAt(x, y) >= 0) continue;

		Hunter& h = m_Hunter;
		h.on = true;
		h.x = x;
		h.y = y;
		h.dirX = 0.f;
		h.dirY = 1.f;
		h.level = 1 + m_HunterN;
		h.maxHp = 40 + 20 * h.level;
		h.hp = h.maxHp;
		h.aimT = 0.f;
		h.shootCd = 1.5f;
		h.hurt = 0.f;
		h.lost = 0.f;
		h.village = v;
		++m_HunterN;
		m_HunterAnim = AnimState();

		char buf[160];
		sprintf_s(buf, "현상금 사냥꾼이 쫓아온다! (%s의 현상금 %d)  마을 안으로 피하거나 맞서 싸우자.", World_Village(v).name,
				  m_Sim.PlayerBounty());
		Toast(buf);
		return;
	}
}

bool Game::HunterInReach(float fx, float fy) const
{
	if (!m_Hunter.on) return false;

	float dx = m_Hunter.x - m_PX, dy = m_Hunter.y - m_PY, d = sqrtf(dx * dx + dy * dy);
	if (d > 2.1f) return false;

	return d < 0.3f || (dx * fx + dy * fy) / d >= 0.45f;
}

void Game::HunterHit(int dmg)
{
	Hunter& h = m_Hunter;
	if (!h.on) return;

	h.hp -= dmg;
	h.hurt = 0.18f;
	h.aimT = 0.f;	// 맞으면 겨눈 것이 흐트러진다
	m_NoCombat = 0.f;

	char buf[160];
	sprintf_s(buf, "%d", dmg);
	AddText(h.x, h.y, buf, 1.6f, 1.2f, 0.9f);
	SpawnPuff(h.x, h.y, 0);

	if (h.hp > 0) return;

	// 쓰러뜨렸다 — 돈주머니를 챙긴다. 다음 사냥꾼은 더 세게, 조금 늦게 온다
	int purse = 15 + 8 * h.level;
	m_Stats.coins += purse;
	StatsGainXp(&m_Stats, 20 * h.level);
	h.on = false;
	m_HunterCd = 300.f;

	sprintf_s(buf, "현상금 사냥꾼을 쓰러뜨렸다. 돈주머니 동전 +%d", purse);
	Toast(buf);
	sprintf_s(buf, "+%d", purse);
	AddText(m_PX, m_PY, buf, 1.6f, 1.4f, 0.5f);
}

void Game::HunterUpdate(float dt)
{
	Hunter& h = m_Hunter;
	int bounty = m_Sim.PlayerBounty();
	bool inVillage = World_VillageAt(m_PX, m_PY) >= 0;

	if (!h.on)
	{
		// 현상금이 붙은 채 마을 밖에 있으면 시간이 간다
		if (bounty >= BOUNTY_MIN && !inVillage && !m_Jailed) m_HunterCd -= dt;
		if (m_HunterCd <= 0.f && bounty >= BOUNTY_MIN && !inVillage && !m_Jailed)
		{
			m_HunterCd = 120.f;
			HunterSpawn();
		}
		return;
	}

	if (h.hurt > 0.f) h.hurt -= dt;
	if (h.shootCd > 0.f) h.shootCd -= dt;

	// 죗값을 치렀거나 감옥에 갔다 — 사냥꾼은 떠난다
	if (bounty <= 0 || m_Jailed)
	{
		h.on = false;
		m_HunterCd = 240.f;
		if (!m_Jailed) Toast("현상금이 사라졌다. 사냥꾼이 떠난다.");
		return;
	}

	float dx = m_PX - h.x, dy = m_PY - h.y, d = sqrtf(dx * dx + dy * dy) + 0.001f;
	h.dirX = dx / d;
	h.dirY = dy / d;

	// 마을 안으로는 들어오지 않는다 — 밖에서 기다리다 지치면 떠난다
	if (inVillage)
	{
		h.lost += dt;
		h.aimT = 0.f;
		if (h.lost > 45.f)
		{
			h.on = false;
			m_HunterCd = 240.f;
			Toast("현상금 사냥꾼이 기다리다 떠났다.");
		}
		return;
	}

	h.lost = 0.f;

	// 너무 멀리 달아났으면 뒤를 밟아 가까이 나타난다
	if (d > 40.f)
	{
		h.x = m_PX - h.dirX * 16.f;
		h.y = m_PY - h.dirY * 16.f;
		return;
	}

	if (d > HUNTER_RANGE - 1.f)
	{
		float sp = (d > 12.f) ? 6.2f : 4.2f;
		float nx = h.x + h.dirX * sp * dt, ny = h.y + h.dirY * sp * dt;

		if (World_VillageAt(nx, ny) < 0)
		{
			if (!MapBlocked(Tile(nx), Tile(h.y))) h.x = nx;
			if (!MapBlocked(Tile(h.x), Tile(ny))) h.y = ny;
		}

		if (d > HUNTER_RANGE)
		{
			h.aimT = 0.f;
			return;
		}
	}

	// 겨누고 쏜다
	h.aimT += dt;
	if (h.aimT < 0.7f || h.shootCd > 0.f) return;

	for (int i = 0; i < 8; ++i)
	{
		Bolt& b = m_Bolts[i];
		if (b.on) continue;

		// 달리는 쪽을 조금 앞질러 겨눈다
		float tx = m_PX + m_VX * 0.25f, ty = m_PY + m_VY * 0.25f;
		float bx = tx - h.x, by = ty - h.y, bl = sqrtf(bx * bx + by * by) + 0.001f;

		b.on = true;
		b.x = h.x + h.dirX * 0.4f;
		b.y = h.y + h.dirY * 0.4f;
		b.vx = bx / bl * BOLT_SPEED;
		b.vy = by / bl * BOLT_SPEED;
		b.life = 1.2f;
		b.dmg = 5 + 2 * h.level;
		break;
	}

	h.aimT = 0.f;
	h.shootCd = 2.4f - (h.level * 0.15f > 0.8f ? 0.8f : h.level * 0.15f);
	m_HunterAnim.attack = 0.6f;
	m_HunterAnim.attackRate = 1.4f;
}

void Game::BountyUpdate(float dt)
{
	if (m_Mode != MODE_TUTORIAL) return;

	HunterUpdate(dt);

	// 쇠뇌 화살
	for (int i = 0; i < 8; ++i)
	{
		Bolt& b = m_Bolts[i];
		if (!b.on) continue;

		b.x += b.vx * dt;
		b.y += b.vy * dt;
		b.life -= dt;

		if (b.life <= 0.f || MapBlocked(Tile(b.x), Tile(b.y)))
		{
			b.on = false;
			continue;
		}

		// 회피 중이면 빗나간다
		if (m_Jailed || m_DashT > 0.f || Dist(b.x, b.y, m_PX, m_PY) > 0.55f) continue;

		b.on = false;
		int dmg = b.dmg - m_Stats.def / 3;
		if (dmg < 1) dmg = 1;

		m_Stats.hp -= dmg;
		m_HurtFlash = 0.35f;
		m_NoCombat = 0.f;

		char buf[160];
		sprintf_s(buf, "-%d", dmg);
		AddText(m_PX, m_PY, buf, 1.7f, 0.4f, 0.35f);

		if (m_Stats.hp > 0) continue;

		// 붙잡혔다 — 현상금을 건 마을 감옥으로
		int v = (m_Hunter.village >= 0) ? m_Hunter.village : m_Sim.PlayerBountyVillage();
		m_Hunter.on = false;
		m_HunterCd = 300.f;
		for (int k = 0; k < 8; ++k) m_Bolts[k].on = false;

		m_Stats.hp = m_Stats.maxHp / 2;
		m_Sim.ReleaseBound();
		if (v >= 0) m_Sim.SetPlayerVillage(v);
		GoToJail();

		sprintf_s(buf, "현상금 사냥꾼에게 붙잡혀 %s 감옥으로 끌려왔다.", v >= 0 ? World_Village(v).name : "마을");
		Toast(buf);
		return;
	}
}

/* ---------- 그리기 ---------- */

void Game::DrawBounty()
{
	if (m_Mode != MODE_TUTORIAL) return;

	float d0 = m_R->Depth();
	char buf[96];

	// 게시판과 수배서 — 그 마을에 수배된 사람 수만큼 (최대 셋)
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		float bx, by;
		if (!BoardPos(v, &bx, &by)) continue;

		float sx, sy;
		ToScreen(bx, by, &sx, &sy);
		if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

		float mul, addR, addG, addB;
		MeshTint(bx, by, sx, sy, &mul, &addR, &addG, &addB);
		m_R->SoftShadow(sx + 6.f, sy - 2.f, 22.f, 8.f, 1.f - FogT(bx, by));
		m_R->DrawModel(m_BoardModel, bx, by, 0.f, 0.f, 1.f, mul, addR, addG, addB);

		int wanted = 0;
		for (int i = 0; i < m_Sim.Count(); ++i)
		{
			const Agent& a = m_Sim.At(i);
			if (a.alive && a.crime >= 0 && a.goal != GOAL_JAILED && a.village == v) ++wanted;
		}

		// 게시판 앞면의 자리 (Housing/extras.json poster_slots — 미터 x, 높이 z, 앞면 y -0.06) → 타일은 /2, 앞이 +y
		static const float SLOT[6][2] = { { -0.42f, 0.95f }, { 0.f, 0.95f }, { 0.42f, 0.95f },
										  { -0.42f, 1.3f },	 { 0.f, 1.3f },	 { 0.42f, 1.3f } };
		if (m_PosterModel >= 0)
			for (int k = 0; k < wanted && k < 6; ++k)
				m_R->DrawModel(m_PosterModel, bx + SLOT[k][0] * 0.5f, by + 0.03f, SLOT[k][1] * 0.5f, 0.f, 1.f, mul, addR, addG,
							   addB);

		if (Dist(bx, by, m_PX, m_PY) < 7.f)
		{
			m_R->SetBillboardAt(bx, by);
			sprintf_s(buf, wanted > 0 ? "현상금 게시판 (수배 %d)" : "현상금 게시판", wanted);
			m_F.DrawShadowed(sx - m_F.Measure(buf) * 0.5f, sy + 70.f, buf, 1.2f, 0.95f, 0.55f, 0.9f);
			m_R->SetDepth(d0);
		}
	}

	// 묶은 수배자에게 이어진 밧줄
	float px, py;
	ToScreen(m_PX, m_PY, &px, &py);

	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		const Agent& a = m_Sim.At(i);
		if (!a.alive || !a.bound) continue;

		float ax, ay;
		ToScreen(a.x, a.y, &ax, &ay);
		float lx = ax - px, ly = ay - py, ll = sqrtf(lx * lx + ly * ly) + 0.001f;
		float nx = -ly / ll * 1.2f, ny = lx / ll * 1.2f;

		m_R->SetBillboardAt((a.x + m_PX) * 0.5f, (a.y + m_PY) * 0.5f);
		m_R->Quad(px + nx, py + 26.f + ny, ax + nx, ay + 24.f + ny, ax - nx, ay + 24.f - ny, px - nx, py + 26.f - ny, 0.42f,
				  0.32f, 0.18f, 0.95f);
	}

	// 묶을 수 있는 수배자 — 머리 위 안내
	int bc = BindCandidate();
	if (bc >= 0)
	{
		const Agent& a = m_Sim.At(bc);
		float ax, ay;
		ToScreen(a.x, a.y, &ax, &ay);
		bool weak = (a.state == ST_DOWNED || a.hp <= a.maxHp * 0.6f);
		sprintf_s(buf, weak ? "[Q] 묶기 — 현상금 %d" : "수배자 — 지치게 하자 (F)", m_Sim.VillagerBounty(bc));

		m_R->SetBillboardAt(a.x, a.y);
		m_F.DrawShadowed(ax - m_F.Measure(buf) * 0.5f, ay + 74.f, buf, weak ? 1.3f : 1.1f, weak ? 1.1f : 0.6f, 0.45f, 0.95f);
	}

	// 현상금 사냥꾼
	const Hunter& h = m_Hunter;
	if (h.on)
	{
		float sx, sy;
		ToScreen(h.x, h.y, &sx, &sy);

		if (sx > -m_CullX && sx < m_CullX && sy > -m_CullY && sy < m_CullY)
		{
			m_R->SetBillboardAt(h.x, h.y);
			m_R->SoftShadow(sx + 5.f, sy - 1.f, 9.f, 4.4f, 1.f - FogT(h.x, h.y));

			// 겨누는 동안은 겨누기 자세 (없으면 낚싯대 든 자세 — 팔을 앞으로 뻗는다)
			m_HunterAnim.force = -1;
			if (h.aimT > 0.f && m_HunterAnim.attack <= 0.f)
				m_HunterAnim.force = (m_HClipAim >= 0) ? m_HClipAim : m_PClip[PC_HOLD];
			if (m_HunterAnim.attack > 0.f && m_HClipFire >= 0) m_HunterAnim.force = m_HClipFire;

			CharSetFog(0.f, 0.f, 0.f, 0.f);
			if (!DrawHuman3D(m_HunterLook, m_HunterAnim, h.x, h.y, h.dirX, h.dirY))
				m_R->Ellipse(sx, sy + 20.f, 8.f, 18.f, 10, 0.30f, 0.12f, 0.10f, 1.f);

			m_R->SetBillboardAt(h.x, h.y);
			sprintf_s(buf, "현상금 사냥꾼 Lv %d", h.level);
			m_F.DrawShadowed(sx - m_F.Measure(buf) * 0.5f, sy + 70.f, buf, 1.4f, 0.55f, 0.45f, 0.95f);

			float k = h.maxHp > 0 ? (float)h.hp / h.maxHp : 0.f;
			m_R->Rect(sx, sy + 62.f, 40.f, 5.f, 0.03f, 0.04f, 0.04f, 0.8f);
			m_R->Rect(sx - 20.f + k * 20.f, sy + 62.f, 40.f * k, 4.f, 0.85f, 0.25f, 0.20f, 1.f);
		}
	}

	// 쇠뇌 화살 — 날아가는 방향으로 누운 짧은 막대
	for (int i = 0; i < 8; ++i)
	{
		const Bolt& b = m_Bolts[i];
		if (!b.on) continue;

		float sx, sy, ex, ey;
		ToScreen(b.x, b.y, &sx, &sy);
		ToScreen(b.x - b.vx * 0.04f, b.y - b.vy * 0.04f, &ex, &ey);
		float lx = ex - sx, ly = ey - sy, ll = sqrtf(lx * lx + ly * ly) + 0.001f;
		float nx = -ly / ll * 1.3f, ny = lx / ll * 1.3f;

		m_R->SetBillboardAt(b.x, b.y);
		m_R->Quad(sx + nx, sy + 22.f + ny, ex + nx, ey + 22.f + ny, ex - nx, ey + 22.f - ny, sx - nx, sy + 22.f - ny, 0.35f,
				  0.26f, 0.16f, 1.f);
	}

	m_R->SetDepth(d0);
}

void Game::DrawBoardPanel()
{
	int v = m_BoardOpen;
	if (v < 0) return;

	char buf[200];
	float x0 = -320.f, top = 210.f;

	m_R->Rect(0.f, 0.f, 700.f, 480.f, 0.026f, 0.024f, 0.022f, 0.96f);
	m_R->Rect(0.f, top - 26.f, 700.f, 2.f, 0.75f, 0.45f, 0.20f, 1.f);

	sprintf_s(buf, "%s 현상금 게시판", World_Village(v).name);
	m_FB.DrawShadowed(x0, top, buf, 1.1f, 0.82f, 0.50f);

	int mine = m_Sim.PlayerBounty();
	if (mine > 0)
		sprintf_s(buf, "내게 걸린 현상금 %d", mine);
	else
		sprintf_s(buf, "내게 걸린 현상금 없음");
	m_F.DrawShadowed(150.f, top + 4.f, buf, mine > 0 ? 1.3f : 0.7f, mine > 0 ? 0.5f : 0.75f, mine > 0 ? 0.4f : 0.7f);

	float y = top - 56.f;
	m_F.DrawShadowed(x0, y, "수배자 — 이름 · 직업 · 죄 · 지금 있는 곳 · 현상금", 0.62f, 0.66f, 0.62f);
	y -= 28.f;

	int rows = 0;
	for (int pass = 0; pass < 2; ++pass)
	{
		// 이 마을 사람부터, 그다음 다른 마을
		for (int i = 0; i < m_Sim.Count() && rows < 12; ++i)
		{
			const Agent& a = m_Sim.At(i);
			if (!a.alive || a.crime < 0 || a.goal == GOAL_JAILED) continue;
			if ((pass == 0) != (a.village == v)) continue;

			const char* where = a.bound ? "묶여 끌려가는 중" : (a.at >= 0 ? World_Village(a.at).name : "길 위");
			sprintf_s(buf, "  %s · %s · %s · %s      %d", a.name, RoleOf(a.role).title, LawOf(a.crime).name, where,
					  m_Sim.VillagerBounty(i));

			float c = (pass == 0) ? 0.95f : 0.7f;
			m_F.DrawShadowed(x0, y, buf, c, c * 0.92f, c * 0.8f);
			y -= 24.f;
			++rows;
		}
	}

	if (rows == 0) m_F.DrawShadowed(x0, y, "  지금은 수배된 사람이 없다.", 0.46f, 0.48f, 0.46f);

	m_F.DrawShadowed(x0, -196.f, "F 로 쳐서 지치게(체력 6할 아래) → Q 밧줄로 묶기 → 순찰병 곁에서 E 로 넘기면 현상금", 0.56f, 0.60f,
					 0.56f);
	m_F.DrawShadowed(x0, -220.f, "수배된 채 마을 밖에 오래 있으면 현상금 사냥꾼이 쫓아온다.    Q · E 닫기", 0.56f, 0.60f, 0.56f);
}
