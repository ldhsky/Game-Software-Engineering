#include "stdafx.h"
#include "SceneActors.h"

#include "Game.h"
#include "Iso.h"
#include "Mesh.h"
#include "Renderer.h"

#include <cstring>

/* ---------- 층 단위 액터 ---------- */

TerrainActor::TerrainActor() : Actor("terrain", AT_TERRAIN)
{
	layer = LAYER_TERRAIN;
	cullExempt = true;
}

void TerrainActor::OnDraw(const DrawContext& c)
{
	c.game->DrawTerrainPass();
}

DecalActor::DecalActor() : Actor("decals", AT_TERRAIN)
{
	layer = LAYER_DECAL;
	cullExempt = true;
}

void DecalActor::OnDraw(const DrawContext& c)
{
	c.game->DrawDecalPass();
}

OverlayActor::OverlayActor() : Actor("overlay", AT_EFFECT)
{
	layer = LAYER_OVERLAY;
	cullExempt = true;
}

void OverlayActor::OnDraw(const DrawContext& c)
{
	c.game->DrawMotes();
}

/* ---------- 소품 ---------- */

PropActor::PropActor(int tileX, int tileY, unsigned char obj)
	: Actor("prop", AT_PROP), m_TX(tileX), m_TY(tileY), m_Obj(obj)
{
	layer = LAYER_OBJECT;
	SetLocalPos((float)tileX, (float)tileY);

	// 집과 나무는 위로 크게 뻗으므로 화면 밖 판정을 넉넉히 준다
	cullRadius = 110.f;
}

void PropActor::OnDraw(const DrawContext& c)
{
	c.game->DrawObjectAt(m_TX, m_TY);
}

/* ---------- 셰이더 효과 ---------- */

EffectActor::EffectActor(int mode, float w, float h, float inten, float r, float g, float b, float a)
	: Actor("effect", AT_EFFECT), m_Mode(mode), m_W(w), m_H(h), m_Inten(inten), m_R(r), m_G(g),
	  m_B(b), m_A(a)
{
	layer = LAYER_OBJECT;
	cullRadius = w * 0.5f + 40.f;
}

void EffectActor::OnDraw(const DrawContext& c)
{
	float sx, sy;
	Iso::WorldToScreen(WorldX(), WorldY(), WorldZ(), &sx, &sy);
	sx -= c.camSX;
	sy -= c.camSY;

	float fade = 1.f - c.game->FogAt(WorldX(), WorldY());
	if (fade <= 0.f) return;

	float s = WorldScale();
	c.r->FxQuad(m_Mode, sx, sy + pixelOffsetY * s, m_W * s, m_H * s, 0.f, 0.f, 1.f, 1.f, seed,
				m_Inten, m_R, m_G, m_B, m_A * fade);
}

/* ---------- 독립 메시 ---------- */

MeshActor::MeshActor(const char* meshName, float scale) : Actor("mesh", AT_PROP), m_Mesh(meshName)
{
	layer = LAYER_OBJECT;
	cullRadius = 110.f;
	SetLocalScale(scale);
}

void MeshActor::OnDraw(const DrawContext& c)
{
	float sx, sy;
	Iso::WorldToScreen(WorldX(), WorldY(), WorldZ(), &sx, &sy);
	sx -= c.camSX;
	sy -= c.camSY;

	float mul, addR, addG, addB;
	c.game->MeshTintAt(WorldX(), WorldY(), sx, sy, &mul, &addR, &addG, &addB);

	// 3D 모델이 있으면 그쪽으로 — 레벨 출구 문은 돌기둥 대문, 모닥불 받침은 돌무더기
	if (m_Model == -2)
	{
		const char* name = m_Mesh;
		if (strcmp(m_Mesh, "gate") == 0) name = "gate_level";
		if (strcmp(m_Mesh, "rock") == 0) name = "rock_cluster";
		m_Model = c.r->FindModel(name);
	}

	if (m_Model >= 0)
	{
		c.r->DrawModel(m_Model, WorldX(), WorldY(), WorldZ(), 0.f, WorldScale() * 1.6f, mul, addR, addG, addB);
		return;
	}

	const Mesh* m = c.meshes->Find(m_Mesh);
	if (!m) return;

	c.r->DrawMesh(*m, sx, sy, mul, addR, addG, addB, 1.f, 0.f, WorldScale());
}

/* ---------- 인물 ---------- */

CharacterActor::CharacterActor(int kind, int index) : Actor("character", AT_CHARACTER), m_Kind(kind),
													  m_Index(index)
{
	layer = LAYER_OBJECT;
	cullRadius = 90.f;
}

void CharacterActor::OnUpdate(float dt)
{
	(void)dt;

	// 위치의 주인은 게임 로직이다. 액터는 그것을 따라간다.
	float x = 0.f, y = 0.f;

	if (m_Kind == CK_PLAYER)
		Game::Current()->PlayerPos(&x, &y);
	else if (m_Kind == CK_NPC)
		Game::Current()->NpcPos(m_Index, &x, &y);
	else
		Game::Current()->EnemyPos(m_Index, &x, &y);

	SetLocalPos(x, y);

	if (m_Kind == CK_ENEMY) visible = Game::Current()->EnemyVisible(m_Index);

	// 집 안에 들어간 주민은 그리지 않는다
	if (m_Kind == CK_NPC) visible = Game::Current()->NpcVisible(m_Index);
}

void CharacterActor::OnDraw(const DrawContext& c)
{
	if (m_Kind == CK_PLAYER)
		c.game->DrawPlayer();
	else if (m_Kind == CK_NPC)
		c.game->DrawNpc(m_Index);
	else
		c.game->DrawEnemy(m_Index);
}

/* ---------- 아이템 ---------- */

ItemActor::ItemActor(int index) : Actor("item", AT_ITEM), m_Index(index)
{
	layer = LAYER_OBJECT;
	cullRadius = 60.f;
}

void ItemActor::OnUpdate(float dt)
{
	(void)dt;

	float x = 0.f, y = 0.f;
	if (!Game::Current()->ItemPos(m_Index, &x, &y))
	{
		Kill();   // 주워 갔다
		return;
	}

	SetLocalPos(x, y);
}

void ItemActor::OnDraw(const DrawContext& c)
{
	c.game->DrawItemAt(m_Index);
}

/* ---------- 탄환 ---------- */

BulletActor::BulletActor(int index) : Actor("bullet", AT_EFFECT), m_Index(index)
{
	layer = LAYER_OBJECT;
	cullRadius = 60.f;
	depthBias = 0.02f;   // 같은 칸의 인물보다 앞에 보이게
}

void BulletActor::OnUpdate(float dt)
{
	(void)dt;

	float x = 0.f, y = 0.f;
	if (!Game::Current()->BulletPos(m_Index, &x, &y))
	{
		Kill();
		return;
	}

	SetLocalPos(x, y);
}

void BulletActor::OnDraw(const DrawContext& c)
{
	c.game->DrawBulletAt(m_Index);
}
