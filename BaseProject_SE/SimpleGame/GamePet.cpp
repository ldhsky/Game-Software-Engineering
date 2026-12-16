#include "stdafx.h"
#include "Game.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// 펫 — 창으로 지치게 한 짐승(체력 3할 이하)을 Q 로 밧줄을 던져 붙잡는다.
// 한 마리는 데리고 다니며 같이 싸우고, 나머지는 마을 사육장에 둔다.
// 사육장 문 앞의 짐승지기에게 E — 사고, 팔고, 데려가고, 맡긴다.

// 종류별 바탕 능력과 값 — 순서는 BeastKind (늑대, 사슴, 표범, 여우)
static const int PET_HP[BK_COUNT] = { 60, 50, 90, 35 };
static const int PET_ATK[BK_COUNT] = { 7, 0, 11, 4 };		 // 사슴은 싸우지 않는다
static const int PET_VALUE[BK_COUNT] = { 60, 45, 110, 35 };	 // 동전
static const int BEAST_BITE[BK_COUNT] = { 5, 0, 8, 2 };		 // 펫이 물었을 때 짐승이 되받아치는 피해

static const float ROPE_T = 0.35f;	   // 밧줄이 날아가는 시간
static const float ROPE_RANGE = 3.5f;

static float Rnd01()
{
	return rand() / (float)RAND_MAX;
}

static float Dist(float ax, float ay, float bx, float by)
{
	return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

// 주격 조사 — 받침이 있으면 '이'
static const char* IGa(const char* word)
{
	size_t n = strlen(word);
	if (n < 3) return "이(가)";

	const unsigned char* p = (const unsigned char*)word + n - 3;
	int cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);

	// 숫자로 끝나는 이름 (늑대 1) — 숫자 읽기로 받침을 본다
	char last = word[n - 1];
	if (last >= '0' && last <= '9') return (last == '2' || last == '4' || last == '5' || last == '9') ? "가" : "이";

	if (cp < 0xAC00 || cp > 0xD7A3) return "이(가)";
	return ((cp - 0xAC00) % 28) ? "이" : "가";
}

// 목적격 조사 — 받침이 있으면 '을'. 숫자로 끝나면 숫자 읽기로
static const char* EulP(const char* word)
{
	size_t n = strlen(word);
	if (n == 0) return "을(를)";

	char last = word[n - 1];
	if (last >= '0' && last <= '9') return (last == '2' || last == '4' || last == '5' || last == '9') ? "를" : "을";
	if (n < 3) return "을(를)";

	const unsigned char* p = (const unsigned char*)word + n - 3;
	int cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
	if (cp < 0xAC00 || cp > 0xD7A3) return "을(를)";
	return ((cp - 0xAC00) % 28) ? "을" : "를";
}

static int PetValue(int kind, int level)
{
	int k = (kind >= 0 && kind < BK_COUNT) ? kind : 0;
	return (int)(PET_VALUE[k] * (1.f + 0.25f * (level - 1)));
}

/* ---------- 준비 ---------- */

void Game::PetInit()
{
	m_PetN = 0;
	m_ActivePet = -1;
	m_KeeperOpen = -1;
	m_StockDay = -1;

	// 짐승지기 — 목동 차림
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		Agent fake{};
		fake.role = ROLE_SHEPHERD;
		fake.age = AGE_ADULT;

		CharStyle st = MakeStyle(0.30f + v * 0.03f, 0.28f, 0.20f, 1, 2, false, 300u + v);
		BuildHumanLook(&fake, st, 300u + v, &m_KeeperLook[v]);
		m_KeeperAnim[v] = AnimState();
	}
}

void Game::PetRestock()
{
	int day = m_Sim.Clock().day;
	if (day == m_StockDay) return;
	m_StockDay = day;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		for (int i = 0; i < PET_STOCK; ++i)
		{
			float r = Rnd01();
			PetStock& s = m_Stock[v][i];
			s.kind = (r < 0.35f) ? BK_WOLF : (r < 0.6f ? BK_DEER : (r < 0.75f ? BK_PANTHER : BK_FOX));
			s.level = 1 + rand() % 2;
			s.sold = false;
		}
	}
}

// 펫을 새로 들인다. home < 0 이면 데리고 다닌다
int Game::PetAdd(int kind, int level, int home, float x, float y)
{
	if (m_PetN >= PET_MAX) return -1;

	Pet& p = m_Pets[m_PetN];
	memset(&p, 0, sizeof(p));
	p.kind = kind;
	p.level = level;
	p.maxHp = PET_HP[kind] + (level - 1) * PET_HP[kind] / 10;
	p.hp = p.maxHp;
	p.atk = PET_ATK[kind] + ((PET_ATK[kind] > 0) ? (level - 1) : 0);
	p.target = -1;
	p.lastTarget = -1;
	p.jobCd = 30.f;
	sprintf_s(p.name, "%s %d", BeastName(kind), ++m_PetSerial[kind]);

	m_PetAnim[m_PetN] = AnimState();
	int i = m_PetN++;

	if (home < 0)
	{
		p.home = -1;
		p.x = x;
		p.y = y;
		m_ActivePet = i;
	}
	else
		PetSendHome(i, home);

	return i;
}

