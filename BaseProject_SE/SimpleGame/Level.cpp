#include "stdafx.h"
#include "Level.h"

#include <cmath>
#include <cstdlib>
#include <queue>

static inline int IDX(int x, int y)
{
	return y * LEVEL_W + x;
}

unsigned int Level::Rnd()
{
	m_Seed = m_Seed * 1664525u + 1013904223u;
	return m_Seed >> 8;
}

int Level::RndInt(int lo, int hi)
{
	if (hi <= lo) return lo;
	return lo + (int)(Rnd() % (unsigned int)(hi - lo + 1));
}

float Level::Rnd01()
{
	return (Rnd() & 0xFFFF) / 65535.f;
}

unsigned char Level::G(int x, int y) const
{
	if (x < 0 || y < 0 || x >= LEVEL_W || y >= LEVEL_H) return G_GRASS;
	return m_G[IDX(x, y)];
}

unsigned char Level::O(int x, int y) const
{
	if (x < 0 || y < 0 || x >= LEVEL_W || y >= LEVEL_H) return O_ROCK;
	return m_O[IDX(x, y)];
}

unsigned char Level::V(int x, int y) const
{
	if (x < 0 || y < 0 || x >= LEVEL_W || y >= LEVEL_H) return 0;
	return m_V[IDX(x, y)];
}

bool Level::Blocked(int x, int y) const
{
	if (x < 0 || y < 0 || x >= LEVEL_W || y >= LEVEL_H) return true;

	unsigned char g = m_G[IDX(x, y)];
	if (g == G_WATER) return true;

	unsigned char o = m_O[IDX(x, y)];
	return (o == O_TREE || o == O_PINE || o == O_ROCK || o == O_HOUSE || o == O_FENCE || o == O_WELL);
}

void Level::Clear(int x, int y)
{
	if (x < 0 || y < 0 || x >= LEVEL_W || y >= LEVEL_H) return;
	m_O[IDX(x, y)] = O_NONE;
}

void Level::CarveDisc(int cx, int cy, int r, unsigned char ground)
{
	for (int y = cy - r; y <= cy + r; ++y)
	{
		for (int x = cx - r; x <= cx + r; ++x)
		{
			if (x < 2 || y < 2 || x >= LEVEL_W - 2 || y >= LEVEL_H - 2) continue;

			int dx = x - cx;
			int dy = y - cy;
			if (dx * dx + dy * dy > r * r) continue;

			m_G[IDX(x, y)] = ground;
			m_O[IDX(x, y)] = O_NONE;
		}
	}
}

void Level::CarveLine(int x0, int y0, int x1, int y1, int half, unsigned char ground)
{
	int dx = abs(x1 - x0);
	int dy = -abs(y1 - y0);
	int sx = x0 < x1 ? 1 : -1;
	int sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;

	while (true)
	{
		CarveDisc(x0, y0, half, ground);

		if (x0 == x1 && y0 == y1) break;

		int e2 = err * 2;

		if (e2 >= dy)
		{
			err += dy;
			x0 += sx;
		}

		if (e2 <= dx)
		{
			err += dx;
			y0 += sy;
		}
	}
}

/* ---------- 연결성 ---------- */

int Level::LabelRegions(std::vector<int>* label)
{
	label->assign(LEVEL_W * LEVEL_H, -1);

	int best = -1;
	int bestSize = 0;
	int regions = 0;

	for (int y = 0; y < LEVEL_H; ++y)
	{
		for (int x = 0; x < LEVEL_W; ++x)
		{
			if (Blocked(x, y) || (*label)[IDX(x, y)] != -1) continue;

			int id = regions++;
			int size = 0;

			std::queue<int> q;
			q.push(IDX(x, y));
			(*label)[IDX(x, y)] = id;

			while (!q.empty())
			{
				int cur = q.front();
				q.pop();
				++size;

				int cx = cur % LEVEL_W;
				int cy = cur / LEVEL_W;
				const int DX[4] = { 1, -1, 0, 0 };
				const int DY[4] = { 0, 0, 1, -1 };

				for (int k = 0; k < 4; ++k)
				{
					int nx = cx + DX[k];
					int ny = cy + DY[k];
					if (nx < 0 || ny < 0 || nx >= LEVEL_W || ny >= LEVEL_H) continue;
					if (Blocked(nx, ny) || (*label)[IDX(nx, ny)] != -1) continue;

					(*label)[IDX(nx, ny)] = id;
					q.push(IDX(nx, ny));
				}
			}

			if (size > bestSize)
			{
				bestSize = size;
				best = id;
			}
		}
	}

	m_RegionCount = regions;
	return best;
}

