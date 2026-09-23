#include "stdafx.h"
#include "Actor.h"

#include <cmath>
#include <cstring>

Actor::Actor(const char* name, int type) : m_Name(name), m_Type(type)
{
}

Actor::~Actor()
{
	// 자식은 소유물이다. 부모가 사라지면 함께 사라진다.
	for (size_t i = 0; i < m_Children.size(); ++i)
	{
		m_Children[i]->m_Parent = 0;
		delete m_Children[i];
	}

	m_Children.clear();
}

void Actor::AddChild(Actor* c)
{
	if (!c || c == this) return;

	c->Detach();
	c->m_Parent = this;
	m_Children.push_back(c);
}

void Actor::Detach()
{
	if (!m_Parent) return;

	std::vector<Actor*>& v = m_Parent->m_Children;
	for (size_t i = 0; i < v.size(); ++i)
	{
		if (v[i] != this) continue;

		v.erase(v.begin() + i);
		break;
	}

	m_Parent = 0;
}

Actor* Actor::Find(const char* name)
{
	if (name && strcmp(m_Name, name) == 0) return this;

	for (size_t i = 0; i < m_Children.size(); ++i)
	{
		Actor* f = m_Children[i]->Find(name);
		if (f) return f;
	}

	return 0;
}

void Actor::Kill()
{
	m_Dead = true;

	for (size_t i = 0; i < m_Children.size(); ++i) m_Children[i]->Kill();
}

void Actor::SetLocalPos(float x, float y, float z)
{
	m_LX = x;
	m_LY = y;
	m_LZ = z;
}

void Actor::SetLocalScale(float s)
{
	m_LScale = s;
}

void Actor::MoveLocal(float dx, float dy)
{
	m_LX += dx;
	m_LY += dy;
}

void Actor::ApplyTransform(float px, float py, float pz, float pscale)
{
	// 부모의 배율이 자식의 위치까지 늘린다 — 크기를 바꾸면 무리 전체가 함께 변한다
	m_WScale = pscale * m_LScale;
	m_WX = px + m_LX * pscale;
	m_WY = py + m_LY * pscale;
	m_WZ = pz + m_LZ * pscale;

	for (size_t i = 0; i < m_Children.size(); ++i)
		m_Children[i]->ApplyTransform(m_WX, m_WY, m_WZ, m_WScale);
}

void Actor::ComputeBounds()
{
	m_SubR = 0.f;
	m_SubPix = cullRadius;

	for (size_t i = 0; i < m_Children.size(); ++i)
	{
		Actor* c = m_Children[i];
		c->ComputeBounds();

		float dx = c->m_WX - m_WX;
		float dy = c->m_WY - m_WY;
		float d = sqrtf(dx * dx + dy * dy) + c->m_SubR;

		if (d > m_SubR) m_SubR = d;
		if (c->m_SubPix > m_SubPix) m_SubPix = c->m_SubPix;
	}
}