// 사육장으로 보낸다 — 안쪽 아무 자리에
void Game::PetSendHome(int i, int v)
{
	Pet& p = m_Pets[i];
	const World::Ranch& r = m_World.RanchOf(v);

	p.home = v;
	p.target = -1;
	p.x = r.x0 + Rnd01() * (r.x1 - r.x0);
	p.y = r.y0 + Rnd01() * (r.y1 - r.y0);
	p.tx = p.x;
	p.ty = p.y;
	p.vx = p.vy = 0.f;
	m_PetAnim[i] = AnimState();

	if (m_ActivePet == i) m_ActivePet = -1;
}

void Game::PetRemove(int i)
{
	if (i < 0 || i >= m_PetN) return;

	for (int k = i; k + 1 < m_PetN; ++k)
	{
		m_Pets[k] = m_Pets[k + 1];
		m_PetAnim[k] = m_PetAnim[k + 1];
	}
	--m_PetN;

	if (m_ActivePet == i)
		m_ActivePet = -1;
	else if (m_ActivePet > i)
		--m_ActivePet;
}

// 가장 가까운 사육장 마을
int Game::NearestRanch(float x, float y) const
{
	int best = -1;
	float bd = 1e9f;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		const World::Ranch& r = m_World.RanchOf(v);
		if (!r.ok) continue;

		float d = Dist(x, y, (float)r.gx, (float)r.gy);
		if (d < bd)
		{
			bd = d;
			best = v;
		}
	}

	return best;
}

/* ---------- 붙잡기 ---------- */

// 밧줄이 걸릴 확률 — 체력이 낮을수록 잘 잡힌다. 순한 짐승(사슴·여우)은 조금 더 쉽다
static float CaptureChance(const Beast& b)
{
	float lost = 1.f - (float)b.hp / (b.maxHp > 0 ? b.maxHp : 1);
	if (lost < 0.f) lost = 0.f;
	if (lost > 1.f) lost = 1.f;

	float p = 0.06f + 0.86f * powf(lost, 1.4f) + (b.hostile ? 0.f : 0.10f);
	return p > 0.95f ? 0.95f : p;
}

// 밧줄을 던질 짐승 — 가장 가까운 것 (체력과 상관없이. 성공률만 다르다)
int Game::CaptureCandidate() const
{
	int best = -1;
	float bd = ROPE_RANGE;

	for (int i = 0; i < m_Beasts.Count(); ++i)
	{
		const Beast& b = m_Beasts.At(i);
		if (!b.alive) continue;

		float d = Dist(b.x, b.y, m_PX, m_PY);
		if (d < bd)
		{
			bd = d;
			best = i;
		}
	}

	return best;
}

void Game::ThrowRope()
{
	if (m_RopeT > 0.f || m_RopeCd > 0.f || m_Jailed || m_FishState != FS_NONE) return;

	if (m_Mode != MODE_TUTORIAL)
	{
		Toast("여기서는 짐승을 데려갈 수 없다.");
		return;
	}

	int k = CaptureCandidate();

	if (k < 0)
	{
		// 짐승이 없으면 수배자를 묶는다
		if (BindWanted()) return;

		Toast("밧줄이 닿을 만한 짐승이 없다.");
		return;
	}

	if (m_PetN >= PET_MAX)
	{
		Toast("더 키울 자리가 없다. 짐승지기에게 팔자.");
		return;
	}

	const Beast& b = m_Beasts.At(k);
	float dx = b.x - m_PX, dy = b.y - m_PY, d = sqrtf(dx * dx + dy * dy) + 0.001f;

	m_FaceX = m_AimX = dx / d;
	m_FaceY = m_AimY = dy / d;
	m_RopeTarget = k;
	m_RopeT = ROPE_T;
	m_PlayerAnim.attack = 0.5f;
	m_PlayerAnim.attackRate = 1.6f;
	if (m_PlayerAnim.clip == m_HClip[HC_ATTACK]) m_PlayerAnim.t = 0.f;
}

