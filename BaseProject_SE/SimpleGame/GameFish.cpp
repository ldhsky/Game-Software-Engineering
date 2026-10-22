#include "stdafx.h"
#include "Game.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// 낚시 — 동물의 숲처럼 물속 그림자가 찌로 다가와 툭툭 건드리다 덥석 문다.
// 덥석 문 순간 R 로 챔질. 힘센 물고기는 릴을 감아 끌어낸다 (R 누르기 = 감기, 놓기 = 줄 풀어 주기).
// 낚은 물고기는 수첩(L)에 기록되고, 가방에서 먹거나 팔거나 주민에게 선물한다.

static const FishKind KINDS[FISH_KIND_COUNT] = {
	{ "붕어", FH_POND | FH_LAKE | FH_MARSH, FT_DAY | FT_NIGHT, 30.f, 12.f, 30.f, 2, 8, 6, 0.15f,
	  "어디서나 잘 무는 물고기. 낚시는 붕어로 시작한다." },
	{ "피라미", FH_POND | FH_LAKE, FT_DAY, 26.f, 6.f, 14.f, 1, 4, 3, 0.f, "얕은 물에서 떼 지어 다닌다." },
	{ "잉어", FH_POND | FH_LAKE, FT_DAY | FT_NIGHT, 16.f, 30.f, 80.f, 4, 30, 14, 0.45f,
	  "힘이 세다. 줄을 풀어 주며 지치게 해야 한다." },
	{ "메기", FH_LAKE | FH_MARSH, FT_NIGHT, 10.f, 40.f, 110.f, 4, 45, 18, 0.55f, "밤에만 바닥에서 올라온다." },
	{ "송어", FH_LAKE, FT_DAY, 10.f, 25.f, 60.f, 3, 35, 12, 0.4f, "차고 맑은 호수를 좋아한다." },
	{ "가물치", FH_MARSH, FT_DAY | FT_NIGHT, 9.f, 40.f, 90.f, 4, 50, 16, 0.6f, "늪의 왕. 사납게 날뛴다." },
	{ "미꾸라지", FH_MARSH, FT_DAY | FT_NIGHT, 22.f, 8.f, 18.f, 1, 6, 4, 0.f, "진흙 속에서 꼬물거린다." },
	{ "동자개", FH_LAKE | FH_MARSH, FT_NIGHT, 14.f, 12.f, 30.f, 2, 14, 7, 0.2f, "잡으면 빠각빠각 운다." },
	{ "뱀장어", FH_LAKE | FH_MARSH, FT_NIGHT, 7.f, 40.f, 100.f, 3, 70, 20, 0.6f, "미끄러워 놓치기 쉽다." },
	{ "쏘가리", FH_LAKE, FT_DAY, 5.f, 20.f, 50.f, 3, 90, 15, 0.65f, "바위 틈에 숨는 얼룩무늬 물고기." },
	{ "금붕어", FH_POND, FT_DAY, 6.f, 5.f, 12.f, 1, 40, 3, 0.f, "누군가 마을 연못에 풀어 놓았다." },
	{ "철갑상어", FH_LAKE, FT_NIGHT, 1.2f, 100.f, 220.f, 5, 260, 40, 0.85f, "깊은 호수의 거인. 보기 드물다." },
	{ "황금잉어", FH_POND, FT_DAY | FT_NIGHT, 0.8f, 50.f, 90.f, 4, 400, 30, 0.8f,
	  "비늘이 금처럼 빛난다. 행운을 부른다는 말이 있다." },
	{ "장부어", FH_LAKE | FH_MARSH, FT_NIGHT, 0.4f, 60.f, 120.f, 5, 600, 50, 0.95f,
	  "비늘마다 숫자가 새겨져 있다. 무엇을 셈하는 걸까." },
};

const FishKind& FishKindAt(int i)
{
	return KINDS[(i >= 0 && i < FISH_KIND_COUNT) ? i : 0];
}

static float Rnd01()
{
	return rand() / (float)RAND_MAX;
}

static float Clamp01(float v)
{
	return v < 0.f ? 0.f : (v > 1.f ? 1.f : v);
}

