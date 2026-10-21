#pragma once

#include <vector>

class World;

// 마을 하나 주변의 정적 통행 격자와 A* 길찾기. 마을마다 하나씩 둔다.
// 지형은 시작할 때 한 번만 굽는다. 건물·울타리·물은 움직이지 않는다.
// 좌표는 모두 월드 타일이다. 격자는 (cx, cy) 를 중심으로 ±HALF.
class SimNav
{
public:
	static const int HALF = 44;
	static const int SIZE = HALF * 2 + 1;

	void Build(World& w, int cx, int cy);

	bool Inside(int x, int y) const
	{
		return x >= m_CX - HALF && x <= m_CX + HALF && y >= m_CY - HALF && y <= m_CY + HALF;
	}

	bool Blocked(int x, int y) const;

	// (x, y) 에서 가장 가까운 빈 타일. 반경 안에 없으면 false
	bool NearestFree(float x, float y, int* ox, int* oy) const;

	// 출발 다음 칸부터 도착 칸까지 순서대로 담는다 (Pack 한 월드 좌표). 막혀 있으면 false.
	bool FindPath(int sx, int sy, int tx, int ty, std::vector<int>& out);

	// 경로 한 칸을 int 하나로 — 월드 좌표 ±2048 까지. 격자와 무관해서 마을 사이 길도 같은 모양으로 담는다
	static int Pack(int x, int y) { return ((y + 2048) << 12) | (x + 2048); }

	static int UnpackX(int k) { return (k & 4095) - 2048; }

	static int UnpackY(int k) { return (k >> 12) - 2048; }

	int LastExpanded() const { return m_Expanded; }

private:
	// 격자 안 번호
	int Idx(int x, int y) const { return (y - m_CY + HALF) * SIZE + (x - m_CX + HALF); }

	int IdxX(int k) const { return k % SIZE - HALF + m_CX; }

	int IdxY(int k) const { return k / SIZE - HALF + m_CY; }

	int m_CX = 0, m_CY = 0;
	std::vector<unsigned char> m_Block;
	std::vector<float> m_G;
	std::vector<int> m_Parent;

	// 방문·닫힘 표시. 탐색마다 배열을 지우지 않고 세대 번호로 가른다.
	std::vector<int> m_Seen;
	std::vector<int> m_Closed;
	int m_Gen = 0;
	int m_Expanded = 0;
};
