#pragma once

#include <vector>

#include "Actor.h"

// 배치된 액터의 계층을 들고 있으면서 갱신·컬링·정렬·그리기를 맡는다.
class Scene
{
public:
	Scene();
	~Scene();

	Actor* Root() { return m_Root; }

	// parent 가 없으면 뿌리에 붙인다. 소유권은 Scene 으로 넘어간다.
	Actor* Add(Actor* a, Actor* parent = 0);

	void Clear();

	// 변환을 갱신하고 살아 있는 액터를 갱신한 뒤 죽은 액터를 걷어낸다
	void Update(float dt);

	// 층별로 모아 LAYER_OBJECT 만 깊이 정렬해 그린다
	void Draw(const DrawContext& ctx);

	int ActorCount() const { return m_Count; }
	int DrawnCount() const { return m_Drawn; }

	// 서브트리째 잘려 나간 횟수 — 계층 컬링이 얼마나 일하는지 보는 값
	int CulledCount() const { return m_Culled; }

private:
	void UpdateTree(Actor* a, float dt);
	void Reap(Actor* a);
	void Collect(Actor* a, const DrawContext& ctx);

	Actor* m_Root;
	std::vector<Actor*> m_Bucket[LAYER_COUNT];
	int m_Count = 0;
	int m_Drawn = 0;
	int m_Culled = 0;
};
