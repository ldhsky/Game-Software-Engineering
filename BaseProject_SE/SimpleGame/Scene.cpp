#include "stdafx.h"
#include "Scene.h"

#include "Iso.h"
#include "Renderer.h"
#include "Profiler.h"

#include <algorithm>

Scene::Scene()
{
	m_Root = new Actor("root", AT_GROUP);
	m_Root->cullExempt = true;
	m_Root->layer = -1;
}

Scene::~Scene()
{
	delete m_Root;
}

Actor* Scene::Add(Actor* a, Actor* parent)
{
	if (!a) return 0;

	(parent ? parent : m_Root)->AddChild(a);
	return a;
}

void Scene::Clear()
{
	delete m_Root;

	m_Root = new Actor("root", AT_GROUP);
	m_Root->cullExempt = true;
	m_Root->layer = -1;
	m_Count = 0;
	m_Drawn = 0;
}

void Scene::UpdateTree(Actor* a, float dt)
{
	if (!a->active) return;

	++m_Count;
	a->OnUpdate(dt);

	// 갱신 중에 자식이 죽을 수 있으므로 복사본을 돌지 않고 인덱스로 훑는다
	for (size_t i = 0; i < a->m_Children.size(); ++i) UpdateTree(a->m_Children[i], dt);
}

// 죽은 액터를 자식째 지운다. 뒤에서부터 지워야 인덱스가 밀리지 않는다.
void Scene::Reap(Actor* a)
{
	for (size_t i = a->m_Children.size(); i-- > 0;)
	{
		Actor* c = a->m_Children[i];

		if (c->IsDead())
		{
			a->m_Children.erase(a->m_Children.begin() + i);
			c->m_Parent = 0;
			delete c;
			continue;
		}

		Reap(c);
	}
}

void Scene::Update(float dt)
{
	// OnUpdate 가 지역 좌표를 바꾼다. 변환 전파는 반드시 그 뒤에 와야 한다.
	// 순서가 반대면 월드 좌표가 한 프레임 늦고, 특히 이번 프레임에 생긴 액터
	// (총알·드롭 아이템·새 청크 그룹) 는 월드 좌표가 (0,0) 인 채로 컬링 판정을
	// 받아 통째로 잘려 나간다. 정렬 키 Depth() 도 0 이라 맨 뒤로 밀린다.
	m_Count = 0;
	UpdateTree(m_Root, dt);

	m_Root->ApplyTransform(0.f, 0.f, 0.f, 1.f);

	// 변환이 확정된 뒤에 경계를 모은다
	m_Root->ComputeBounds();

	Reap(m_Root);
}