// 밧줄이 닿았다 — 체력이 낮을수록 잘 붙잡힌다
void Game::ResolveRope()
{
	int k = m_RopeTarget;
	m_RopeTarget = -1;
	if (k < 0 || k >= m_Beasts.Count()) return;

	Beast* b = m_Beasts.Mutable(k);
	if (!b->alive) return;

	float p = CaptureChance(*b);
	char buf[160];

	if (Rnd01() > p)
	{
		m_RopeCd = 1.2f;
		b->hurt = 0.2f;
		sprintf_s(buf, "%s%s 밧줄을 끊고 버둥거린다!", BeastName(b->kind), IGa(BeastName(b->kind)));
		Toast(buf);
		return;
	}

	int kind = b->kind;
	float bx = b->x, by = b->y;

	// 숲의 짐승은 한 마리 빠지고, 곧 다른 곳에서 다시 태어난다
	b->alive = false;
	b->dead = 0.f;
	SpawnPuff(bx, by, 0);

	bool follow = (m_ActivePet < 0);
	int home = follow ? -1 : NearestRanch(m_PX, m_PY);
	int i = PetAdd(kind, 1, home, bx, by);
	if (i < 0) return;

	// 잡힌 짐승은 지쳐 있다
	m_Pets[i].hp = m_Pets[i].maxHp / 2;
	m_RopeCd = 0.6f;

	if (follow)
		sprintf_s(buf, "%s%s 붙잡았다! 이제 곁을 따라온다.", BeastName(kind), EulP(BeastName(kind)));
	else
		sprintf_s(buf, "%s%s 붙잡았다. %s 사육장으로 보냈다.", BeastName(kind), EulP(BeastName(kind)),
				  World_Village(home).name);
	Toast(buf);
	AddText(bx, by, "포획!", 0.7f, 1.5f, 0.9f);
}

/* ---------- 매 프레임 ---------- */

void Game::PetUpdate(float dt)
{
	if (m_Mode != MODE_TUTORIAL) return;

	PetRestock();
	RanchTick();

	if (m_RopeCd > 0.f) m_RopeCd -= dt;

	if (m_RopeT > 0.f)
	{
		m_RopeT -= dt;
		if (m_RopeT <= 0.f) ResolveRope();
	}

	m_CaptureHint = (m_FishState == FS_NONE && !m_Jailed) ? CaptureCandidate() : -1;

	for (int i = 0; i < m_PetN; ++i)
	{
		Pet& p = m_Pets[i];
		if (p.hurt > 0.f) p.hurt -= dt;
		if (p.atkCd > 0.f) p.atkCd -= dt;

		if (p.home >= 0)
		{
			// 사육장 — 안을 거닐며 빨리 낫는다
			const World::Ranch& r = m_World.RanchOf(p.home);

			p.regen += dt * 5.f;
			while (p.regen >= 1.f && p.hp < p.maxHp)
			{
				p.regen -= 1.f;
				++p.hp;
			}
			if (p.hp >= p.maxHp) p.regen = 0.f;

			p.wanderT -= dt;
			if (p.wanderT <= 0.f)
			{
				p.wanderT = 2.f + Rnd01() * 4.f;
				p.tx = r.x0 + Rnd01() * (r.x1 - r.x0);
				p.ty = r.y0 + Rnd01() * (r.y1 - r.y0);
			}

			float dx = p.tx - p.x, dy = p.ty - p.y, d = sqrtf(dx * dx + dy * dy);
			if (d > 0.1f)
			{
				p.x += dx / d * 0.8f * dt;
				p.y += dy / d * 0.8f * dt;
				p.pose = 0;
			}
			else if (p.poseT <= 0.f && Rnd01() < 0.004f)
			{
				// 멈춰 선 김에 땅을 판다 — 거름을 고르는 듯이
				p.pose = 1;
				p.poseT = 2.f;
			}

			if (p.poseT > 0.f)
			{
				p.poseT -= dt;
				if (p.poseT <= 0.f) p.pose = 0;
			}
			continue;
		}

		PetFollow(i, dt);
	}
}