static float Dist(float ax, float ay, float bx, float by)
{
	return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

// 목적격 조사 — 받침이 있으면 '을'
static const char* Eul(const char* word)
{
	size_t n = strlen(word);
	if (n < 3) return "을(를)";

	const unsigned char* p = (const unsigned char*)word + n - 3;
	int cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
	if (cp < 0xAC00 || cp > 0xD7A3) return "을(를)";

	return ((cp - 0xAC00) % 28) ? "을" : "를";
}

static const char* HabitatName(int h)
{
	if (h == FH_POND) return "마을 연못";
	if (h == FH_MARSH) return "늪";
	return "호수";
}

// 화면의 굵은 선 하나
static void Seg(Renderer* r, float x0, float y0, float x1, float y1, float w, float cr, float cg, float cb,
				float ca)
{
	float dx = x1 - x0, dy = y1 - y0;
	float len = sqrtf(dx * dx + dy * dy);
	if (len < 0.01f) return;

	float nx = -dy / len * w * 0.5f, ny = dx / len * w * 0.5f;
	r->Quad(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, cr, cg, cb, ca);
}

/* ---------- 물 ---------- */

bool Game::FishWater(float x, float y)
{
	return MapG((int)floorf(x + 0.5f), (int)floorf(y + 0.5f)) == G_WATER;
}

// 둘레 3x3 이 모두 물 — 그림자가 땅 위로 삐져나오지 않는다
bool Game::FishDeepWater(float x, float y)
{
	int tx = (int)floorf(x + 0.5f), ty = (int)floorf(y + 0.5f);

	for (int dy = -1; dy <= 1; ++dy)
		for (int dx = -1; dx <= 1; ++dx)
			if (MapG(tx + dx, ty + dy) != G_WATER) return false;

	return true;
}

int Game::FishHabitatAt(float x, float y)
{
	if (m_Mode != MODE_TUTORIAL) return FH_LAKE;

	int tx = (int)floorf(x + 0.5f), ty = (int)floorf(y + 0.5f);

	for (int dy = -3; dy <= 3; ++dy)
		for (int dx = -3; dx <= 3; ++dx)
			if (MapG(tx + dx, ty + dy) == G_MARSH) return FH_MARSH;

	if (World_VillageAt(x, y) >= 0) return FH_POND;

	return FH_LAKE;
}

int Game::FishTimeBit() const
{
	// 유적 안은 늘 어둡다
	if (m_Mode != MODE_TUTORIAL) return FT_NIGHT;

	int h = m_Sim.Clock().Hour();
	return (h < 6 || h >= 19) ? FT_NIGHT : FT_DAY;
}

// 이 물, 이 시각에 나오는 물고기 중 하나
int Game::FishRoll(int habitat)
{
	int tb = FishTimeBit();
	float sum = 0.f;

	for (int k = 0; k < FISH_KIND_COUNT; ++k)
		if ((KINDS[k].habitat & habitat) && (KINDS[k].time & tb)) sum += KINDS[k].weight;

	if (sum <= 0.f) return 0;

	float r = Rnd01() * sum;

	for (int k = 0; k < FISH_KIND_COUNT; ++k)
	{
		if (!(KINDS[k].habitat & habitat) || !(KINDS[k].time & tb)) continue;

		r -= KINDS[k].weight;
		if (r <= 0.f) return k;
	}

	return 0;
}

/* ---------- 그림자 ---------- */

bool Game::FishSpawnShadow(float cx, float cy, float rMin, float rMax)
{
	int slot = -1;
	for (int i = 0; i < FISH_SHADOW_MAX && slot < 0; ++i)
		if (!m_FishSh[i].alive) slot = i;

	if (slot < 0) return false;

	for (int tries = 0; tries < 12; ++tries)
	{
		float a = Rnd01() * 6.2831853f;
		float r = rMin + Rnd01() * (rMax - rMin);
		float x = cx + cosf(a) * r, y = cy + sinf(a) * r;
		if (!FishDeepWater(x, y)) continue;

		FishShadow& s = m_FishSh[slot];
		memset(&s, 0, sizeof(s));
		s.alive = true;
		s.kind = FishRoll(FishHabitatAt(x, y));
		s.x = s.tx = x;
		s.y = s.ty = y;
		s.timer = Rnd01() * 2.f;
		return true;
	}

	return false;
}

void Game::FishShadows(float dt)
{
	for (int i = 0; i < FISH_SHADOW_MAX; ++i)
	{
		FishShadow& s = m_FishSh[i];
		if (!s.alive) continue;

		if (Dist(s.x, s.y, m_PX, m_PY) > 18.f)
		{
			s.alive = false;
			continue;
		}

		float speed = 0.45f;

		if (s.flee)
		{
			// 놀라서 찌 반대쪽으로 달아나며 흐려진다
			s.fade -= dt * 1.4f;
			if (s.fade <= 0.f)
			{
				s.alive = false;
				continue;
			}

			float dx = s.x - m_BobX, dy = s.y - m_BobY, d = sqrtf(dx * dx + dy * dy) + 0.001f;
			s.tx = s.x + dx / d * 2.f;
			s.ty = s.y + dy / d * 2.f;
			speed = 2.2f;
		}
		else
		{
			if (s.fade < 1.f) s.fade += dt * 0.7f;

			if (s.hooked)
				speed = 0.75f;
			else
			{
				// 느긋하게 이리저리
				s.timer -= dt;
				if (s.timer <= 0.f)
				{
					s.timer = 2.f + Rnd01() * 3.f;
					float a = Rnd01() * 6.2831853f, r = 0.8f + Rnd01() * 1.8f;
					float x = s.x + cosf(a) * r, y = s.y + sinf(a) * r;

					if (FishDeepWater(x, y))
					{
						s.tx = x;
						s.ty = y;
					}
				}
			}
		}

		float dx = s.tx - s.x, dy = s.ty - s.y, d = sqrtf(dx * dx + dy * dy);
		float wx = 0.f, wy = 0.f;
		if (d > 0.05f)
		{
			// 가까워지면 천천히 — 찌 앞에서 멈춰 선다
			float k = d < 0.6f ? d / 0.6f : 1.f;
			wx = dx / d * speed * k;
			wy = dy / d * speed * k;
		}

		s.vx += (wx - s.vx) * Clamp01(dt * 2.5f);
		s.vy += (wy - s.vy) * Clamp01(dt * 2.5f);

		float nx = s.x + s.vx * dt, ny = s.y + s.vy * dt;

		// 찌로 오는 물고기는 물가 칸도 지나간다
		if (FishWater(nx, ny) || s.flee)
		{
			s.x = nx;
			s.y = ny;
		}
		else
		{
			s.vx = s.vy = 0.f;
			s.timer = 0.f;
		}
	}

	// 플레이어 둘레 물에 그림자를 채운다
	m_FishSpawnT -= dt;
	if (m_FishSpawnT > 0.f) return;
	m_FishSpawnT = 1.2f;

	int n = 0;
	for (int i = 0; i < FISH_SHADOW_MAX; ++i)
		if (m_FishSh[i].alive && !m_FishSh[i].flee) ++n;

	if (n < 6) FishSpawnShadow(m_PX, m_PY, 4.f, 13.f);
}

// 찌 둘레의 그림자 하나가 관심을 보인다. 없으면 가끔 새로 다가온다
void Game::FishAttract()
{
	int best = -1;
	float bd = 5.f;

	for (int i = 0; i < FISH_SHADOW_MAX; ++i)
	{
		const FishShadow& s = m_FishSh[i];
		if (!s.alive || s.flee || s.hooked) continue;

		float d = Dist(s.x, s.y, m_BobX, m_BobY);
		if (d < bd)
		{
			bd = d;
			best = i;
		}
	}

	if (best < 0)
	{
		if (Rnd01() < 0.45f) FishSpawnShadow(m_BobX, m_BobY, 2.5f, 4.5f);
		return;
	}

	// 바로 오지 않을 때도 있다
	if (Rnd01() < 0.35f) return;

	m_FishSh[best].hooked = true;
	m_FishOn = best;
	m_NibbleLeft = -1;
	m_NextNibble = 0.f;
}

/* ---------- 던지기와 상태 ---------- */

void Game::FishCast()
{
	// 바라보는 쪽을 먼저, 없으면 여덟 방향 중 가장 가까운 물
	float dirs[9][2];
	float fl = sqrtf(m_FaceX * m_FaceX + m_FaceY * m_FaceY) + 0.0001f;
	dirs[0][0] = m_FaceX / fl;
	dirs[0][1] = m_FaceY / fl;

	for (int i = 0; i < 8; ++i)
	{
		float a = i * 0.785398f;
		dirs[i + 1][0] = cosf(a);
		dirs[i + 1][1] = sinf(a);
	}

	float best = 1e9f, tx = 0.f, ty = 0.f, fx = 0.f, fy = 0.f;

	for (int i = 0; i < 9; ++i)
	{
		for (float d = 1.2f; d <= 5.f; d += 0.25f)
		{
			float x = m_PX + dirs[i][0] * d, y = m_PY + dirs[i][1] * d;
			if (!FishWater(x, y)) continue;

			// 물가에서 한 타일쯤 안쪽에 떨어뜨린다
			float land = d + 1.f;
			if (land > 5.5f) land = 5.5f;
			if (!FishWater(m_PX + dirs[i][0] * land, m_PY + dirs[i][1] * land)) land = d + 0.4f;

			float score = d + (i == 0 ? -1.5f : 0.f);
			if (score < best)
			{
				best = score;
				tx = m_PX + dirs[i][0] * land;
				ty = m_PY + dirs[i][1] * land;
				fx = dirs[i][0];
				fy = dirs[i][1];
			}
			break;
		}
	}

	if (best > 1e8f)
	{
		Toast("던질 물이 보이지 않는다. 물가로 가자.");
		return;
	}

	m_FaceX = fx;
	m_FaceY = fy;
	m_CastFromX = m_PX + fx * 0.6f;
	m_CastFromY = m_PY + fy * 0.6f;
	m_CastToX = tx;
	m_CastToY = ty;
	m_BobX = m_CastFromX;
	m_BobY = m_CastFromY;
	m_FishState = FS_CAST;
	m_FishT = 0.f;
	m_FishOn = -1;
	m_NibbleLeft = -1;
	m_LureT = 0.8f;
	m_FishHp = m_Stats.hp;
	m_PlayerAnim.attack = 0.35f;
}

void Game::FishCancel(const char* why)
{
	if (m_FishOn >= 0 && m_FishOn < FISH_SHADOW_MAX && m_FishSh[m_FishOn].alive)
	{
		m_FishSh[m_FishOn].hooked = false;
		m_FishSh[m_FishOn].flee = true;
	}

	m_FishOn = -1;
	m_FishState = FS_NONE;
	m_FishT = 0.f;

	if (why) Toast(why);
}

void Game::FishKey()
{
	switch (m_FishState)
	{
	case FS_NONE:
		FishCast();
		break;

	case FS_WAIT:
		// 툭툭 건드리는 중에 당기면 놀라서 달아난다
		if (m_FishOn >= 0 && m_NibbleLeft >= 0)
			FishCancel("너무 서둘렀다. 물고기가 달아났다.");
		else
			FishCancel(0);
		break;

	case FS_BITE:
		FishHook();
		break;

	case FS_CAUGHT:
		if (m_FishT > 0.6f) m_FishState = FS_NONE;
		break;

	default:
		break;
	}
}

// 챔질 — 바늘에 걸렸다
void Game::FishHook()
{
	int kind = (m_FishOn >= 0) ? m_FishSh[m_FishOn].kind : 0;
	const FishKind& K = KINDS[kind];

	// 큰 개체일수록 드물다
	m_HookKind = kind;
	m_HookCm = K.minCm + (K.maxCm - K.minCm) * powf(Rnd01(), 1.7f);

	if (m_FishOn >= 0) m_FishSh[m_FishOn].alive = false;
	m_FishOn = -1;
	m_ReelFromX = m_BobX;
	m_ReelFromY = m_BobY;

	SpawnPuff(m_BobX, m_BobY, 1);

	if (K.fight < 0.3f)
	{
		FishLand();
		return;
	}

	m_FishState = FS_REEL;
	m_FishT = 0.f;
	m_ReelP = 0.3f;
	m_ReelTen = 0.2f;
	m_ThrashT = 0.f;
	m_ThrashCd = 0.5f + Rnd01();
}

// 낚았다 — 기록하고 가방에 넣는다
void Game::FishLand()
{
	const FishKind& K = KINDS[m_HookKind];
	FishRecord& rec = m_Dex[m_HookKind];

	m_LandedNew = (rec.count == 0);
	m_LandedBest = (!m_LandedNew && m_HookCm > rec.best);
	++rec.count;
	if (m_HookCm > rec.best) rec.best = m_HookCm;

	m_Landed.kind = m_HookKind;
	m_Landed.cm = m_HookCm;
	m_FishState = FS_CAUGHT;
	m_FishT = 0.f;
	m_BobX = m_PX;
	m_BobY = m_PY;

	char buf[160];

	if (m_BagN < FISH_BAG_MAX)
		m_Bag[m_BagN++] = m_Landed;
	else
		Toast("가방이 가득 차서 놓아 주었다. L 로 수첩을 열어 정리하자.");

	sprintf_s(buf, "%s %.0fcm", K.name, m_HookCm);
	AddText(m_PX, m_PY, buf, 0.6f, 1.3f, 1.5f);

	int xp = 2 + K.price / 12;
	if (StatsGainXp(&m_Stats, xp))
	{
		sprintf_s(buf, "레벨 %d !", m_Stats.level);
		AddText(m_PX, m_PY, buf, 1.6f, 1.5f, 0.6f);
	}

	// 귀한 물고기는 소문이 난다 — 둘레에서 본 사람부터
	if (K.weight <= 2.f && m_Mode == MODE_TUTORIAL)
	{
		sprintf_s(buf, "이름 모를 길손이 %s에서 %.0fcm 짜리 %s%s 낚았다", HabitatName(FishHabitatAt(m_ReelFromX, m_ReelFromY)),
				  m_HookCm, K.name, Eul(K.name));
		m_Sim.PlayerDeed(buf);
		Toast("귀한 물고기다! 소문이 나겠다.");
	}
}

/* ---------- 매 프레임 ---------- */

void Game::FishUpdate(float dt)
{
	FishShadows(dt);

	if (m_NibbleT > 0.f) m_NibbleT -= dt;

	// 던질 물이 가까이 있는가 — 안내 표시
	m_CanFishT -= dt;
	if (m_CanFishT <= 0.f)
	{
		m_CanFishT = 0.3f;
		m_CanFish = false;

		for (int i = 0; i < 8 && !m_CanFish; ++i)
		{
			float a = i * 0.785398f;
			for (float d = 1.2f; d <= 4.5f && !m_CanFish; d += 0.5f)
				if (FishWater(m_PX + cosf(a) * d, m_PY + sinf(a) * d)) m_CanFish = true;
		}
	}

	if (m_FishState == FS_NONE) return;

	if (m_Jailed)
	{
		FishCancel(0);
		return;
	}

	m_FishT += dt;

	// 움직이거나 맞으면 거둔다
	float ix, iy;
	if (m_FishState != FS_CAUGHT && (MoveInput(&ix, &iy) || m_DashT > 0.f))
	{
		FishCancel("낚싯대를 거뒀다.");
		return;
	}

	if (m_Stats.hp < m_FishHp)
	{
		FishCancel("놀라서 낚싯대를 거뒀다.");
		return;
	}

	m_FishHp = m_Stats.hp;

	// 찌를 바라본다
	if (m_FishState != FS_CAUGHT)
	{
		float fx = m_BobX - m_PX, fy = m_BobY - m_PY, fl = sqrtf(fx * fx + fy * fy);
		if (fl > 0.3f)
		{
			m_FaceX = fx / fl;
			m_FaceY = fy / fl;
		}
	}

	switch (m_FishState)
	{
	case FS_CAST:
	{
		float t = Clamp01(m_FishT / 0.45f);
		m_BobX = m_CastFromX + (m_CastToX - m_CastFromX) * t;
		m_BobY = m_CastFromY + (m_CastToY - m_CastFromY) * t;

		if (t >= 1.f)
		{
			m_FishState = FS_WAIT;
			m_FishT = 0.f;
			SpawnPuff(m_BobX, m_BobY, 1);

			// 겁 많은 그림자는 찌가 떨어진 자리 바로 옆에서 흩어진다
			for (int i = 0; i < FISH_SHADOW_MAX; ++i)
			{
				FishShadow& s = m_FishSh[i];
				if (s.alive && Dist(s.x, s.y, m_BobX, m_BobY) < 0.7f) s.flee = true;
			}
		}
		break;
	}

	case FS_WAIT:
	{
		if (m_FishOn < 0 || !m_FishSh[m_FishOn].alive)
		{
			m_FishOn = -1;
			m_LureT -= dt;
			if (m_LureT <= 0.f)
			{
				m_LureT = 1.4f;
				FishAttract();
			}
			break;
		}

		// 찌 바로 앞까지 와서 툭툭 건드린다
		FishShadow& s = m_FishSh[m_FishOn];
		float d = Dist(s.x, s.y, m_BobX, m_BobY);
		float dx = s.x - m_BobX, dy = s.y - m_BobY, dl = d + 0.001f;
		s.tx = m_BobX + dx / dl * 0.25f;
		s.ty = m_BobY + dy / dl * 0.25f;

		if (d > 0.5f) break;

		if (m_NibbleLeft < 0)
		{
			m_NibbleLeft = rand() % 4;
			m_NextNibble = 0.6f + Rnd01() * 1.2f;
		}

		m_NextNibble -= dt;
		if (m_NextNibble > 0.f) break;

		if (m_NibbleLeft > 0)
		{
			--m_NibbleLeft;
			m_NibbleT = 0.22f;
			m_NextNibble = 0.7f + Rnd01() * 1.5f;
			SpawnPuff(m_BobX, m_BobY, 1);
		}
		else
		{
			// 덥석 — 힘센 물고기일수록 짧다
			m_FishState = FS_BITE;
			m_FishT = 0.f;
			float w = 0.62f - KINDS[s.kind].fight * 0.25f;
			m_BiteWin = w < 0.34f ? 0.34f : w;
			SpawnPuff(m_BobX, m_BobY, 1);
			SpawnPuff(m_BobX, m_BobY, 1);
		}
		break;
	}

	case FS_BITE:
		if (m_FishT > m_BiteWin) FishCancel("놓쳤다… 조금 늦었다.");
		break;

	case FS_REEL:
	{
		const FishKind& K = KINDS[m_HookKind];
		float size = Clamp01((m_HookCm - K.minCm) / (K.maxCm - K.minCm + 0.001f));
		float pull = 0.25f + K.fight * 0.55f + size * 0.15f;

		// 물고기가 때때로 날뛴다
		if (m_ThrashT > 0.f)
			m_ThrashT -= dt;
		else
		{
			m_ThrashCd -= dt;
			if (m_ThrashCd <= 0.f)
			{
				m_ThrashT = 0.5f + Rnd01() * 0.7f;
				m_ThrashCd = 1.0f + Rnd01() * 1.8f * (1.f - K.fight * 0.5f);
				SpawnPuff(m_BobX, m_BobY, 1);
			}
		}

		bool thrash = m_ThrashT > 0.f;

		if (m_Keys['r'])
		{
			m_ReelP += (thrash ? 0.10f : 0.20f) * dt;
			m_ReelTen += (0.18f + pull * (thrash ? 1.5f : 0.45f)) * dt;
		}
		else
		{
			m_ReelTen -= 0.55f * dt;
			m_ReelP -= pull * (thrash ? 0.22f : 0.08f) * dt;
		}

		if (m_ReelTen < 0.f) m_ReelTen = 0.f;

		if (m_ReelTen >= 1.f)
		{
			FishCancel("줄이 끊어졌다! 날뛸 때는 R 을 놓아 주자.");
			break;
		}

		if (m_ReelP <= 0.f)
		{
			FishCancel("물고기가 빠져나갔다.");
			break;
		}

		if (m_ReelP >= 1.f)
		{
			FishLand();
			break;
		}

		// 감을수록 찌(물고기)가 발밑으로 끌려온다
		float k = (m_ReelP - 0.3f) / 0.7f;
		if (k < 0.f) k = 0.f;
		float ex = m_PX + m_FaceX * 0.8f, ey = m_PY + m_FaceY * 0.8f;
		m_BobX = m_ReelFromX + (ex - m_ReelFromX) * k;
		m_BobY = m_ReelFromY + (ey - m_ReelFromY) * k;

		if (thrash)
		{
			m_BobX += sinf(m_Time * 31.f) * 0.06f;
			m_BobY += cosf(m_Time * 27.f) * 0.06f;
		}
		break;
	}

	case FS_CAUGHT:
		if (m_FishT > 2.6f) m_FishState = FS_NONE;
		break;

	default:
		break;
	}
}

/* ---------- 가방 ---------- */

void Game::FishRemove(int i)
{
	if (i < 0 || i >= m_BagN) return;

	for (int k = i; k + 1 < m_BagN; ++k) m_Bag[k] = m_Bag[k + 1];
	--m_BagN;
}

// 가장 가까운 주민 — roles 가 0 이면 아무나
int Game::FishNearAgent(float range, const int* roles, int nRoles) const
{
	if (m_Mode != MODE_TUTORIAL) return -1;

	int best = -1;
	float bd = range;

	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		if (!m_Sim.Targetable(i)) continue;

		const Agent& a = m_Sim.At(i);
		bool ok = (nRoles == 0);
		for (int r = 0; r < nRoles; ++r)
			if (a.role == roles[r]) ok = true;
		if (!ok) continue;

		float d = Dist(a.x, a.y, m_PX, m_PY);
		if (d < bd)
		{
			bd = d;
			best = i;
		}
	}

	return best;
}