void Scene::Collect(Actor* a, const DrawContext& ctx)
{
	if (!a->visible || a->IsDead()) return;

	bool draw = true;

	if (!a->cullExempt)
	{
		float sx, sy;
		Iso::WorldToScreen(a->WorldX(), a->WorldY(), a->WorldZ(), &sx, &sy);
		sx -= ctx.camSX;
		sy -= ctx.camSY;

		// 1) 서브트리 경계가 화면 밖이면 자식까지 통째로 버린다.
		//    청크 그룹 하나를 버리면 그 아래 소품 수백 개를 한 번에 건너뛴다.
		//
		// 월드의 원을 화면으로 옮기면 마름모가 된다. 반지름 R 타일이 만드는 화면 여유는
		//   x : |dx - dy| * (TILE_W/2) 의 최대값 = R * sqrt(2) * TILE_W/2
		//   y : |dx + dy| * (TILE_H/2) 의 최대값 = R * sqrt(2) * TILE_H/2
		// x 와 y 를 같은 값으로 잡으면 가로 여유가 1.41배 모자라 화면 가장자리에서
		// 그룹이 통째로 잘려 나간다. 소품이 사라지던 원인이 이것이었다.
		//
		// 여유를 딱 맞게 잡으면 안 된다. 16x16 블록 그룹의 대각 반지름은 11.3 타일이고
		// 필요 여유는 512px 인데 위 식이 내놓는 값은 511px 이다. 블록 모서리에 놓인
		// 소품이 경계에서 떨어져 나간다. SLACK 으로 덮는다 — 아껴서 얻을 게 없다.
		const float DIAG = 0.70711f;
		const float SLACK = 96.f;
		float pix = a->SubtreePixel();
		float subX = a->SubtreeRadius() * Iso::TILE_W * DIAG + pix + SLACK;
		float subY = a->SubtreeRadius() * Iso::TILE_H * DIAG + pix + SLACK;

		if (m_SubtreeCull &&
			(sx < -ctx.cullX - subX || sx > ctx.cullX + subX || sy < -ctx.cullY - subY ||
			 sy > ctx.cullY + subY))
		{
			++m_Culled;
			return;
		}

		// 2) 서브트리는 걸쳐 있어도 자신은 화면 밖일 수 있다
		float m = a->cullRadius;
		if (sx < -ctx.cullX - m || sx > ctx.cullX + m || sy < -ctx.cullY - m || sy > ctx.cullY + m)
			draw = false;
	}

	if (draw && a->layer >= 0 && a->layer < LAYER_COUNT) m_Bucket[a->layer].push_back(a);

	for (size_t i = 0; i < a->m_Children.size(); ++i) Collect(a->m_Children[i], ctx);
}

static bool ByDepth(const Actor* a, const Actor* b)
{
	return a->Depth() < b->Depth();
}

void Scene::Draw(const DrawContext& ctx)
{
	for (int i = 0; i < LAYER_COUNT; ++i) m_Bucket[i].clear();

	m_Culled = 0;

	{
		PROFILE_SCOPE(PROF_R_COLLECT);
		Collect(m_Root, ctx);
	}

	{
		// 뒤에서 앞으로 — 깊이가 큰 쪽이 화면 아래, 즉 더 앞이다
		PROFILE_SCOPE(PROF_R_SORT);
		// 같은 깊이끼리 순서가 프레임마다 바뀌지 않도록 안정 정렬 (반투명 빛무리가 겹칠 때)
		std::stable_sort(m_Bucket[LAYER_OBJECT].begin(), m_Bucket[LAYER_OBJECT].end(), ByDepth);
	}

	m_Drawn = 0;

	for (int i = 0; i < LAYER_COUNT; ++i) m_LayerDrawn[i] = 0;

	static const int LAYER_PROF[LAYER_COUNT] = { PROF_R_TERRAIN, PROF_R_DECALS, PROF_R_OBJECTS,
												 PROF_R_OVERLAY };

	for (int L = 0; L < LAYER_COUNT; ++L)
	{
		std::vector<Actor*>& v = m_Bucket[L];
		if (v.empty()) continue;

		PROFILE_SCOPE(LAYER_PROF[L]);

		// 깊이 — 지면·그림자는 가장 뒤, 화면 효과는 가장 앞. 소품·인물은 자기 발밑에 세운 판 (Renderer::SetBillboardAt)
		if (L != LAYER_OBJECT) ctx.r->SetDepth(L == LAYER_OVERLAY ? -0.99f : 0.998f);

		for (size_t i = 0; i < v.size(); ++i)
		{
			if (L == LAYER_OBJECT) ctx.r->SetBillboardAt(v[i]->WorldX(), v[i]->WorldY());

			v[i]->OnDraw(ctx);
			++m_Drawn;
			++m_LayerDrawn[L];
		}
	}

	Profiler& P = Profiler::Get();
	P.SetCount(CNT_ACTORS_TOTAL, m_Count);
	P.SetCount(CNT_ACTORS_DRAWN, m_Drawn);
	P.SetCount(CNT_SUBTREE_CULLED, m_Culled);
	P.SetCount(CNT_LAYER_OBJECTS, m_LayerDrawn[LAYER_OBJECT]);
}