// 데리고 다니는 펫 — 곁을 따라오다 가까운 사나운 짐승을 문다
void Game::PetFollow(int i, float dt)
{
	Pet& p = m_Pets[i];

	// 천천히 낫는다 (싸우지 않을 때)
	if (p.target < 0)
	{
		p.regen += dt * 0.5f;
		while (p.regen >= 1.f && p.hp < p.maxHp)
		{
			p.regen -= 1.f;
			++p.hp;
		}
		if (p.hp >= p.maxHp) p.regen = 0.f;
	}

	float dp = Dist(p.x, p.y, m_PX, m_PY);

	// 너무 멀어졌거나 감옥에 갔다 오면 곁으로 데려온다 (심부름 중이면 더 멀리까지 둔다)
	if (dp > (p.task ? 40.f : 14.f))
	{
		p.task = 0;
		p.pose = 0;
		p.carryN = 0;
		p.x = m_PX - m_FaceX * 1.2f;
		p.y = m_PY - m_FaceY * 1.2f;
		p.target = -1;
		m_PetAnim[i] = AnimState();
		return;
	}

	// 물 대상 — 플레이어가 찌르는 짐승 먼저, 없으면 플레이어 둘레의 사나운 짐승
	if (PET_ATK[p.kind] > 0)
	{
		bool keep = false;

		if (p.target >= 0 && p.target < m_Beasts.Count())
		{
			const Beast& t = m_Beasts.At(p.target);
			keep = t.alive && Dist(t.x, t.y, m_PX, m_PY) < 8.f;
		}

		if (!keep)
		{
			p.target = -1;

			// 여우는 심부름꾼 — 플레이어가 찌르고 있는 짐승만 거든다. 스스로 싸움을 찾지 않는다
			bool fox = (p.kind == BK_FOX);

			if (m_AimTarget >= 0 && m_AimTarget < m_Beasts.Count() && m_Beasts.At(m_AimTarget).alive &&
				(!fox || m_ThrustT > 0.f))
				p.target = m_AimTarget;
			else if (!fox)
			{
				float bd = 6.f;
				for (int k = 0; k < m_Beasts.Count(); ++k)
				{
					const Beast& b = m_Beasts.At(k);
					if (!b.alive || !b.hostile) continue;

					float d = Dist(b.x, b.y, m_PX, m_PY);
					if (d < bd)
					{
						bd = d;
						p.target = k;
					}
				}
			}
		}
	}

	// 일 — 열매 물어 오기·씨앗 찾기·냄새 맡기 (GamePetWork.cpp)
	if (PetWork(i, dt)) return;

	float gx, gy, speed, stop;

	if (p.target >= 0)
	{
		const Beast& t = m_Beasts.At(p.target);
		gx = t.x;
		gy = t.y;
		speed = (p.kind == BK_PANTHER) ? 4.8f : 4.2f;
		stop = 0.8f;
	}
	else
	{
		// 플레이어 뒤 한쪽 옆
		gx = m_PX - m_FaceX * 1.3f + m_FaceY * 0.6f;
		gy = m_PY - m_FaceY * 1.3f - m_FaceX * 0.6f;
		speed = (dp > 4.f) ? 6.5f : 3.2f;
		stop = 0.5f;
	}

	float dx = gx - p.x, dy = gy - p.y, d = sqrtf(dx * dx + dy * dy);
	p.vx = p.vy = 0.f;

	if (d > stop)
	{
		float k = (d - stop < 0.6f) ? (d - stop) / 0.6f : 1.f;
		p.vx = dx / d * speed * (0.3f + 0.7f * k);
		p.vy = dy / d * speed * (0.3f + 0.7f * k);

		float nx = p.x + p.vx * dt, ny = p.y + p.vy * dt;
		if (!MapBlocked((int)floorf(nx + 0.5f), (int)floorf(p.y + 0.5f))) p.x = nx;
		if (!MapBlocked((int)floorf(p.x + 0.5f), (int)floorf(ny + 0.5f))) p.y = ny;
	}

	if (p.target < 0 || d > 1.05f || p.atkCd > 0.f) return;

	// 문다
	Beast* b = m_Beasts.Mutable(p.target);
	int dmg = p.atk + (rand() % 3) - 1;
	if (dmg < 1) dmg = 1;

	// 표범 — 새 상대는 덮쳐서 두 배로
	if (p.kind == BK_PANTHER && p.target != p.lastTarget)
	{
		dmg *= 2;
		p.pose = 4;
		p.poseT = 0.7f;
	}
	p.lastTarget = p.target;

	float fx = dx / (d + 0.001f), fy = dy / (d + 0.001f);
	HitBeast(p.target, dmg, fx, fy);

	p.atkCd = 1.1f;
	m_PetAnim[i].attack = 0.6f;

	char buf[160];

	if (!b->alive)
	{
		p.target = -1;

		// 네 마리마다 한 단계 자란다
		if (++p.xp % 4 == 0)
		{
			++p.level;
			p.maxHp += PET_HP[p.kind] / 10;
			p.atk += 1;
			p.hp = p.maxHp;

			sprintf_s(buf, "%s%s 자랐다 — 레벨 %d", p.name, IGa(p.name), p.level);
			Toast(buf);
		}
		return;
	}

	// 짐승이 되받아친다
	if (b->hostile && Rnd01() < 0.5f)
	{
		int hit = BEAST_BITE[b->kind] + rand() % 3;
		p.hp -= hit;
		p.hurt = 0.18f;

		sprintf_s(buf, "%d", hit);
		AddText(p.x, p.y, buf, 1.5f, 0.6f, 0.5f);
	}

	if (p.hp <= 0)
	{
		p.hp = 0;
		int home = NearestRanch(p.x, p.y);
		sprintf_s(buf, "%s%s 지쳐 쓰러졌다 — %s 사육장으로 돌아갔다.", p.name, IGa(p.name),
				  home >= 0 ? World_Village(home).name : "가까운");
		Toast(buf);
		if (home >= 0) PetSendHome(i, home);
	}
}

/* ---------- 짐승지기 ---------- */

// 짐승지기 곁이면 그 마을 번호
int Game::KeeperNear(float range) const
{
	if (m_Mode != MODE_TUTORIAL) return -1;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		const World::Ranch& r = m_World.RanchOf(v);
		if (r.ok && Dist((float)r.kx, (float)r.ky, m_PX, m_PY) < range) return v;
	}

	return -1;
}