// 수첩이 열려 있을 때 — 1 먹기, 2 팔기, 3 선물
void Game::FishPanelKey(unsigned char key)
{
	char buf[200];

	if (m_BagN == 0)
	{
		Toast("가방에 물고기가 없다.");
		return;
	}

	if (key == '1')
	{
		if (m_Stats.hp >= m_Stats.maxHp)
		{
			Toast("배가 고프지 않다.");
			return;
		}

		// 지금 필요한 만큼에 가장 가까운 물고기를 먹는다
		int need = m_Stats.maxHp - m_Stats.hp, pick = 0, gap = 1 << 30;
		for (int i = 0; i < m_BagN; ++i)
		{
			int g = abs(KINDS[m_Bag[i].kind].heal - need);
			if (g < gap)
			{
				gap = g;
				pick = i;
			}
		}

		const FishKind& K = KINDS[m_Bag[pick].kind];
		m_Stats.hp += K.heal;
		if (m_Stats.hp > m_Stats.maxHp) m_Stats.hp = m_Stats.maxHp;
		m_FishHp = m_Stats.hp;

		sprintf_s(buf, "+%d", K.heal);
		AddText(m_PX, m_PY, buf, 0.6f, 1.5f, 0.7f);
		sprintf_s(buf, "%s%s 구워 먹었다.", K.name, Eul(K.name));
		Toast(buf);
		FishRemove(pick);
		return;
	}

	if (key == '2')
	{
		// 어부는 제값, 여관 주인·행상은 조금 깎는다
		static const int BUYERS[3] = { ROLE_FISHER, ROLE_INNKEEP, ROLE_PEDDLER };
		int who = FishNearAgent(2.6f, BUYERS, 3);

		if (who < 0)
		{
			Toast("사 줄 사람이 없다. 어부·여관 주인·행상 곁에서 팔자.");
			return;
		}

		const Agent& a = m_Sim.At(who);
		float rate = (a.role == ROLE_FISHER) ? 1.f : 0.8f;
		int total = 0, n = m_BagN;

		for (int i = 0; i < m_BagN; ++i) total += (int)(KINDS[m_Bag[i].kind].price * rate + 0.5f);

		m_Stats.coins += total;
		m_BagN = 0;

		sprintf_s(buf, "%s에게 물고기 %d마리를 팔았다. 동전 +%d", a.name, n, total);
		Toast(buf);
		sprintf_s(buf, "+%d", total);
		AddText(m_PX, m_PY, buf, 1.6f, 1.4f, 0.5f);
		return;
	}

	if (key == '3')
	{
		int who = FishNearAgent(2.2f, 0, 0);

		if (who < 0)
		{
			Toast("선물할 사람이 곁에 없다.");
			return;
		}

		// 가장 값진 물고기를 건넨다
		int pick = 0;
		for (int i = 1; i < m_BagN; ++i)
			if (KINDS[m_Bag[i].kind].price > KINDS[m_Bag[pick].kind].price) pick = i;

		const FishKind& K = KINDS[m_Bag[pick].kind];
		float bond = 6.f + K.price * 0.12f;
		if (bond > 25.f) bond = 25.f;

		const char* line = (K.weight <= 2.f) ? "이렇게 귀한 걸… 정말 고맙소!"
											 : (K.price >= 30 ? "실한 놈이구려. 고맙소!" : "고맙소. 저녁거리로 삼겠소.");
		m_Sim.GiftFromPlayer(who, bond, line);

		sprintf_s(buf, "%s에게 %s%s 건넸다.", m_Sim.At(who).name, K.name, Eul(K.name));
		Toast(buf);
		FishRemove(pick);
	}
}

