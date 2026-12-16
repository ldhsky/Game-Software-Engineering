#include "stdafx.h"
#include "Mesh.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <iostream>

// 캐시 형식이 바뀌거나 모델을 고치면 이 값을 올린다. 옛 캐시는 자동으로 버려진다.
static const unsigned int CACHE_MAGIC = 0x434D5347;	  // 'GSMC'
static const unsigned int CACHE_VERSION = 3;

void MeshBuilder::Push(float x, float y, float r, float g, float b, float a)
{
	MeshVertex v;
	v.x = x;
	v.y = y;
	v.r = r;
	v.g = g;
	v.b = b;
	v.a = a;
	m_M->verts.push_back(v);
}

void MeshBuilder::Tri(float x0, float y0, float x1, float y1, float x2, float y2, float r, float g, float b,
					  float a)
{
	Push(x0, y0, r, g, b, a);
	Push(x1, y1, r, g, b, a);
	Push(x2, y2, r, g, b, a);
}

void MeshBuilder::Quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3,
					   float r, float g, float b, float a)
{
	Tri(x0, y0, x1, y1, x2, y2, r, g, b, a);
	Tri(x0, y0, x2, y2, x3, y3, r, g, b, a);
}

void MeshBuilder::Rect(float cx, float cy, float w, float h, float r, float g, float b, float a)
{
	float hw = w * 0.5f;
	float hh = h * 0.5f;
	Quad(cx - hw, cy - hh, cx - hw, cy + hh, cx + hw, cy + hh, cx + hw, cy - hh, r, g, b, a);
}

void MeshBuilder::Diamond(float cx, float cy, float w, float h, float r, float g, float b, float a)
{
	float hw = w * 0.5f;
	float hh = h * 0.5f;
	Quad(cx, cy - hh, cx - hw, cy, cx, cy + hh, cx + hw, cy, r, g, b, a);
}

void MeshBuilder::Ellipse(float cx, float cy, float rw, float rh, int segs, float r, float g, float b,
						  float a)
{
	if (segs < 6) segs = 6;

	float px = cx + rw;
	float py = cy;

	for (int i = 1; i <= segs; ++i)
	{
		float t = 6.2831853f * i / segs;
		float x = cx + cosf(t) * rw;
		float y = cy + sinf(t) * rh;
		Tri(cx, cy, px, py, x, y, r, g, b, a);
		px = x;
		py = y;
	}
}

void MeshBuilder::IsoBox(float sx, float sy, float hw, float hh, float height, float r, float g, float b,
						 float a)
{
	Quad(sx - hw, sy, sx, sy - hh, sx, sy - hh + height, sx - hw, sy + height, r * 0.52f, g * 0.52f,
		 b * 0.56f, a);
	Quad(sx, sy - hh, sx + hw, sy, sx + hw, sy + height, sx, sy - hh + height, r * 0.76f, g * 0.76f,
		 b * 0.79f, a);
	Diamond(sx, sy + height, hw * 2.f, hh * 2.f, r, g, b, a);
}

/* ---------- 보관소 ---------- */

Mesh& MeshLibrary::New(const char* name)
{
	m_Names.push_back(name);
	m_Meshes.push_back(Mesh());
	return m_Meshes.back();
}

const Mesh* MeshLibrary::Find(const char* name) const
{
	for (size_t i = 0; i < m_Names.size(); ++i)
		if (m_Names[i] == name) return &m_Meshes[i];

	return 0;
}

void MeshLibrary::LoadOrBuild(const char* cachePath)
{
	if (ReadCache(cachePath))
	{
		m_FromCache = true;
		std::cout << "모델 캐시 로드: " << Count() << "개\n";
		return;
	}

	BuildAll();
	m_FromCache = false;

	if (WriteCache(cachePath))
		std::cout << "모델 " << Count() << "개를 만들어 캐시에 저장했습니다.\n";
	else
		std::cout << "모델 캐시 저장 실패 (메모리에만 유지)\n";
}

