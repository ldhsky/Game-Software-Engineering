#include "stdafx.h"
#include "Game.h"
#include "Iso.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// 폭풍·안개·웅덩이 — 날씨 자체는 SimWorld (SimFarm.cpp) 가 정하고, 여기서는 보이고 닿는 것만
//   폭풍  비 가운데 넷에 하나. 벼락이 치고(가까이 맞으면 다친다), 작물이 쓰러지고, 물고기가 잘 문다
//   안개  비 없는 새벽·밤. 먼 곳이 빨리 가라앉고, 밤 안개에는 짐승이 마을 한가운데 가까이까지 온다
//   웅덩이 비가 오는 동안 둘레 땅에 고이고, 그친 뒤 천천히 마른다

static const int LIGHTNING_DMG = 10;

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

void Game::WeatherInit()
{
	m_FlatModel = m_R ? m_R->FindModel("crop_flattened") : -1;
	m_PuddleModel = m_R ? m_R->FindModel("puddle") : -1;
	m_FogK = 0.f;
	m_FogNight = false;
	m_BoltT = 8.f;
	for (int i = 0; i < 16; ++i) m_Puddles[i].life = 0.f;
}

const char* Game::WeatherName() const
{
	if (m_Mode != MODE_TUTORIAL) return "";
	if (m_Sim.Storming()) return "폭풍";
	if (m_Sim.Raining()) return "비";
	if (m_Sim.Foggy()) return "안개";
	return "";
}

void Game::WeatherUpdate(float dt)
{
	bool tut = (m_Mode == MODE_TUTORIAL);
	bool storm = tut && m_Sim.Storming();
	bool fog = tut && m_Sim.Foggy();
	int h = tut ? m_Sim.Clock().Hour() : 12;

	if (storm != m_WasStorm)
	{
		if (storm) Toast("폭풍이 몰아친다! 벼락을 조심하자. 물고기는 잘 문다.");
		m_WasStorm = storm;
	}

	if (fog != m_WasFog)
	{
		Toast(fog ? ((h >= 20 || h < 5) ? "짙은 밤안개 — 짐승이 마을 가까이 내려온다." : "안개가 끼었다.") : "안개가 걷혔다.");
		m_WasFog = fog;
	}

	// 안개 짙기 — 몇 초에 걸쳐 바뀐다
	float target = fog ? 1.f : 0.f;
	float a = dt * 0.35f;
	m_FogK += (target - m_FogK) * (a > 1.f ? 1.f : a);

	m_FogNight = fog && (h >= 20 || h < 5);
	m_Beasts.SetSight(m_FogNight ? 1.5f : 1.f);

	if (m_FlashT > 0.f) m_FlashT -= dt;
	if (m_StrikeT > 0.f) m_StrikeT -= dt;

	// 벼락 — 폭풍 동안 몇 초마다 둘레 어딘가에
	if (storm && !m_Jailed)
	{
		m_BoltT -= dt;
		if (m_BoltT <= 0.f)
		{
			m_BoltT = 5.f + Rnd01() * 9.f;
			Lightning();
		}
	}

	// 웅덩이 — 비가 오면 둘레 땅에 고인다. 그치면 마른다
	bool rain = tut && m_Sim.Raining();
	for (int i = 0; i < 16; ++i)
		if (m_Puddles[i].life > 0.f && !rain) m_Puddles[i].life -= dt;

	if (rain)
	{
		m_PuddleT -= dt;
		if (m_PuddleT <= 0.f)
		{
			m_PuddleT = 1.2f;

			// 가장 마른 칸을 새 웅덩이로
			int slot = 0;
			for (int i = 1; i < 16; ++i)
				if (m_Puddles[i].life < m_Puddles[slot].life) slot = i;

			float x = m_PX + (Rnd01() - 0.5f) * 20.f, y = m_PY + (Rnd01() - 0.5f) * 20.f;
			unsigned char g = MapG(Tile(x), Tile(y));
			bool ground = (g == G_PATH || g == G_DIRT || g == G_PLAZA || g == G_GRASS);

			if (ground && !MapBlocked(Tile(x), Tile(y)) && m_Puddles[slot].life < 60.f)
			{
				Puddle& p = m_Puddles[slot];
				p.x = x;
				p.y = y;
				p.r = 0.6f + Rnd01() * 0.7f;
				p.life = 120.f;
			}
		}
	}
}

