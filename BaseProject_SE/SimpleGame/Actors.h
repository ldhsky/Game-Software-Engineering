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

	int hp, maxHp;
	int xp;
	float hurt;	  // 피격 점멸 남은 시간
	float atkCd;
	bool alive;
	bool hostile;

	int prey;	  // 노리는 대상. -1 플레이어, 0 이상 주민, -2 없음
	float dead;	  // 쓰러진 뒤 흐른 시간. 마을 모드에서 다시 태어나는 데 쓴다
};

// 사나운 짐승과 순한 짐승. 마을 모드에서는 숲에 상주하며 다시 태어나고,
// 레벨 모드에서는 배치표대로 한 번만 선다.
class Beasts
{
public:
	// 사냥감 조회 — range 안에서 가장 가까운 대상을 찾으면 true. id: -1 플레이어, 0 이상 주민
	typedef bool (*PreyFn)(void* ctx, float x, float y, float range, float* tx, float* ty, int* id);

	// 통행 판정
	typedef bool (*BlockFn)(void* ctx, int x, int y);

	void Init(World& w, float px, float py);

	void InitLevel(const std::vector<SpawnPoint>& spawns, unsigned int seed);

	void Update(float dt, BlockFn blocked, void* bctx, PreyFn prey, void* pctx);

	// 마을 모드 재배치. 쓰러진 지 오래됐거나 너무 멀어진 짐승을 숲에 다시 세운다.
	void Recycle(World& w, float px, float py, float dt);

	Beast* Mutable(int i) { return &m_B[i]; }

	const Beast& At(int i) const { return m_B[i]; }

	int Count() const { return m_N; }

	int AliveCount() const;

	int HostileAlive() const;

private:
	void Spawn(Beast& b, World& w, float px, float py);
	float Rnd();

	static const int MAX_BEASTS = 96;
	Beast m_B[MAX_BEASTS];
	int m_N = 0;
	unsigned int m_Seed = 20260909u;
	bool m_Roam = true;
	float m_KeepOut = 0.f;	 // 먹잇감이 없을 때 들어가지 않는 반지름. 마을 울타리
};
