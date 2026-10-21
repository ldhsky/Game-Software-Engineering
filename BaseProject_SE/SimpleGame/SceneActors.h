#pragma once

#include "Actor.h"

// 화면에 놓이는 구체적인 액터들.
// 그리기 자체는 Game 이 가진 원시 함수를 부르되, 배치와 순서는 Scene 이 맡는다.

// 지면 전체. 한 액터가 보이는 타일을 모두 칠한다 — 타일마다 액터를 두면 감당이 안 된다.
class TerrainActor : public Actor
{
public:
	TerrainActor();
	void OnDraw(const DrawContext& c) override;
};

// 접지 그림자와 발자국. 지면 위, 물체 아래의 한 층.
class DecalActor : public Actor
{
public:
	DecalActor();
	void OnDraw(const DrawContext& c) override;
};

// 부유 입자처럼 화면 공간에서 도는 효과.
class OverlayActor : public Actor
{
public:
	OverlayActor();
	void OnDraw(const DrawContext& c) override;
};

// 타일 위의 소품 하나 (나무·바위·집·등불 …).
class PropActor : public Actor
{
public:
	PropActor(int tileX, int tileY, unsigned char obj);
	void OnDraw(const DrawContext& c) override;

	int TileX() const { return m_TX; }
	int TileY() const { return m_TY; }
	unsigned char Obj() const { return m_Obj; }

private:
	int m_TX, m_TY;
	unsigned char m_Obj;
};

// 셰이더로 그리는 효과. 불꽃이나 빛무리를 소품의 자식으로 달아 함께 움직이게 한다.
class EffectActor : public Actor
{
public:
	EffectActor(int mode, float w, float h, float inten, float r, float g, float b, float a);

	void OnDraw(const DrawContext& c) override;

	float pixelOffsetY = 0.f;   // 접지점에서 얼마나 띄울지
	float seed = 0.f;

private:
	int m_Mode;
	float m_W, m_H, m_Inten;
	float m_R, m_G, m_B, m_A;
};

// 타일과 무관하게 세우는 메시 (출구 문, 모닥불 받침 …).
class MeshActor : public Actor
{
public:
	MeshActor(const char* meshName, float scale = 1.f);
	void OnDraw(const DrawContext& c) override;

private:
	const char* m_Mesh;
	int m_Model = -2;	// 3D 모델 번호. -2 아직 찾지 않음, -1 없음 (예전 도형으로 그린다)
};

// 사람과 짐승. 위치는 게임 데이터에서 매 프레임 읽어 온다.
enum CharKind
{
	CK_PLAYER = 0,
	CK_NPC,
	CK_ENEMY
};

class CharacterActor : public Actor
{
public:
	CharacterActor(int kind, int index);

	void OnUpdate(float dt) override;
	void OnDraw(const DrawContext& c) override;

private:
	int m_Kind;
	int m_Index;
};

// 날아가는 탄환. 다 날면 스스로 죽는다.
class BulletActor : public Actor
{
public:
	explicit BulletActor(int index);

	void OnUpdate(float dt) override;
	void OnDraw(const DrawContext& c) override;

private:
	int m_Index;
};

// 바닥에 떨어진 아이템.
class ItemActor : public Actor
{
public:
	explicit ItemActor(int index);

	void OnUpdate(float dt) override;
	void OnDraw(const DrawContext& c) override;

private:
	int m_Index;
};