bool MeshLibrary::ReadCache(const char* path)
{
	FILE* f = 0;
	if (fopen_s(&f, path, "rb") != 0 || !f) return false;

	unsigned int magic = 0;
	unsigned int version = 0;
	unsigned int count = 0;
	bool ok = fread(&magic, 4, 1, f) == 1 && fread(&version, 4, 1, f) == 1 && fread(&count, 4, 1, f) == 1;

	if (!ok || magic != CACHE_MAGIC || version != CACHE_VERSION || count > 4096)
	{
		fclose(f);
		return false;
	}

	m_Names.clear();
	m_Meshes.clear();

	for (unsigned int i = 0; i < count; ++i)
	{
		unsigned char len = 0;

		if (fread(&len, 1, 1, f) != 1)
		{
			fclose(f);
			return false;
		}

		char name[256] = { 0 };

		if (len && fread(name, 1, len, f) != len)
		{
			fclose(f);
			return false;
		}

		unsigned int vc = 0;
		float sway = 0.f;

		if (fread(&vc, 4, 1, f) != 1 || fread(&sway, 4, 1, f) != 1 || vc > 200000)
		{
			fclose(f);
			return false;
		}

		Mesh& m = New(name);
		m.swayBase = sway;
		m.verts.resize(vc);

		if (vc && fread(m.verts.data(), sizeof(MeshVertex), vc, f) != vc)
		{
			fclose(f);
			m_Names.clear();
			m_Meshes.clear();
			return false;
		}
	}

	fclose(f);
	return !m_Meshes.empty();
}

bool MeshLibrary::WriteCache(const char* path) const
{
	CreateDirectoryA("Cache", NULL);

	FILE* f = 0;
	if (fopen_s(&f, path, "wb") != 0 || !f) return false;

	unsigned int count = (unsigned int)m_Meshes.size();
	fwrite(&CACHE_MAGIC, 4, 1, f);
	fwrite(&CACHE_VERSION, 4, 1, f);
	fwrite(&count, 4, 1, f);

	for (size_t i = 0; i < m_Meshes.size(); ++i)
	{
		unsigned char len = (unsigned char)m_Names[i].size();
		fwrite(&len, 1, 1, f);
		fwrite(m_Names[i].c_str(), 1, len, f);

		unsigned int vc = (unsigned int)m_Meshes[i].verts.size();
		fwrite(&vc, 4, 1, f);
		fwrite(&m_Meshes[i].swayBase, 4, 1, f);

		if (vc) fwrite(m_Meshes[i].verts.data(), sizeof(MeshVertex), vc, f);
	}

	fclose(f);
	return true;
}

/* ---------- 모델 정의 ---------- */