/* ---------- 그리기 ---------- */

// 물속 그림자와 찌 — 데칼 단계 (물 위, 사물 아래)
void Game::DrawFishWater()
{
	for (int i = 0; i < FISH_SHADOW_MAX; ++i)
	{
		const FishShadow& s = m_FishSh[i];
		if (!s.alive) continue;

		float sx, sy;
		ToScreen(s.x, s.y, &sx, &sy);
		if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

		float a = 0.42f * Clamp01(s.fade) * (1.f - FogT(s.x, s.y));
		if (a <= 0.01f) continue;

		// 화면에서 머리 방향
		float hx = (s.vx - s.vy) * 32.f, hy = -(s.vx + s.vy) * 16.f;
		float hl = sqrtf(hx * hx + hy * hy);
		if (hl < 0.5f)
		{
			hx = 1.f;
			hy = 0.f;
		}
		else
		{
			hx /= hl;
			hy /= hl;
		}

		float len = 5.f + KINDS[s.kind].shadow * 3.4f;
		float wig = sinf(m_Time * 9.f + i * 1.7f) * len * 0.10f;

		// 몸통 셋 — 머리에서 꼬리로 가늘어진다. 꼬리는 좌우로 흔든다
		for (int k = 0; k < 3; ++k)
		{
			float t = -0.45f + k * 0.45f;
			float w = (k == 0) ? 0.55f : (k == 1 ? 0.75f : 0.42f);
			float ox = -hx * t * len - hy * wig * (k == 2 ? 1.f : 0.3f);
			float oy = -hy * t * len + hx * wig * (k == 2 ? 1.f : 0.3f);
			m_R->Ellipse(sx + ox, sy + oy, len * 0.36f * w + 1.f, len * 0.20f * w + 0.6f, 10, 0.012f, 0.026f,
						 0.036f, a);
		}
	}

	if (m_FishState == FS_NONE || m_FishState == FS_CAUGHT) return;

	float bx, by;
	ToScreen(m_BobX, m_BobY, &bx, &by);

	// 날아가는 동안은 포물선
	if (m_FishState == FS_CAST)
	{
		float t = Clamp01(m_FishT / 0.45f);
		by += sinf(t * 3.14159f) * 46.f;
	}
	else
	{
		m_R->Ellipse(bx, by, 6.5f, 2.8f, 12, 0.40f, 0.48f, 0.52f, 0.16f);
	}

	if (m_FishState == FS_BITE) return;	 // 쑥 잠겼다

	float bob = sinf(m_Time * 3.1f) * 1.1f;
	if (m_NibbleT > 0.f) bob -= 2.6f;
	if (m_FishState == FS_REEL) bob = sinf(m_Time * 18.f) * 1.2f;

	m_R->Ellipse(bx, by + bob + 1.0f, 2.8f, 1.5f, 10, 0.92f, 0.90f, 0.86f, 1.f);
	m_R->Ellipse(bx, by + bob + 2.8f, 2.6f, 2.2f, 10, 0.86f, 0.10f, 0.07f, 1.f);
	m_R->Ellipse(bx, by + bob + 5.2f, 0.5f, 1.6f, 6, 0.10f, 0.08f, 0.06f, 1.f);
}