bool Game::KeeperTalk()
{
	int v = KeeperNear(2.2f);
	if (v < 0) return false;

	PetRestock();
	m_KeeperOpen = v;
	m_KeeperSel = 0;
	m_VX = m_VY = 0.f;
	return true;
}

// 줄 — 앞의 PET_STOCK 줄은 파는 짐승, 그 뒤는 내 짐승
int Game::KeeperRows() const
{
	return PET_STOCK + m_PetN;
}

void Game::KeeperKey(unsigned char key)
{
	int v = m_KeeperOpen;
	if (v < 0) return;

	int rows = KeeperRows();
	char buf[200];

	if (key == 'q' || key == 9)
	{
		m_KeeperOpen = -1;
		return;
	}

	if (key == 'w' && m_KeeperSel > 0) --m_KeeperSel;
	if (key == 's' && m_KeeperSel + 1 < rows) ++m_KeeperSel;

	int sel = m_KeeperSel;

	// 사기
	if (key == 'e' && sel < PET_STOCK)
	{
		PetStock& s = m_Stock[v][sel];

		if (s.sold)
		{
			Toast("이미 팔린 짐승이다.");
			return;
		}

		int price = PetValue(s.kind, s.level) * 9 / 5;

		if (m_Stats.coins < price)
		{
			sprintf_s(buf, "동전이 모자라다. (%d 필요)", price);
			Toast(buf);
			return;
		}

		if (m_PetN >= PET_MAX)
		{
			Toast("더 키울 자리가 없다.");
			return;
		}

		m_Stats.coins -= price;
		s.sold = true;

		const World::Ranch& r = m_World.RanchOf(v);
		int i = PetAdd(s.kind, s.level, (m_ActivePet < 0) ? -1 : v, (float)r.gx, (float)r.gy);
		if (i < 0) return;

		sprintf_s(buf, "%s%s 샀다. (동전 -%d) %s", m_Pets[i].name, EulP(m_Pets[i].name), price,
				  m_Pets[i].home < 0 ? "곁을 따라온다." : "사육장에 들였다.");
		Toast(buf);
		return;
	}

	int i = sel - PET_STOCK;
	if (i < 0 || i >= m_PetN) return;

	Pet& p = m_Pets[i];

	// 데려가기 / 맡기기
	if (key == 'e')
	{
		if (p.home < 0)
		{
			PetSendHome(i, v);
			sprintf_s(buf, "%s%s 이 사육장에 맡겼다.", p.name, EulP(p.name));
			Toast(buf);
			return;
		}

		if (p.home != v)
		{
			sprintf_s(buf, "%s%s %s 사육장에 있다.", p.name, IGa(p.name), World_Village(p.home).name);
			Toast(buf);
			return;
		}

		// 데리고 다니던 펫은 이 사육장에 남긴다
		if (m_ActivePet >= 0) PetSendHome(m_ActivePet, v);

		const World::Ranch& r = m_World.RanchOf(v);
		p.home = -1;
		p.x = (float)r.gx;
		p.y = (float)r.gy;
		p.target = -1;
		m_PetAnim[i] = AnimState();
		m_ActivePet = i;

		sprintf_s(buf, "%s%s 데리고 간다.", p.name, EulP(p.name));
		Toast(buf);
		return;
	}

	// 팔기
	if (key == 'x')
	{
		if (p.home >= 0 && p.home != v)
		{
			sprintf_s(buf, "%s%s %s 사육장에 있다. 거기서 팔자.", p.name, IGa(p.name), World_Village(p.home).name);
			Toast(buf);
			return;
		}

		int price = PetValue(p.kind, p.level);
		m_Stats.coins += price;

		sprintf_s(buf, "%s%s 팔았다. (동전 +%d)", p.name, EulP(p.name), price);
		Toast(buf);
		PetRemove(i);

		if (m_KeeperSel >= KeeperRows()) m_KeeperSel = KeeperRows() - 1;
	}
}

/* ---------- 주민의 펫 ---------- */