void Game::Lightning()
{
	// 대개는 멀찍이. 열에 하나쯤은 바로 곁에 떨어진다
	float a = Rnd01() * 6.2832f;
	float r = (Rnd01() < 0.1f) ? 0.4f + Rnd01() * 1.2f : 3.f + Rnd01() * 9.f;

	m_StrikeX = m_PX + cosf(a) * r;
	m_StrikeY = m_PY + sinf(a) * r;
	m_StrikeT = 0.28f;
	m_FlashT = 0.35f;
	for (int i = 0; i < 8; ++i) m_StrikeOff[i] = (Rnd01() - 0.5f) * 36.f;

	SpawnPuff(m_StrikeX, m_StrikeY, 0);
	AddText(m_StrikeX, m_StrikeY, "콰르릉!", 1.6f, 1.5f, 1.1f);

	// 맞았다 — 회피 중이면 비껴간다
	if (Dist(m_StrikeX, m_StrikeY, m_PX, m_PY) < 1.3f && m_DashT <= 0.f)
	{
		m_Stats.hp -= LIGHTNING_DMG;
		m_HurtFlash = 0.5f;
		m_NoCombat = 0.f;

		char buf[24];
		sprintf_s(buf, "-%d", LIGHTNING_DMG);
		AddText(m_PX, m_PY, buf, 1.7f, 1.4f, 0.4f);
		Toast("벼락을 맞았다! 폭풍 속에서는 몸을 피하자.");

		if (m_Stats.hp <= 0) PlayerDown();
	}
}

// 데칼 단계 — 땅에 고인 물
void Game::DrawPuddles()
{
	if (m_Mode != MODE_TUTORIAL) return;

	bool rain = m_Sim.Raining();

	for (int i = 0; i < 16; ++i)
	{
		const Puddle& p = m_Puddles[i];
		if (p.life <= 0.f) continue;

		float sx, sy;
		ToScreen(p.x, p.y, &sx, &sy);
		if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

		float a = (p.life < 30.f ? p.life / 30.f : 1.f) * (1.f - FogT(p.x, p.y));

		if (m_PuddleModel >= 0)
		{
			float mul, addR, addG, addB;
			MeshTint(p.x, p.y, sx, sy, &mul, &addR, &addG, &addB);
			m_R->DrawModel(m_PuddleModel, p.x, p.y, 0.f, (float)i, p.r, mul, addR, addG, addB, a);
		}
		else
		{
			m_R->Ellipse(sx, sy, 30.f * p.r, 15.f * p.r, 16, 0.10f, 0.14f, 0.18f, 0.55f * a);
			m_R->Ellipse(sx - 4.f * p.r, sy + 2.f * p.r, 18.f * p.r, 7.f * p.r, 12, 0.34f, 0.42f, 0.50f, 0.30f * a);
		}

		// 빗방울이 떨어지는 동그라미
		if (rain)
		{
			float t = fmodf(m_Time * 1.7f + i * 0.37f, 1.f);
			m_R->Ellipse(sx + (i % 3 - 1) * 8.f * p.r, sy + (i % 2) * 3.f, 4.f + t * 12.f * p.r, 2.f + t * 6.f * p.r, 12, 0.6f,
						 0.7f, 0.8f, (1.f - t) * 0.35f * a);
		}
	}
}

// 오버레이 — 안개 막, 벼락 줄기, 번쩍임. DrawRain 과 같은 화면 좌표
void Game::DrawSky()
{
	float iz = 1.f / m_Zoom;

	if (m_FogK > 0.01f)
		m_R->Rect(0.f, 0.f, (m_W + 40.f) * iz, (m_H + 40.f) * iz, 0.62f, 0.66f, 0.68f, 0.16f * m_FogK);

	if (m_StrikeT > 0.f)
	{
		// 화면 위에서 떨어진 자리까지 꺾인 줄기 — 월드 화면 좌표 (확대가 걸린다)
		float sx, sy;
		ToScreen(m_StrikeX, m_StrikeY, &sx, &sy);
		float top = m_H * 0.5f * iz + 40.f;
		float k = m_StrikeT / 0.28f;
		float px = sx + m_StrikeOff[0] * 2.f, py = top;

		for (int i = 1; i <= 8; ++i)
		{
			float t = i / 8.f;
			float nx = sx + ((i < 8) ? m_StrikeOff[i] : 0.f), ny = top + (sy + 30.f - top) * t;
			float w = 2.4f * k;
			m_R->Quad(px - w, py, px + w, py, nx + w, ny, nx - w, ny, 1.4f, 1.4f, 1.7f, k);
			px = nx;
			py = ny;
		}
	}

	if (m_FlashT > 0.f)
		m_R->Rect(0.f, 0.f, (m_W + 40.f) * iz, (m_H + 40.f) * iz, 0.9f, 0.92f, 1.f, m_FlashT / 0.35f * 0.45f);
}
