#include "stdafx.h"
#include "SimNav.h"

#include "World.h"

#include <cmath>
#include <cstdlib>
#include <functional>
#include <queue>

void SimNav::Build(World& w, int cx, int cy)
{
	const int N = SIZE * SIZE;
	m_CX = cx;
	m_CY = cy;

	m_Block.assign(N, 0);
	m_G.assign(N, 0.f);
	m_Parent.assign(N, -1);
	m_Seen.assign(N, 0);
	m_Closed.assign(N, 0);
	m_Gen = 0;

	for (int y = cy - HALF; y <= cy + HALF; ++y)
	{
		for (int x = cx - HALF; x <= cx + HALF; ++x) m_Block[Idx(x, y)] = w.Blocked(x, y) ? 1 : 0;
	}
}

bool SimNav::Blocked(int x, int y) const
{
	if (!Inside(x, y)) return true;

	return m_Block[Idx(x, y)] != 0;
}

bool SimNav::NearestFree(float x, float y, int* ox, int* oy) const
{
	int cx = (int)floorf(x + 0.5f);
	int cy = (int)floorf(y + 0.5f);

	for (int r = 0; r <= 8; ++r)
	{
		float best = 1e9f;
		int bx = 0, by = 0;
		bool found = false;

		for (int dy = -r; dy <= r; ++dy)
		{
			for (int dx = -r; dx <= r; ++dx)
			{
				// 이번 고리의 테두리만 본다
				if (abs(dx) != r && abs(dy) != r) continue;

				int tx = cx + dx, ty = cy + dy;
				if (Blocked(tx, ty)) continue;

				float ex = tx - x, ey = ty - y;
				float d = ex * ex + ey * ey;

				if (d < best)
				{
					best = d;
					bx = tx;
					by = ty;
					found = true;
				}
			}
		}

		if (found)
		{
			*ox = bx;
			*oy = by;
			return true;
		}
	}

	return false;
}

bool SimNav::FindPath(int sx, int sy, int tx, int ty, std::vector<int>& out)
{
	out.clear();
	m_Expanded = 0;

	if (!Inside(sx, sy) || Blocked(tx, ty)) return false;

	int start = Idx(sx, sy);
	int goal = Idx(tx, ty);
	if (start == goal) return true;

	++m_Gen;

	typedef std::pair<float, int> Node;
	std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;

	m_Seen[start] = m_Gen;
	m_G[start] = 0.f;
	m_Parent[start] = -1;
	open.push(Node(0.f, start));

	static const int DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	const float DIAG = 1.41421f;

	while (!open.empty())
	{
		int cur = open.top().second;
		open.pop();

		if (m_Closed[cur] == m_Gen) continue;

		m_Closed[cur] = m_Gen;
		++m_Expanded;

		if (cur == goal) break;

		int x = IdxX(cur), y = IdxY(cur);

		for (int k = 0; k < 8; ++k)
		{
			int nx = x + DX[k], ny = y + DY[k];
			if (Blocked(nx, ny)) continue;

			// 대각선은 양옆이 모두 비어 있어야 한다 — 모서리를 뚫고 지나가지 않도록
			if (k >= 4 && (Blocked(x + DX[k], y) || Blocked(x, y + DY[k]))) continue;

			int n = Idx(nx, ny);
			if (m_Closed[n] == m_Gen) continue;

			float g = m_G[cur] + (k >= 4 ? DIAG : 1.f);

			if (m_Seen[n] == m_Gen && g >= m_G[n]) continue;

			m_Seen[n] = m_Gen;
			m_G[n] = g;
			m_Parent[n] = cur;

			// 옥타일 거리 — 8방향 격자에서 넘치지 않는 추정치
			float ax = (float)abs(tx - nx), ay = (float)abs(ty - ny);
			float h = (ax + ay) + (DIAG - 2.f) * (ax < ay ? ax : ay);

			open.push(Node(g + h, n));
		}
	}

	if (m_Closed[goal] != m_Gen) return false;

	for (int k = goal; k != start && k >= 0; k = m_Parent[k]) out.push_back(Pack(IdxX(k), IdxY(k)));

	// 거꾸로 모았으니 뒤집는다
	for (size_t i = 0, j = out.size(); i + 1 < j; ++i, --j)
	{
		int t = out[i];
		out[i] = out[j - 1];
		out[j - 1] = t;
	}

	return true;
}