// 주인 뒤 한쪽 옆을 따라온다. 화면 밖에 있다 들어오면 바로 곁에 둔다
void Game::DrawNpcPet(int i)
{
	const Agent& a = m_Sim.At(i);

	if (a.pet < 0 || a.pet >= BK_COUNT)
	{
		m_NpcPetOn[i] = false;
		return;
	}

	float gx = a.x - a.dirX * 0.9f + a.dirY * 0.45f;
	float gy = a.y - a.dirY * 0.9f - a.dirX * 0.45f;
	float& px = m_NpcPetX[i];
	float& py = m_NpcPetY[i];

	if (!m_NpcPetOn[i] || Dist(px, py, gx, gy) > 5.f)
	{
		px = gx;
		py = gy;
		m_NpcPetOn[i] = true;
		m_NpcPetAnim[i] = AnimState();
	}

	float dx = gx - px, dy = gy - py, d = sqrtf(dx * dx + dy * dy);
	float vx = 0.f, vy = 0.f;

	if (d > 0.3f)
	{
		float sp = (d > 2.f) ? 6.f : 3.f;
		float step = sp * m_FrameDt;
		if (step > d) step = d;
		vx = dx / d * sp;
		vy = dy / d * sp;
		px += dx / d * step;
		py += dy / d * step;
	}
	else
	{
		// 서 있을 때는 주인과 같은 쪽을 본다
		vx = a.dirX * 0.06f;
		vy = a.dirY * 0.06f;
	}

	// 주인이 싸우면 같이 문다
	if (a.fxT > 0.15f && m_NpcPetAnim[i].attack <= 0.f) m_NpcPetAnim[i].attack = 0.6f;

	DrawCreature3D(a.pet, px, py, vx, vy, m_NpcPetAnim[i], 0.f);
}

/* ---------- 그리기 ---------- */

// 짐승 모양 3D — 펫과 사육장 짐승. 숲의 짐승과 같은 종 모델을 쓴다
bool Game::DrawCreature3D(int kind, float x, float y, float vx, float vy, AnimState& an, float hurt, int extraPart)
{
	int k = (kind >= 0 && kind < BK_COUNT) ? kind : 0;
	int set = m_BeastSet[k];
	const Renderer::SkinSpecies* sp = m_R->Species(set, m_BeastSpecies[k]);
	if (!sp) return false;

	int fam = (k == BK_DEER) ? 1 : (k == BK_PANTHER ? 2 : 0);
	if ((fabsf(vx) + fabsf(vy)) > 0.05f) an.yaw = atan2f(-vx, vy);

	Renderer::SkinDraw d;
	float scale = 1.3f * sp->scale;
	PlaySkin(set, m_BClip[fam], scale, an, x, y, &d);

	d.partN = sp->partN;
	for (int p = 0; p < sp->partN; ++p) d.parts[p] = sp->parts[p];
	if (extraPart >= 0 && d.partN < 16) d.parts[d.partN++] = extraPart;
	for (int t = 0; t < 10; ++t)
		for (int c = 0; c < 4; ++c) d.tint[t][c] = sp->tint[t][c];

	d.yaw = an.yaw;
	d.scale = scale;
	d.width = 1.f;

	if (hurt > 0.f)
	{
		d.addR += 0.5f;
		d.addG += 0.45f;
		d.addB += 0.4f;
	}

	m_R->DrawSkinned(d);
	return true;
}