// 낚싯대와 줄 — 플레이어를 그린 바로 뒤 (같은 판 위)
void Game::DrawFishRod(float sx, float sy)
{
	if (m_FishState == FS_NONE) return;

	float ux = (m_FaceX - m_FaceY) * 32.f, uy = -(m_FaceX + m_FaceY) * 16.f;
	float ul = sqrtf(ux * ux + uy * uy) + 0.001f;
	ux /= ul;
	uy /= ul;

	float hx = sx + ux * 6.f, hy = sy + 21.f + uy * 3.f;
	float tx = hx + ux * 28.f, ty = hy + uy * 10.f + 22.f;

	if (m_FishState == FS_CAST && m_FishT < 0.18f)
	{
		// 뒤로 젖혔다가 던진다
		tx = hx - ux * 10.f;
		ty = hy + 32.f;
	}
	else if (m_FishState == FS_REEL)
	{
		ty -= m_ReelTen * 12.f;
		tx -= ux * m_ReelTen * 4.f;
	}
	else if (m_FishState == FS_CAUGHT)
	{
		// 낚은 물고기를 들어 올린다
		tx = hx + ux * 8.f;
		ty = hy + 40.f;
	}

	Seg(m_R, hx, hy, tx, ty, 2.0f, 0.22f, 0.14f, 0.07f, 1.f);
	m_R->Ellipse(hx, hy, 1.6f, 1.6f, 6, 0.12f, 0.10f, 0.08f, 1.f);

	float bx, by;

	if (m_FishState == FS_CAUGHT)
	{
		// 줄 끝에 매달린 물고기
		bx = tx;
		by = ty - 14.f;
		Seg(m_R, tx, ty, bx, by + 4.f, 0.8f, 0.80f, 0.80f, 0.74f, 0.7f);

		float len = 6.f + KINDS[m_Landed.kind].shadow * 2.6f;
		float sw = sinf(m_Time * 10.f) * 2.f;
		m_R->Ellipse(bx + sw * 0.3f, by - len * 0.4f, len * 0.22f, len * 0.5f, 10, 0.40f, 0.44f, 0.42f, 1.f);
		m_R->Tri(bx + sw - len * 0.2f, by - len * 0.95f, bx + sw + len * 0.2f, by - len * 0.95f, bx + sw * 0.6f,
				 by - len * 0.75f, 0.32f, 0.36f, 0.34f, 1.f);
		return;
	}

	ToScreen(m_BobX, m_BobY, &bx, &by);
	if (m_FishState == FS_CAST) by += sinf(Clamp01(m_FishT / 0.45f) * 3.14159f) * 46.f;
	by += 4.f;

	// 줄은 처진 곡선 — 팽팽할수록 곧다
	float sag = (m_FishState == FS_REEL) ? (1.f - m_ReelTen) * 6.f : 14.f;
	if (m_FishState == FS_CAST) sag = 0.f;

	float px = tx, py = ty;
	for (int k = 1; k <= 10; ++k)
	{
		float t = k / 10.f;
		float x = tx + (bx - tx) * t;
		float y = ty + (by - ty) * t - sinf(t * 3.14159f) * sag;
		Seg(m_R, px, py, x, y, 0.8f, 0.78f, 0.78f, 0.72f, 0.55f);
		px = x;
		py = y;
	}
}