void MeshLibrary::BuildAll()
{
	m_Names.clear();
	m_Meshes.clear();

	// 활엽수 — 몸통 위에 잎덩이 네 개
	{
		Mesh& m = New("tree");
		m.swayBase = 26.f;
		MeshBuilder b(&m);
		b.IsoBox(0.f, 0.f, 4.2f, 2.1f, 28.f, 0.104f, 0.072f, 0.056f);
		b.Ellipse(0.f, 42.f, 31.f, 19.f, 10, 0.055f, 0.103f, 0.075f);
		b.Ellipse(-13.f, 51.f, 17.f, 12.f, 8, 0.064f, 0.121f, 0.088f);
		b.Ellipse(13.f, 53.f, 16.f, 12.f, 8, 0.070f, 0.132f, 0.094f);
		b.Ellipse(0.f, 60.f, 21.f, 15.f, 9, 0.085f, 0.161f, 0.109f);
		b.Ellipse(-4.f, 67.f, 12.f, 8.5f, 8, 0.105f, 0.198f, 0.128f);
	}

	// 침엽수 — 원뿔 다섯 단
	{
		Mesh& m = New("pine");
		m.swayBase = 16.f;
		MeshBuilder b(&m);
		b.IsoBox(0.f, 0.f, 3.2f, 1.6f, 15.f, 0.092f, 0.066f, 0.052f);

		for (int i = 0; i < 5; ++i)
		{
			float w = 48.f - i * 9.f;
			float y = 14.f + i * 14.f;
			float f = 1.f + i * 0.13f;
			b.Tri(-w * 0.5f, y, w * 0.5f, y, 0.f, y + 25.f, 0.050f * f, 0.100f * f, 0.080f * f);
			b.Tri(-w * 0.32f, y + 3.f, -w * 0.05f, y + 3.f, -w * 0.2f, y + 16.f, 0.065f * f, 0.130f * f,
				  0.098f * f);
		}
	}

	// 바위
	{
		Mesh& m = New("rock");
		MeshBuilder b(&m);
		b.Ellipse(-3.f, 6.f, 14.f, 10.f, 9, 0.156f, 0.160f, 0.164f);
		b.Ellipse(-5.f, 10.f, 8.5f, 4.5f, 8, 0.203f, 0.208f, 0.213f);
		b.Ellipse(8.f, 2.f, 6.f, 4.f, 7, 0.172f, 0.176f, 0.180f);
	}

	{
		Mesh& m = New("stump");
		MeshBuilder b(&m);
		b.IsoBox(0.f, 0.f, 12.f, 6.f, 9.f, 0.134f, 0.098f, 0.072f);
		b.Ellipse(0.f, 9.f, 7.f, 3.5f, 9, 0.188f, 0.137f, 0.097f);
	}

	{
		Mesh& m = New("crate");
		MeshBuilder b(&m);
		b.IsoBox(0.f, 0.f, 11.f, 5.5f, 14.f, 0.152f, 0.118f, 0.086f);
		b.Quad(-11.f, 7.f, 0.f, 1.5f, 0.f, 4.f, -11.f, 9.5f, 0.061f, 0.047f, 0.034f);
	}

	{
		Mesh& m = New("fence");
		MeshBuilder b(&m);
		b.Quad(-30.f, 3.f, -30.f, 8.f, 30.f, 8.f, 30.f, 3.f, 0.172f, 0.146f, 0.116f);
		b.Quad(-30.f, 11.f, -30.f, 15.f, 30.f, 15.f, 30.f, 11.f, 0.151f, 0.128f, 0.102f);
		b.IsoBox(-26.f, 0.f, 2.6f, 1.3f, 19.f, 0.189f, 0.161f, 0.128f);
		b.IsoBox(26.f, 0.f, 2.6f, 1.3f, 19.f, 0.189f, 0.161f, 0.128f);
	}

	// 우물 — 두레박 기둥과 지붕
	{
		Mesh& m = New("well");
		MeshBuilder b(&m);
		b.IsoBox(0.f, 0.f, 19.f, 9.5f, 16.f, 0.204f, 0.198f, 0.190f);

		for (int i = 0; i < 6; ++i)
		{
			float a = 6.2831853f * i / 6.f;
			b.Ellipse(cosf(a) * 15.f, 8.f + sinf(a) * 7.f, 3.4f, 2.2f, 6, 0.245f, 0.238f, 0.228f);
		}

		b.Diamond(0.f, 16.f, 27.f, 13.5f, 0.024f, 0.036f, 0.050f);
		b.IsoBox(-15.f, 0.f, 2.2f, 1.1f, 42.f, 0.143f, 0.139f, 0.133f);
		b.IsoBox(15.f, 0.f, 2.2f, 1.1f, 42.f, 0.143f, 0.139f, 0.133f);

		for (int i = 0; i < 4; ++i)
			b.Diamond(0.f, 46.f + i * 2.6f, 50.f - i * 9.f, 23.f - i * 4.f, 0.158f * (1.f + i * 0.1f),
					  0.084f * (1.f + i * 0.1f), 0.066f * (1.f + i * 0.1f));
	}

	// 등불 기둥 (불빛은 셰이더로 따로 그린다)
	{
		Mesh& m = New("lamp");
		MeshBuilder b(&m);
		b.IsoBox(0.f, 0.f, 2.6f, 1.3f, 48.f, 0.128f, 0.120f, 0.114f);
		b.Quad(-1.f, 46.f, 9.f, 50.f, 9.f, 48.f, -1.f, 44.f, 0.128f, 0.120f, 0.114f);
	}

	// 유적 — 무너진 석판
	{
		Mesh& m = New("ruin");
		MeshBuilder b(&m);
		b.Quad(-24.f, -2.f, -27.f, 7.f, -3.f, 15.f, 3.f, 4.f, 0.166f, 0.162f, 0.156f);
		b.IsoBox(11.f, 2.f, 8.f, 4.f, 22.f, 0.156f, 0.152f, 0.147f);
		b.Quad(-14.f, 6.f, -16.f, 12.f, -6.f, 16.f, -4.f, 10.f, 0.191f, 0.186f, 0.179f);
	}

	// 집 — 기초·회벽·목골조·지붕
	{
		Mesh& m = New("house");
		MeshBuilder b(&m);
		const float HW = 32.f;
		const float HH = 16.f;
		b.IsoBox(0.f, 0.f, HW, HH, 9.f, 0.166f, 0.160f, 0.152f);

		float y0 = 9.f;
		float y1 = 38.f;
		b.Quad(-HW, y0, 0.f, -HH + y0, 0.f, -HH + y1, -HW, y1, 0.157f, 0.148f, 0.138f);
		b.Quad(0.f, -HH + y0, HW, y0, HW, y1, 0.f, -HH + y1, 0.262f, 0.246f, 0.216f);

		for (int i = 0; i <= 3; ++i)
		{
			float u = i / 3.f;
			float bx = -HW + HW * u;
			float by = y0 + (-HH) * u;
			b.Quad(bx, by, bx + 2.6f, by, bx + 2.6f, by + (y1 - y0), bx, by + (y1 - y0), 0.112f, 0.082f,
				   0.062f);

			float cx2 = HW * u;
			float cy2 = -HH + y0 + HH * u;
			b.Quad(cx2, cy2, cx2 + 2.6f, cy2, cx2 + 2.6f, cy2 + (y1 - y0), cx2, cy2 + (y1 - y0), 0.140f,
				   0.102f, 0.077f);
		}

		b.Quad(-HW, y0 + 15.f, 0.f, -HH + y0 + 15.f, 0.f, -HH + y0 + 18.f, -HW, y0 + 18.f, 0.101f, 0.074f,
			   0.056f);
		b.Quad(0.f, -HH + y0 + 15.f, HW, y0 + 15.f, HW, y0 + 18.f, 0.f, -HH + y0 + 18.f, 0.129f, 0.094f,
			   0.071f);
		b.Quad(4.f, -HH + y0 + 2.f, 6.6f, -HH + y0 + 2.f, HW - 4.f, y1 - 4.f, HW - 6.6f, y1 - 4.f, 0.123f,
			   0.090f, 0.068f);

		// 문
		b.Quad(12.f, y0 + 6.f, 24.f, y0 + 12.f, 24.f, y0 + 30.f, 12.f, y0 + 24.f, 0.128f, 0.094f, 0.070f);
		b.Ellipse(22.f, y0 + 20.f, 1.4f, 1.4f, 6, 0.42f, 0.34f, 0.16f);

		// 이엉 지붕
		const int ROWS = 7;

		for (int i = 0; i < ROWS; ++i)
		{
			float u0 = i / (float)ROWS;
			float u1 = (i + 1) / (float)ROWS;
			float k = 0.82f + i * 0.05f;
			float ax0 = -HW + HW * u0;
			float ay0 = y1 + 22.f * u0;
			float ax1 = -HW + HW * u1;
			float ay1 = y1 + 22.f * u1;
			b.Quad(ax0, ay0, ax1, ay1, ax1, ay1 - 15.f, ax0, ay0 - 15.f, 0.196f * k * 0.72f,
				   0.104f * k * 0.72f, 0.084f * k * 0.76f);

			float bx0 = HW - HW * u0;
			float by0 = y1 + 22.f * u0;
			float bx1 = HW - HW * u1;
			float by1 = y1 + 22.f * u1;
			b.Quad(bx0, by0, bx1, by1, bx1, by1 - 15.f, bx0, by0 - 15.f, 0.196f * k, 0.104f * k, 0.084f * k);
		}

		b.Quad(-3.f, y1 + 20.f, 3.f, y1 + 20.f, 3.f, y1 + 24.f, -3.f, y1 + 24.f, 0.265f, 0.140f, 0.109f);
		b.IsoBox(16.f, y1 + 14.f, 6.f, 3.f, 14.f, 0.183f, 0.176f, 0.167f);
	}

	// 아이템 — 물약, 동전, 장부 조각
	{
		Mesh& m = New("item_potion");
		MeshBuilder b(&m);
		b.Ellipse(0.f, 7.f, 5.5f, 7.f, 10, 0.30f, 0.12f, 0.14f);
		b.Ellipse(-1.5f, 9.f, 2.0f, 2.6f, 7, 0.62f, 0.26f, 0.28f);
		b.Rect(0.f, 15.f, 4.f, 5.f, 0.22f, 0.20f, 0.18f);
		b.Rect(0.f, 18.f, 6.f, 2.4f, 0.16f, 0.14f, 0.12f);
	}

	{
		Mesh& m = New("item_coin");
		MeshBuilder b(&m);
		b.Ellipse(0.f, 6.f, 5.f, 6.f, 10, 0.52f, 0.40f, 0.14f);
		b.Ellipse(0.f, 6.f, 2.6f, 3.2f, 8, 0.78f, 0.62f, 0.24f);
	}

	{
		Mesh& m = New("item_shard");
		MeshBuilder b(&m);
		b.Quad(-4.f, 2.f, -3.f, 14.f, 5.f, 13.f, 4.f, 1.f, 0.46f, 0.42f, 0.36f);
		b.Quad(-3.f, 5.f, -2.6f, 12.f, 3.f, 11.6f, 2.6f, 4.6f, 0.20f, 0.18f, 0.16f);
	}

	// 경험치 구슬 (빛은 셰이더로 덧그린다)
	{
		Mesh& m = New("orb_xp");
		MeshBuilder b(&m);
		b.Ellipse(0.f, 7.f, 4.2f, 4.6f, 9, 0.22f, 0.52f, 0.62f);
		b.Ellipse(-1.f, 8.5f, 1.8f, 1.9f, 7, 0.60f, 0.92f, 1.00f);
	}

	// 레벨 출구 — 돌문
	{
		Mesh& m = New("gate");
		MeshBuilder b(&m);
		b.IsoBox(-20.f, 0.f, 6.f, 3.f, 56.f, 0.196f, 0.190f, 0.184f);
		b.IsoBox(20.f, 0.f, 6.f, 3.f, 56.f, 0.196f, 0.190f, 0.184f);
		b.Quad(-26.f, 54.f, -26.f, 64.f, 26.f, 64.f, 26.f, 54.f, 0.174f, 0.168f, 0.162f);
	}

	// 상자
	{
		Mesh& m = New("chest");
		MeshBuilder b(&m);
		b.IsoBox(0.f, 0.f, 13.f, 6.5f, 12.f, 0.148f, 0.104f, 0.066f);
		b.Diamond(0.f, 14.f, 26.f, 13.f, 0.196f, 0.138f, 0.088f);
		b.Rect(0.f, 8.f, 5.f, 6.f, 0.52f, 0.42f, 0.18f);
	}
}
