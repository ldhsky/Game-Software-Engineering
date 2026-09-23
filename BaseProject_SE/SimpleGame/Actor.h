#pragma once

#include <vector>

class Renderer;
class Game;
class MeshLibrary;

// 화면에 놓이는 모든 것은 Actor 다. 지형도, 소품도, 인물도, 효과도.
// 배치와 그리기 순서는 Scene 이 계층을 훑으며 결정한다.

// 그리는 순서의 큰 단계. 같은 층 안에서 LAYER_OBJECT 만 깊이로 정렬한다.
enum ActorLayer
{
	LAYER_TERRAIN = 0,   // 지면. 평면이라 정렬이 필요 없다
	LAYER_DECAL,         // 그림자·발자국. 지면 위, 물체 아래
	LAYER_OBJECT,        // 소품·인물·아이템. 깊이 정렬 대상
	LAYER_OVERLAY,       // 부유 입자 등 화면 공간 효과
	LAYER_COUNT
};

enum ActorType
{
	AT_GENERIC = 0,
	AT_TERRAIN,
	AT_GROUP,
	AT_PROP,
	AT_ITEM,
	AT_CHARACTER,
	AT_EFFECT
};

struct DrawContext
{
	Renderer* r;
	Game* game;
	const MeshLibrary* meshes;

	float camSX, camSY;   // 카메라의 화면 오프셋
	float cullX, cullY;   // 화면 밖 판정 경계
	float time;
};

class Actor
{
public:
	Actor(const char* name = "actor", int type = AT_GENERIC);
	virtual ~Actor();

	/* 계층 */
	void AddChild(Actor* c);
	void Detach();
	Actor* Parent() const { return m_Parent; }
	const std::vector<Actor*>& Children() const { return m_Children; }
	Actor* Find(const char* name);
	void Kill();   // 자신과 자식 전부 다음 정리 때 제거

	/* 지역 변환 — 월드 값은 부모로부터 누적된다 */
	void SetLocalPos(float x, float y, float z = 0.f);
	void SetLocalScale(float s);
	void MoveLocal(float dx, float dy);

	float LocalX() const { return m_LX; }
	float LocalY() const { return m_LY; }
	float LocalZ() const { return m_LZ; }

	float WorldX() const { return m_WX; }
	float WorldY() const { return m_WY; }
	float WorldZ() const { return m_WZ; }
	float WorldScale() const { return m_WScale; }

	// 부모 값을 받아 자신과 자식의 월드 변환을 갱신한다
	void ApplyTransform(float px, float py, float pz, float pscale);

	// 자식까지 감싸는 경계를 아래에서 위로 모은다.
	// 그룹 하나가 화면 밖이면 그 아래 전부를 한 번에 버릴 수 있다.
	void ComputeBounds();

	float SubtreeRadius() const { return m_SubR; }    // 타일 단위
	float SubtreePixel() const { return m_SubPix; }   // 화면 픽셀 여유

	/* 갱신과 그리기 — 파생 클래스가 채운다 */
	virtual void OnUpdate(float dt) { (void)dt; }
	virtual void OnDraw(const DrawContext& c) { (void)c; }

	// 화가 알고리즘 정렬 키. 같은 칸에서 순서를 고정하고 싶을 때 bias 를 쓴다
	float Depth() const { return m_WX + m_WY + depthBias; }

	const char* Name() const { return m_Name; }
	int Type() const { return m_Type; }
	bool IsDead() const { return m_Dead; }

	bool visible = true;
	bool active = true;
	bool cullExempt = false;   // 지형처럼 화면 전체를 덮는 액터
	int layer = LAYER_OBJECT;
	float depthBias = 0.f;
	float cullRadius = 72.f;

private:
	friend class Scene;

	Actor* m_Parent = 0;
	std::vector<Actor*> m_Children;

	const char* m_Name;
	int m_Type;
	bool m_Dead = false;

	float m_SubR = 0.f, m_SubPix = 0.f;

	float m_LX = 0.f, m_LY = 0.f, m_LZ = 0.f, m_LScale = 1.f;
	float m_WX = 0.f, m_WY = 0.f, m_WZ = 0.f, m_WScale = 1.f;
};