// 머리 위 안내, 릴 게이지, 낚은 물고기 — HUD
void Game::DrawFishHud()
{
	if (m_Jailed) return;

	float zx, zy;
	ToScreen(m_PX, m_PY, &zx, &zy);
	zx *= m_Zoom;
	zy *= m_Zoom;
	float head = zy + 50.f * m_Zoom;

	char buf[160];

	if (m_FishState == FS_NONE)
	{
		if (m_CanFish && m_State == GS_PLAY && !m_FishOpen)
		{
			const char* s = "[R] 낚시";
			m_F.DrawShadowed(zx - m_F.Measure(s) * 0.5f, head + 10.f, s, 0.62f, 0.78f, 0.86f, 0.75f);
		}
		return;
	}

	if (m_FishState == FS_WAIT)
	{
		const char* s = (m_FishOn >= 0) ? "찌가 쑥 잠기면 R" : "기다린다…   R 거두기";
		m_F.DrawShadowed(zx - m_F.Measure(s) * 0.5f, zy - 36.f, s, 0.56f, 0.62f, 0.64f, 0.8f);
	}

	if (m_FishState == FS_BITE)
	{
		float p = 1.f + 0.25f * sinf(m_Time * 30.f);
		m_FB.DrawShadowed(zx - 8.f, head + 18.f, "!", 2.2f * p, 1.6f * p, 0.4f);
	}

	if (m_FishState == FS_REEL)
	{
		float cy = zy - 34.f;

		m_R->Rect(zx, cy, 150.f, 34.f, 0.02f, 0.026f, 0.03f, 0.82f);

		// 위 — 거리 (다 감으면 낚는다)
		m_R->Rect(zx, cy + 7.f, 130.f, 6.f, 0.08f, 0.10f, 0.12f, 1.f);
		m_R->Rect(zx - 65.f + m_ReelP * 65.f, cy + 7.f, m_ReelP * 130.f, 6.f, 0.30f, 0.62f, 0.90f, 1.f);

		// 아래 — 줄 긴장 (끝까지 차면 끊어진다)
		float t = Clamp01(m_ReelTen);
		m_R->Rect(zx, cy - 6.f, 130.f, 6.f, 0.08f, 0.10f, 0.12f, 1.f);
		m_R->Rect(zx - 65.f + t * 65.f, cy - 6.f, t * 130.f, 6.f, 0.4f + t * 1.2f, 0.9f - t * 0.7f, 0.25f, 1.f);

		const char* s = (m_ThrashT > 0.f) ? "날뛴다! R 을 놓아라" : "R 을 눌러 감기";
		m_F.DrawShadowed(zx - m_F.Measure(s) * 0.5f, cy - 22.f, s, m_ThrashT > 0.f ? 1.4f : 0.7f,
						 m_ThrashT > 0.f ? 0.6f : 0.74f, 0.5f, 1.f);
	}

	if (m_FishState == FS_CAUGHT)
	{
		const FishKind& K = KINDS[m_Landed.kind];
		float a = Clamp01((2.6f - m_FishT) / 0.4f);
		float hh = m_H * 0.5f;

		m_R->Rect(0.f, hh - 170.f, 420.f, 78.f, 0.022f, 0.03f, 0.034f, 0.88f * a);
		m_R->Rect(0.f, hh - 209.f, 420.f, 1.5f, 0.30f, 0.62f, 0.90f, a);

		sprintf_s(buf, "%s%s 낚았다!", K.name, Eul(K.name));
		m_FB.DrawShadowed(-m_FB.Measure(buf) * 0.5f, hh - 152.f, buf, 1.1f, 1.3f, 1.4f, a);

		sprintf_s(buf, "%.0fcm%s", m_Landed.cm, m_LandedNew ? "   — 새로 발견!" : (m_LandedBest ? "   — 최고 기록!" : ""));
		m_F.DrawShadowed(-m_F.Measure(buf) * 0.5f, hh - 186.f, buf, 0.82f, 0.86f, 0.78f, a);
	}
}

