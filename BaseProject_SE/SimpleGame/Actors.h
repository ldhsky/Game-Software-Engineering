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

	// 마을 모드 재배치. 쓰러진 짐승은 플레이어 눈 밖, 마을 사이 다른 곳에서 곧 다시 태어난다.
	void Recycle(World& w, float px, float py, float dt);

	// 이 반경 밖의 짐승은 움직이지 않는다 (마을 모드). 아무도 보지 않는 곳까지 굴릴 까닭이 없다
	// 안개 낀 밤 — 사나운 짐승이 더 멀리서 알아채고 대든다 (배율)
	void SetSight(float k) { m_Sight = k; }

	void SetFocus(float x, float y, float radius)
	{
		m_FX = x;
		m_FY = y;
		m_FR = radius;
	}

	Beast* Mutable(int i) { return &m_B[i]; }

	const Beast& At(int i) const { return m_B[i]; }

	static const int MAX_BEASTS = 220;

	int Count() const { return m_N; }

	int AliveCount() const;

	int HostileAlive() const;

private:
	void Spawn(Beast& b, World& w, float px, float py, float avoidR);
	float Rnd();

	// 마을 사이 땅에 상주하는 수 (docs/WORLD.md 마을 절)
	static const int ROAM_BEASTS = 200;
	Beast m_B[MAX_BEASTS];
	int m_N = 0;
	float m_FX = 0.f, m_FY = 0.f, m_FR = 0.f;
	float m_Sight = 1.f;
	unsigned int m_Seed = 20260909u;
	bool m_Roam = true;
	float m_KeepOut = 0.f;	 // 먹잇감이 없을 때 들어가지 않는 반지름. 마을 울타리
};
