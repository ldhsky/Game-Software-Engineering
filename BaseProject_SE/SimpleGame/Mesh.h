#pragma once

#include <string>
#include <vector>

// 절차적으로 만든 도형 덩어리를 정점 배열로 굳혀 두고 재사용한다.
// 처음 실행에서 한 번 만들어 파일로 저장하고, 다음 실행부터는 읽기만 한다.
struct MeshVertex
{
	float x, y;
	float r, g, b, a;
};

struct Mesh
{
	std::vector<MeshVertex> verts;
	float swayBase = 1e9f;	 // 이 높이 위쪽 정점만 바람에 흔들린다
};

// Renderer 와 같은 원시 도형을 제공하되 화면이 아니라 메시에 기록한다.
class MeshBuilder
{
public:
	explicit MeshBuilder(Mesh* target)
		: m_M(target)
	{
	}

	void Tri(float x0, float y0, float x1, float y1, float x2, float y2, float r, float g, float b,
			 float a = 1.f);
	void Quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, float r,
			  float g, float b, float a = 1.f);
	void Rect(float cx, float cy, float w, float h, float r, float g, float b, float a = 1.f);
	void Diamond(float cx, float cy, float w, float h, float r, float g, float b, float a = 1.f);
	void Ellipse(float cx, float cy, float rw, float rh, int segs, float r, float g, float b, float a = 1.f);
	void IsoBox(float sx, float sy, float hw, float hh, float height, float r, float g, float b,
				float a = 1.f);

private:
	void Push(float x, float y, float r, float g, float b, float a);

	Mesh* m_M;
};

// 이름으로 찾는 메시 보관소. 디스크 캐시를 직접 관리한다.
class MeshLibrary
{
public:
	// 캐시 파일이 있으면 읽고, 없거나 버전이 다르면 새로 만들어 저장한다.
	void LoadOrBuild(const char* cachePath);

	const Mesh* Find(const char* name) const;

	int Count() const { return (int)m_Names.size(); }

	bool LoadedFromCache() const { return m_FromCache; }

private:
	Mesh& New(const char* name);
	void BuildAll();
	bool ReadCache(const char* path);
	bool WriteCache(const char* path) const;

	std::vector<std::string> m_Names;
	std::vector<Mesh> m_Meshes;
	bool m_FromCache = false;
};
