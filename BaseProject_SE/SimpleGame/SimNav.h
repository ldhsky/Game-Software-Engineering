#pragma once

#include <vector>

class World;

// 마을 주변의 정적 통행 격자와 A* 길찾기.
// 지형은 시작할 때 한 번만 굽는다. 건물·울타리·물은 움직이지 않는다.
class SimNav
{
public:
	static const int HALF = 44;
	static const int SIZE = HALF * 2 + 1;

	void Build(World& w);

	bool Inside(int x, int y) const { return x >= -HALF && x <= HALF && y >= -HALF && y <= HALF; }

	bool Blocked(int x, int y) const;

	// (x, y) 에서 가장 가까운 빈 타일. 반경 안에 없으면 false
	bool NearestFree(float x, float y, int* ox, int* oy) const;

	// 출발 다음 칸부터 도착 칸까지 순서대로 담는다. 막혀 있으면 false.
	bool FindPath(int sx, int sy, int tx, int ty, std::vector<int>& out);

	static int Pack(int x, int y) { return (y + HALF) * SIZE + (x + HALF); }

	static int UnpackX(int k) { return k % SIZE - HALF; }

	static int UnpackY(int k) { return k / SIZE - HALF; }

	int LastExpanded() const { return m_Expanded; }

private:
	std::vector<unsigned char> m_Block;
	std::vector<float> m_G;
	std::vector<int> m_Parent;

	// 방문·닫힘 표시. 탐색마다 배열을 지우지 않고 세대 번호로 가른다.
	std::vector<int> m_Seen;
	std::vector<int> m_Closed;
	int m_Gen = 0;
	int m_Expanded = 0;
};