// 낚시 수첩 (L) — 왼쪽 도감, 오른쪽 가방
void Game::DrawFishPanel()
{
	char buf[200];
	float x0 = -330.f, top = 230.f;

	m_R->Rect(0.f, 10.f, 720.f, 500.f, 0.024f, 0.032f, 0.036f, 0.96f);
	m_R->Rect(0.f, top - 26.f, 720.f, 2.f, 0.30f, 0.62f, 0.90f, 1.f);

	int found = 0;
	for (int k = 0; k < FISH_KIND_COUNT; ++k)
		if (m_Dex[k].count > 0) ++found;

	sprintf_s(buf, "낚시 수첩   %d / %d", found, FISH_KIND_COUNT);
	m_FB.DrawShadowed(x0, top, buf, 0.70f, 0.86f, 1.0f);

	for (int k = 0; k < FISH_KIND_COUNT; ++k)
	{
		const FishKind& K = KINDS[k];
		const FishRecord& r = m_Dex[k];
		float y = top - 54.f - k * 24.f;

		if (r.count == 0)
		{
			m_F.DrawShadowed(x0, y, "? ? ?", 0.34f, 0.36f, 0.36f);
			continue;
		}

		const char* hab = (K.habitat & FH_POND) && (K.habitat & (FH_LAKE | FH_MARSH))
							  ? "물 어디나"
							  : ((K.habitat & FH_POND) ? "연못" : ((K.habitat & FH_LAKE) && (K.habitat & FH_MARSH) ? "호수·늪" : ((K.habitat & FH_LAKE) ? "호수" : "늪")));
		const char* tm = (K.time == (FT_DAY | FT_NIGHT)) ? "종일" : (K.time == FT_DAY ? "낮" : "밤");

		bool rare = K.weight <= 2.f;
		sprintf_s(buf, "%s   %d마리   최고 %.0fcm   %s · %s", K.name, r.count, r.best, hab, tm);
		m_F.DrawShadowed(x0, y, buf, rare ? 1.3f : 0.82f, rare ? 1.1f : 0.80f, rare ? 0.5f : 0.72f);
	}

	// 가방
	float x1 = 70.f;
	sprintf_s(buf, "가방  %d / %d", m_BagN, FISH_BAG_MAX);
	m_F.DrawShadowed(x1, top - 54.f, buf, 0.80f, 0.84f, 0.80f);

	int cnt[FISH_KIND_COUNT] = { 0 };
	for (int i = 0; i < m_BagN; ++i) ++cnt[m_Bag[i].kind];

	int row = 0, value = 0;
	for (int i = 0; i < m_BagN; ++i) value += KINDS[m_Bag[i].kind].price;

	for (int k = 0; k < FISH_KIND_COUNT && row < 9; ++k)
	{
		if (!cnt[k]) continue;

		sprintf_s(buf, "%s × %d", KINDS[k].name, cnt[k]);
		m_F.DrawShadowed(x1 + 10.f, top - 84.f - row * 24.f, buf, 0.70f, 0.72f, 0.68f);
		++row;
	}

	sprintf_s(buf, "값어치 약 %d 동전", value);
	m_F.DrawShadowed(x1, top - 84.f - 9 * 24.f - 6.f, buf, 0.56f, 0.58f, 0.52f);

	m_F.DrawShadowed(x1, -160.f, "[1] 먹기 — 체력 회복", 0.74f, 0.80f, 0.70f);
	m_F.DrawShadowed(x1, -184.f, "[2] 팔기 — 어부·여관 주인·행상 곁에서", 0.74f, 0.80f, 0.70f);
	m_F.DrawShadowed(x1, -208.f, "[3] 선물 — 곁의 주민 (호감)", 0.74f, 0.80f, 0.70f);

	// 지금 이 물에서 낚이는 것 — 낚아 본 것만 이름을 보여 준다
	if (m_CanFish)
	{
		int hab = FishHabitatAt(m_PX, m_PY), tb = FishTimeBit();
		sprintf_s(buf, "여기 (%s · %s)", HabitatName(hab), tb == FT_DAY ? "낮" : "밤");
		m_F.DrawShadowed(x0, -230.f, buf, 0.50f, 0.62f, 0.70f);
	}

	m_F.DrawShadowed(x1, -230.f, "L 로 닫기", 0.44f, 0.46f, 0.44f);
}
