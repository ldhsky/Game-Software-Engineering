#pragma once

#include <string>
#include <vector>

#include "Dependencies\glew.h"

// 렌더 큐. 제출 순서가 아니라 큐 순서로 그린다.
// 도형과 효과와 글자가 섞여도 배치를 비우지 않으므로 드로우콜이 큐 개수만큼만 나간다.
enum RenderQueue
{
	RQ_GROUND = 0,   // 지면과 물
	RQ_MAIN,         // 그림자·소품·인물·빛무리
	RQ_UI,           // HUD — 월드 효과 위에 올라와야 한다
	RQ_COUNT
};

// 배칭 렌더러 + 후처리.
// 좌표는 화면 픽셀, 원점은 창 중앙, +y 위쪽.
class Renderer
{
public:
	Renderer(int windowSizeX, int windowSizeY);
	~Renderer();

	bool IsInitialized() const { return m_Initialized; }

	void BeginFrame(float r, float g, float b);
	void EndFrame();
	void Flush();

	// 이후의 제출이 들어갈 큐를 고른다
	void SetQueue(int q) { m_Q = (q >= 0 && q < RQ_COUNT) ? q : RQ_MAIN; }

	void SetColorFilter(float r, float g, float b) { m_FR = r; m_FG = g; m_FB = b; }
	void SetFade(float f) { m_Fade = f; }
	void SetTime(float t) { m_Time = t; }

	void Rect(float cx, float cy, float w, float h, float r, float g, float b, float a = 1.f);
	void Diamond(float cx, float cy, float w, float h, float r, float g, float b, float a = 1.f);
	void Diamond4(float cx, float cy, float w, float h, const float* rgba4);
	void Tri(float x0, float y0, float x1, float y1, float x2, float y2, float r, float g, float b,
			 float a = 1.f);
	void Quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3,
			  float r, float g, float b, float a = 1.f);
	void QuadC(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3,
			   const float* rgba4);

	// 꼭짓점마다 색이 다른 삼각형. rgba3 = 12 floats
	void TriC(float x0, float y0, float x1, float y1, float x2, float y2, const float* rgba3);
	void IsoBox(float sx, float sy, float hw, float hh, float height, float r, float g, float b,
				float a = 1.f);
	void Ellipse(float cx, float cy, float rw, float rh, int segs, float r, float g, float b,
				 float a);
	void SoftShadow(float cx, float cy, float rw, float rh, float alpha);

	void DrawMesh(const struct Mesh& m, float sx, float sy, float mul, float addR, float addG,
				  float addB, float alpha = 1.f, float sway = 0.f, float scale = 1.f);

	void FxQuad(int mode, float cx, float cy, float w, float h, float u0, float v0, float u1,
				float v1, float seed, float inten, float r, float g, float b, float a);
	void FxDiamond(int mode, float cx, float cy, float w, float h, float u0, float v0, float u1,
				   float v1, float seed, float inten, float r, float g, float b, float a);

	// 셰이더 효과 삼각형. xy·uv 는 각각 6 floats (꼭짓점 셋)
	void FxTri(int mode, const float* xy, const float* uv, float seed, float inten, float r, float g,
			   float b, float a);

	GLuint CreateAlphaTexture(int w, int h);
	void UpdateAlphaTexture(GLuint tex, int x, int y, int w, int h, const unsigned char* px);
	void SetGlyphAtlas(GLuint tex);
	void GlyphQuad(float x, float y, float w, float h, float u0, float v0, float u1, float v1,
				   float r, float g, float b, float a);

	int Width() const { return m_W; }
	int Height() const { return m_H; }
	int LastVertexCount() const { return m_VertsLastFrame; }
	int DrawCalls() const { return m_DrawCallsPrev; }
	int TriangleCount() const { return m_VertsLastFrame / 3; }

	// 직전 프레임의 GPU 시간 (타이머 쿼리 — 한 프레임 늦게 도착한다)
	double GpuMs() const { return m_GpuMs; }

private:
	static const int GLYPH_SLOTS = 4;

	void Initialize();
	bool CreateTargets();
	bool ReadFile(const char* filename, std::string* target);
	bool AddShader(GLuint program, const char* text, GLenum type);
	GLuint CompileShaders(const char* vs, const char* fs);

	// q 이전 큐까지 순서대로 비운 뒤 q 를 비운다.
	// 깊이 버퍼가 없으므로 큐 순서가 곧 그리는 순서다. 중간 플러시에서 이걸
	// 지키지 않으면 나중에 비워지는 앞 큐가 이미 그려진 것을 덮어쓴다.
	void FlushThrough(int q);

	void FlushShape(int q);
	void FlushFx(int q);
	void FlushGlyph(int slot);

	inline void PushV(int q, float x, float y, float r, float g, float b, float a)
	{
		float* p = m_SB[q] + m_SN[q];
		p[0] = x; p[1] = y; p[2] = r; p[3] = g; p[4] = b; p[5] = a;
		m_SN[q] += 6;
	}

	void PushFx(float x, float y, float u, float v, int mode, float seed, float inten, float r,
				float g, float b, float a);

	bool m_Initialized = false;
	int m_W = 0, m_H = 0;
	int m_VertsLastFrame = 0;
	int m_DrawCalls = 0;
	int m_DrawCallsPrev = 0;
	int m_Q = RQ_MAIN;

	GLuint m_ShapeProg = 0, m_GlyphProg = 0, m_PostProg = 0, m_FxProg = 0, m_BloomProg = 0;
	GLuint m_ShapeVAO = 0, m_ShapeVBO = 0;
	GLuint m_GlyphVAO = 0, m_GlyphVBO = 0;
	GLuint m_FxVAO = 0, m_FxVBO = 0;
	GLuint m_PostVAO = 0, m_PostVBO = 0;

	GLint m_uShapeVP = -1, m_uGlyphVP = -1, m_uTex = -1;
	GLint m_uScene = -1, m_uTexel = -1, m_uFilter = -1, m_uTime = -1;
	GLint m_uExposure = -1, m_uBloomAmt = -1, m_uFade = -1;
	GLint m_uFxVP = -1, m_uFxTime = -1;
	GLint m_uBlScene = -1, m_uBlTexel = -1, m_uPostBloom = -1;

	GLuint m_FBO = 0, m_SceneTex = 0;
	GLuint m_BloomFBO = 0, m_BloomTex = 0;
	int m_BW = 0, m_BH = 0;

	// 큐별 정점 버퍼
	float* m_SB[RQ_COUNT];
	size_t m_SN[RQ_COUNT];
	size_t m_SCap = 0;
	std::vector<float> m_FV[RQ_COUNT];

	// 글자는 아틀라스별로 따로 모은다 (본문과 제목이 서로 다른 아틀라스를 쓴다)
	GLuint m_GTex[GLYPH_SLOTS];
	std::vector<float> m_GV[GLYPH_SLOTS];
	int m_GSlot = 0;

	float m_FR = 1.f, m_FG = 1.f, m_FB = 1.f;
	// GPU 타이머 쿼리 — CPU 병목인지 GPU 병목인지 가르는 유일한 근거
	GLuint m_GpuQuery[2];
	bool m_QueryUsed[2];
	int m_QueryIdx = 0;
	double m_GpuMs = 0.0;

	float m_Fade = 0.f, m_Time = 0.f;
};