// 큰 조각은 통로를 뚫어 본체에 잇고, 자잘한 조각은 지형으로 메워 아예 없앤다.
void Level::EnsureConnected()
{
	m_Repaired = 0;

	for (int pass = 0; pass < 8; ++pass)
	{
		std::vector<int> label;
		int main = LabelRegions(&label);
		if (main < 0) return;

		// 성분별 크기와 대표 칸을 모은다
		std::vector<int> size(m_RegionCount, 0);
		std::vector<int> rep(m_RegionCount, -1);

		for (int i = 0; i < LEVEL_W * LEVEL_H; ++i)
		{
			int id = label[i];
			if (id < 0) continue;

			++size[id];
			if (rep[id] < 0) rep[id] = i;
		}

		bool changed = false;

		for (int id = 0; id < m_RegionCount; ++id)
		{
			if (id == main || rep[id] < 0) continue;

			int rx = rep[id] % LEVEL_W;
			int ry = rep[id] / LEVEL_W;

			if (size[id] < 10)
			{
				// 너무 작은 웅덩이는 통로를 뚫을 가치가 없다 — 막힌 지형으로 덮는다
				for (int i = 0; i < LEVEL_W * LEVEL_H; ++i)
				{
					if (label[i] != id) continue;
					m_O[i] = O_ROCK;
					++m_Repaired;
				}

				changed = true;
				continue;
			}

			// 본체에서 가장 가까운 칸을 찾아 직선으로 연결한다
			int bx = -1;
			int by = -1;
			int bestD = 1 << 30;

			for (int i = 0; i < LEVEL_W * LEVEL_H; ++i)
			{
				if (label[i] != main) continue;

				int x = i % LEVEL_W;
				int y = i / LEVEL_W;
				int d = (x - rx) * (x - rx) + (y - ry) * (y - ry);

				if (d < bestD)
				{
					bestD = d;
					bx = x;
					by = y;
				}
			}

			if (bx < 0) continue;

			CarveLine(rx, ry, bx, by, 1, G_PATH);
			++m_Repaired;
			changed = true;
		}

		if (!changed) return;
	}
}

/* ---------- 생성 ---------- */

