#pragma once

#include <vector>

#include "Level.h"	 // SpawnPoint

class World;

struct Beast
{
	float x, y;
	float vx, vy;
	float timer, walk;
	int kind;
	int state;	 // 0 배회 1 접근 2 도주
	bool moving;

	// 전투 — 첫 레벨에서만 쓴다
	int hp, maxHp;
	int xp;
	float hurt;	  // 피격 점멸 남은 시간
	float atkCd;
	bool alive;
	bool hostile;
};

// 플레이어 주변에 상주하는 야생 짐승. 멀어지면 재배치된다.
class Beasts
{
public:
	void Init(World& w, float px, float py);

	// 레벨 배치표로 적을 세운다. 이 모드에서는 자동 재배치를 하지 않는다.
	void InitLevel(const std::vector<SpawnPoint>& spawns, unsigned int seed);

	void Update(float dt, World& w, float px, float py);

	// 레벨 모드 갱신 — 지형은 Level 이 판정하므로 통행 가능 여부를 함수로 받는다
	typedef bool (*BlockFn)(void* ctx, int x, int y);
	void UpdateLevel(float dt, BlockFn blocked, void* ctx, float px, float py);

	Beast* Mutable(int i) { return &m_B[i]; }

	int AliveCount() const;

	int Count() const { return m_N; }

	const Beast& At(int i) const { return m_B[i]; }

private:
	void Spawn(Beast& b, World& w, float px, float py);
	float Rnd();

	static const int MAX_BEASTS = 72;
	Beast m_B[MAX_BEASTS];
	int m_N = 0;
	unsigned int m_Seed = 20260909u;
	bool m_Roam = true;
};