// 펫·사육장·짐승지기·밧줄 — 데칼 단계에서 부른다 (3D 는 깊이로 앞뒤가 정해진다)
void Game::DrawPets()
{
	if (m_Mode != MODE_TUTORIAL) return;

	DrawManure();

	char buf[64];
	float d0 = m_R->Depth();

	for (int i = 0; i < m_PetN; ++i)
	{
		Pet& p = m_Pets[i];

		float sx, sy;
		ToScreen(p.x, p.y, &sx, &sy);
		if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

		// 사육장 짐승은 걷는 방향, 데리고 다니는 펫은 실제 속도
		float vx = (p.home >= 0) ? (p.tx - p.x) : p.vx;
		float vy = (p.home >= 0) ? (p.ty - p.y) : p.vy;

		// 일하는 자세, 짐을 진 사슴
		m_PetAnim[i].force = PetPoseClip(p);
		int extra = (p.kind == BK_DEER && p.home < 0) ? m_PackPart : -1;

		if (!DrawCreature3D(p.kind, p.x, p.y, vx, vy, m_PetAnim[i], p.hurt, extra))
			m_R->Ellipse(sx, sy + 8.f, 9.f, 6.f, 10, 0.4f, 0.32f, 0.22f, 1.f);

		// 물고 오는 열매 — 입 언저리
		if (p.carryN > 0)
		{
			float vl = sqrtf(p.vx * p.vx + p.vy * p.vy) + 0.001f;
			float ux = p.vx / vl, uy = p.vy / vl;
			int id = (m_ItemModel[p.carryKind] >= 0) ? m_ItemModel[p.carryKind] : m_AppleModel;
			float top = m_R->ModelTop(id);
			float mul, addR, addG, addB;
			MeshTint(p.x, p.y, sx, sy, &mul, &addR, &addG, &addB);
			m_R->DrawModel(id, p.x + ux * 0.32f, p.y + uy * 0.32f, 0.42f, 0.f, (top > 0.001f) ? 0.14f / top : 1.f, mul,
						   addR, addG, addB);
		}

		if (p.home < 0)
		{
			// 데리고 다니는 펫 — 이름과 체력
			m_R->SetBillboardAt(p.x, p.y);
			float w = m_F.Measure(p.name);
			m_F.DrawShadowed(sx - w * 0.5f, sy + 40.f, p.name, 0.70f, 1.20f, 0.80f, 0.9f);

			float k = p.maxHp > 0 ? (float)p.hp / p.maxHp : 0.f;
			m_R->Rect(sx, sy + 34.f, 30.f, 4.f, 0.03f, 0.04f, 0.04f, 0.8f);
			m_R->Rect(sx - 15.f + k * 15.f, sy + 34.f, 30.f * k, 3.f, 0.30f, 0.80f, 0.40f, 1.f);
		}
	}

	// 짐승지기
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		const World::Ranch& r = m_World.RanchOf(v);
		if (!r.ok) continue;

		float kx = (float)r.kx, ky = (float)r.ky;
		float sx, sy;
		ToScreen(kx, ky, &sx, &sy);
		if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

		// 가까이 오면 플레이어를, 아니면 마을 쪽을 본다
		float dx = m_PX - kx, dy = m_PY - ky;
		if (dx * dx + dy * dy > 36.f)
		{
			dx = kx - r.gx;
			dy = ky - r.gy;
		}

		m_R->SetBillboardAt(kx, ky);
		m_R->SoftShadow(sx + 5.f, sy - 1.f, 8.5f, 4.2f, 1.f - FogT(kx, ky));
		DrawHuman3D(m_KeeperLook[v], m_KeeperAnim[v], kx, ky, dx, dy);

		if (dx * dx + dy * dy < 49.f)
		{
			sprintf_s(buf, "짐승지기");
			float w = m_F.Measure(buf);
			m_F.DrawShadowed(sx - w * 0.5f, sy + 58.f, buf, 0.86f, 0.80f, 0.60f, 0.85f);
		}
	}

	// 밧줄 — 손에서 짐승까지 날아가 고리를 씌운다
	if (m_RopeT > 0.f && m_RopeTarget >= 0)
	{
		const Beast& b = m_Beasts.At(m_RopeTarget);
		float px, py, bx, by;
		ToScreen(m_PX, m_PY, &px, &py);
		ToScreen(b.x, b.y, &bx, &by);

		float k = 1.f - m_RopeT / ROPE_T;
		float hx = px, hy = py + 22.f;
		float ex = hx + (bx - hx) * k, ey = hy + (by + 12.f - hy) * k + sinf(k * 3.14159f) * 18.f;

		m_R->SetBillboardAt(m_PX, m_PY);
		float lx = hx, ly = hy;
		for (int s = 1; s <= 8; ++s)
		{
			float t = s / 8.f;
			float x = hx + (ex - hx) * t, y = hy + (ey - hy) * t - sinf(t * 3.14159f) * 4.f;
			float ddx = x - lx, ddy = y - ly, l = sqrtf(ddx * ddx + ddy * ddy) + 0.001f;
			float nx = -ddy / l, ny = ddx / l;
			m_R->Quad(lx + nx, ly + ny, x + nx, y + ny, x - nx, y - ny, lx - nx, ly - ny, 0.46f, 0.36f, 0.20f, 1.f);
			lx = x;
			ly = y;
		}
		m_R->Ellipse(ex, ey, 6.f, 3.f, 12, 0.46f, 0.36f, 0.20f, 0.9f);
	}

	m_R->SetDepth(d0);
}

// 머리 위 안내와 펫 체력, 짐승지기 창 — HUD
void Game::DrawPetHud()
{
	if (m_Mode != MODE_TUTORIAL) return;

	char buf[200];
	float hw = m_W * 0.5f, hh = m_H * 0.5f;

	// 붙잡을 수 있는 짐승
	if (m_CaptureHint >= 0 && m_KeeperOpen < 0)
	{
		const Beast& b = m_Beasts.At(m_CaptureHint);
		float sx, sy;
		ToScreen(b.x, b.y, &sx, &sy);
		sx *= m_Zoom;
		sy *= m_Zoom;

		char s[64];
		int pct = (int)(CaptureChance(b) * 100.f + 0.5f);
		if (m_RopeCd > 0.f)
			sprintf_s(s, "버둥거린다…");
		else
			sprintf_s(s, "[Q] 밧줄 %d%%", pct);

		// 잘 잡힐수록 밝고 깜박인다
		float k = pct / 100.f;
		float p = 0.75f + 0.25f * sinf(m_Time * (2.f + k * 8.f));
		m_F.DrawShadowed(sx - m_F.Measure(s) * 0.5f, sy + 42.f * m_Zoom, s, (0.5f + 0.4f * k) * p, (0.7f + 0.8f * k) * p,
						 (0.6f + 0.3f * k) * p, 0.55f + 0.45f * k);
	}

	// 짐승지기 곁
	if (m_KeeperOpen < 0 && m_State == GS_PLAY && KeeperNear(2.2f) >= 0)
	{
		float sx, sy;
		ToScreen(m_PX, m_PY, &sx, &sy);
		const char* s = "[E] 짐승지기";
		m_F.DrawShadowed(sx * m_Zoom - m_F.Measure(s) * 0.5f, sy * m_Zoom + 62.f * m_Zoom, s, 0.86f, 0.80f, 0.60f, 0.9f);
	}

	// 데리고 다니는 펫 — 체력 막대 (플레이어 체력 위)
	if (m_ActivePet >= 0)
	{
		const Pet& p = m_Pets[m_ActivePet];
		float k = p.maxHp > 0 ? (float)p.hp / p.maxHp : 0.f;
		const float bw = 160.f;

		sprintf_s(buf, "%s  Lv %d · %s", p.name, p.level, PetSkill(p.kind));
		m_F.DrawShadowed(-hw + 24.f, -hh + 116.f, buf, 0.70f, 1.0f, 0.74f);
		m_R->Rect(-hw + 24.f + bw * 0.5f, -hh + 100.f, bw + 4.f, 10.f, 0.02f, 0.03f, 0.03f, 0.80f);
		m_R->Rect(-hw + 24.f + bw * k * 0.5f, -hh + 100.f, bw * k, 7.f, 0.26f, 0.70f, 0.36f, 0.98f);
	}

	if (m_KeeperOpen >= 0) DrawKeeperPanel();
}