static unsigned int LHash(int x, int y, unsigned int s)
{
	unsigned int h = (unsigned int)(x * 374761393 + y * 668265263) + s * 1442695041u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

static float LRand01(int x, int y, unsigned int s)
{
	return (LHash(x, y, s) & 0xFFFF) / 65535.f;
}

static float LNoise(float x, float y, unsigned int s)
{
	int xi = (int)floorf(x);
	int yi = (int)floorf(y);
	float tx = x - xi;
	float ty = y - yi;
	tx = tx * tx * (3.f - 2.f * tx);
	ty = ty * ty * (3.f - 2.f * ty);

	float a = LRand01(xi, yi, s);
	float b = LRand01(xi + 1, yi, s);
	float c = LRand01(xi, yi + 1, s);
	float d = LRand01(xi + 1, yi + 1, s);

	return (a + (b - a) * tx) * (1.f - ty) + (c + (d - c) * tx) * ty;
}

static float LFbm(float x, float y, unsigned int s)
{
	return LNoise(x, y, s) * 0.55f + LNoise(x * 2.1f, y * 2.1f, s + 31u) * 0.30f +
		   LNoise(x * 4.3f, y * 4.3f, s + 67u) * 0.15f;
}

void Level::Generate(unsigned int seed)
{
	m_Seed = seed ? seed : 1u;
	m_Spawns.clear();
	m_Repaired = 0;

	// 1) 바탕 지형 — 고도와 습도로 호수·늪·숲을 나눈다
	for (int y = 0; y < LEVEL_H; ++y)
	{
		for (int x = 0; x < LEVEL_W; ++x)
		{
			float e = LFbm(x * 0.035f, y * 0.035f, seed + 11u);
			float m = LFbm(x * 0.052f, y * 0.052f, seed + 71u);

			unsigned char g = G_GRASS;
			unsigned char o = O_NONE;

			if (e < 0.330f)
				g = G_WATER;
			else if (e < 0.372f)
				g = G_SHORE;
			else if (m > 0.70f && e < 0.47f)
				g = G_MARSH;

			if (g == G_GRASS || g == G_MARSH)
			{
				float dens = (m - 0.34f) * 2.0f;
				if (dens < 0.f) dens = 0.f;
				if (dens > 0.86f) dens = 0.86f;

				float r = LRand01(x, y, seed + 13u);
				if (r < dens)
					o = (LRand01(x, y, seed + 19u) < 0.36f) ? O_PINE : O_TREE;
				else if (r < dens + 0.045f)
					o = O_ROCK;
				else if (r > 0.955f)
					o = O_TUFT;
				else if (r > 0.935f)
					o = O_FLOWER;
				else if (g == G_MARSH && r > 0.80f)
					o = O_REED;
			}
			else if (g == G_SHORE && LRand01(x, y, seed + 23u) > 0.82f)
			{
				o = O_REED;
			}

			m_G[IDX(x, y)] = g;
			m_O[IDX(x, y)] = o;
			m_V[IDX(x, y)] = (unsigned char)(LHash(x, y, seed + 3u) & 0xFF);
		}
	}

	// 2) 바깥 테두리는 지나갈 수 없게 막는다
	for (int y = 0; y < LEVEL_H; ++y)
	{
		for (int x = 0; x < LEVEL_W; ++x)
		{
			if (x < 2 || y < 2 || x >= LEVEL_W - 2 || y >= LEVEL_H - 2)
			{
				m_G[IDX(x, y)] = G_GRASS;
				m_O[IDX(x, y)] = O_ROCK;
			}
		}
	}

	// 3) 빈터를 흩뿌린다
	const int CLEARINGS = 18;
	int cx[CLEARINGS];
	int cy[CLEARINGS];

	for (int i = 0; i < CLEARINGS; ++i)
	{
		cx[i] = RndInt(10, LEVEL_W - 11);
		cy[i] = RndInt(10, LEVEL_H - 11);
		CarveDisc(cx[i], cy[i], RndInt(4, 7), G_DIRT);
	}

	// 4) 빈터를 사슬처럼 잇고, 지름길을 몇 개 더 뚫는다
	for (int i = 1; i < CLEARINGS; ++i) CarveLine(cx[i - 1], cy[i - 1], cx[i], cy[i], 1, G_PATH);

	for (int i = 0; i < 5; ++i)
	{
		int a = RndInt(0, CLEARINGS - 1);
		int b = RndInt(0, CLEARINGS - 1);
		if (a != b) CarveLine(cx[a], cy[a], cx[b], cy[b], 1, G_PATH);
	}

	// 5) 그래도 남은 고립 지역을 잇거나 없앤다
	EnsureConnected();

	// 6) 시작점과 출구 — 시작에서 가장 먼 빈터를 출구로 삼는다
	m_SpawnX = cx[0];
	m_SpawnY = cy[0];

	int far = 1;
	int farD = -1;

	for (int i = 1; i < CLEARINGS; ++i)
	{
		int d = (cx[i] - m_SpawnX) * (cx[i] - m_SpawnX) + (cy[i] - m_SpawnY) * (cy[i] - m_SpawnY);

		if (d > farD)
		{
			farD = d;
			far = i;
		}
	}

	m_ExitX = cx[far];
	m_ExitY = cy[far];
	CarveDisc(m_ExitX, m_ExitY, 3, G_PLAZA);
	CarveDisc(m_SpawnX, m_SpawnY, 3, G_PLAZA);

	// 7) 배치 — 적, 아이템, 상자
	for (int i = 0; i < CLEARINGS; ++i)
	{
		if (i == 0) continue;	// 시작 빈터는 비워 둔다

		int enemies = (i == far) ? 5 : RndInt(2, 4);

		for (int k = 0; k < enemies; ++k)
		{
			int x = cx[i] + RndInt(-5, 5);
			int y = cy[i] + RndInt(-5, 5);
			if (Blocked(x, y)) continue;

			SpawnPoint sp = { x, y, 0 };
			m_Spawns.push_back(sp);
		}

		int items = RndInt(1, 3);

		for (int k = 0; k < items; ++k)
		{
			int x = cx[i] + RndInt(-6, 6);
			int y = cy[i] + RndInt(-6, 6);
			if (Blocked(x, y)) continue;

			SpawnPoint sp = { x, y, 1 };
			m_Spawns.push_back(sp);
		}

		if (i % 4 == 0 && !Blocked(cx[i] + 2, cy[i]))
		{
			SpawnPoint sp = { cx[i] + 2, cy[i], 2 };
			m_Spawns.push_back(sp);
		}
	}

	// 8) 길가 등불과 유적
	for (int y = 3; y < LEVEL_H - 3; ++y)
	{
		for (int x = 3; x < LEVEL_W - 3; ++x)
		{
			if (m_O[IDX(x, y)] != O_NONE) continue;

			if (m_G[IDX(x, y)] == G_PATH && ((x * 7 + y * 3) % 23 == 0) && LRand01(x, y, seed + 41u) > 0.55f)
			{
				m_O[IDX(x, y)] = O_LAMP;
			}
			else if (m_G[IDX(x, y)] == G_GRASS && LHash(x, y, seed + 907u) % 900 == 0)
			{
				m_O[IDX(x, y)] = O_RUIN;
			}
		}
	}
}
