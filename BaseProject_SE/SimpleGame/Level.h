#pragma once

#include <vector>

#include "World.h"	 // Ground / Obj 열거형을 함께 쓴다

// 첫 레벨용 유한 맵. 무작위로 만들되 걸어서 닿지 못하는 곳이 남지 않도록 보정한다.
const int LEVEL_W = 116;
const int LEVEL_H = 116;

struct SpawnPoint
{
	int x, y;
	int tag;   // 0 적, 1 아이템, 2 상자
};

class Level
{
public:
	void Generate(unsigned int seed);

	unsigned char G(int x, int y) const;
	unsigned char O(int x, int y) const;
	unsigned char V(int x, int y) const;
	bool Blocked(int x, int y) const;

	void Clear(int x, int y);	// 오브젝트 제거 (아이템을 주웠을 때 등)

	int SpawnX() const { return m_SpawnX; }

	int SpawnY() const { return m_SpawnY; }

	int ExitX() const { return m_ExitX; }

	int ExitY() const { return m_ExitY; }

	int RegionCount() const { return m_RegionCount; }

	int RepairedCells() const { return m_Repaired; }

	const std::vector<SpawnPoint>& Spawns() const { return m_Spawns; }

private:
	unsigned int Rnd();
	int RndInt(int lo, int hi);
	float Rnd01();

	void CarveDisc(int cx, int cy, int r, unsigned char ground);
	void CarveLine(int x0, int y0, int x1, int y1, int half, unsigned char ground);
	int LabelRegions(std::vector<int>* label);	 // 연결 성분 개수를 세고 가장 큰 성분 번호를 돌려준다
	void EnsureConnected();

	unsigned char m_G[LEVEL_W * LEVEL_H];
	unsigned char m_O[LEVEL_W * LEVEL_H];
	unsigned char m_V[LEVEL_W * LEVEL_H];

	std::vector<SpawnPoint> m_Spawns;
	int m_SpawnX = LEVEL_W / 2;
	int m_SpawnY = LEVEL_H / 2;
	int m_ExitX = 0;
	int m_ExitY = 0;
	int m_RegionCount = 0;
	int m_Repaired = 0;
	unsigned int m_Seed = 1;
};