void Game::DrawKeeperPanel()
{
	int v = m_KeeperOpen;
	char buf[200];
	float x0 = -320.f, top = 220.f;

	m_R->Rect(0.f, 0.f, 700.f, 500.f, 0.024f, 0.032f, 0.036f, 0.96f);
	m_R->Rect(0.f, top - 26.f, 700.f, 2.f, 0.70f, 0.56f, 0.26f, 1.f);

	sprintf_s(buf, "%s 짐승지기 — 사육장", World_Village(v).name);
	m_FB.DrawShadowed(x0, top, buf, 1.0f, 0.86f, 0.56f);

	sprintf_s(buf, "동전 %d", m_Stats.coins);
	m_F.DrawShadowed(220.f, top + 4.f, buf, 1.2f, 1.05f, 0.5f);

	float y = top - 56.f;
	m_F.DrawShadowed(x0, y, "파는 짐승", 0.62f, 0.66f, 0.62f);
	y -= 26.f;

	for (int i = 0; i < PET_STOCK; ++i, y -= 24.f)
	{
		const PetStock& s = m_Stock[v][i];
		bool on = (m_KeeperSel == i);
		if (on) m_R->Rect(0.f, y - 8.f, 660.f, 24.f, 0.20f, 0.16f, 0.08f, 0.9f);	// 글자 줄과 같은 높이에

		if (s.sold)
			sprintf_s(buf, "  (팔림)");
		else
			sprintf_s(buf, "  %s   Lv %d   체력 %d   공격 %d          %d 동전", BeastName(s.kind), s.level,
					  PET_HP[s.kind] + (s.level - 1) * PET_HP[s.kind] / 10,
					  PET_ATK[s.kind] + (PET_ATK[s.kind] > 0 ? s.level - 1 : 0), PetValue(s.kind, s.level) * 9 / 5);

		float c = s.sold ? 0.4f : (on ? 1.2f : 0.82f);
		m_F.DrawShadowed(x0, y, buf, c, c * 0.95f, c * 0.85f);
	}

	y -= 14.f;
	sprintf_s(buf, "내 짐승  %d / %d", m_PetN, PET_MAX);
	m_F.DrawShadowed(x0, y, buf, 0.62f, 0.66f, 0.62f);
	y -= 26.f;

	if (m_PetN == 0) m_F.DrawShadowed(x0, y, "  아직 없다. 지친 짐승에게 Q 로 밧줄을 던져 보자.", 0.46f, 0.48f, 0.46f);

	for (int i = 0; i < m_PetN && y > -200.f; ++i, y -= 24.f)
	{
		const Pet& p = m_Pets[i];
		bool on = (m_KeeperSel == PET_STOCK + i);
		if (on) m_R->Rect(0.f, y - 8.f, 660.f, 24.f, 0.20f, 0.16f, 0.08f, 0.9f);	// 글자 줄과 같은 높이에

		const char* where = (p.home < 0) ? "데리고 다님" : (p.home == v ? "이 사육장" : World_Village(p.home).name);
		sprintf_s(buf, "  %s   Lv %d   체력 %d/%d   공격 %d   [%s]   값 %d", p.name, p.level, p.hp, p.maxHp, p.atk, where,
				  PetValue(p.kind, p.level));

		float c = (p.home >= 0 && p.home != v) ? 0.5f : (on ? 1.2f : 0.82f);
		m_F.DrawShadowed(x0, y, buf, c, c * 0.98f, c * 0.9f);
	}

	m_F.DrawShadowed(x0, -228.f, "W/S 고르기    E 사기 · 데려가기 · 맡기기    X 팔기    Q 닫기", 0.56f, 0.60f, 0.56f);
}
