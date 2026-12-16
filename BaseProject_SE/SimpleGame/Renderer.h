#pragma once

#include <string>
#include <vector>

#include <GL/glew.h>	// Dependencies/glew/include — GLEW_STATIC 로 정적 링크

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

	// 창 크기가 바뀌었다 — 장면·블룸 버퍼를 새 크기로 다시 만든다
	void Resize(int w, int h);

	void BeginFrame(float r, float g, float b);
	void EndFrame();
	void Flush();

	// 이후의 제출이 들어갈 큐를 고른다
	void SetQueue(int q) { m_Q = (q >= 0 && q < RQ_COUNT) ? q : RQ_MAIN; }

	void SetColorFilter(float r, float g, float b) { m_FR = r; m_FG = g; m_FB = b; }

	/* 깊이 — 큐 RQ_MAIN 만 깊이 버퍼를 본다. 모두 같은 월드 깊이(x + y + z, 클수록 앞)를 쓴다.
	   3D 모델은 정점마다, 2D 도형(인물·빛무리)은 세워 둔 판(billboard)으로 본다 —
	   발밑 (wx, wy) 에서 화면 위로 올라간 만큼 높이 z 가 붙는다. 그래서 그리는 순서와 상관없이
	   앞뒤가 정해지고, 겹친 나무가 프레임마다 뒤바뀌지 않는다. */
	void SetDepth(float ndc)
	{
		m_Depth = ndc;
		m_BillOn = false;
	}

	void SetBillboardAt(float wx, float wy);

	/* 지면 (Shaders/Terrain.fs) — 타일 종류 격자를 텍스처로 올리고, 셰이더가 종류 사이를 섞는다.
	   정점은 타일 꼭짓점 월드 좌표와 그 자리의 빛·안개. 큐 RQ_GROUND 맨 먼저 그린다 */
	bool HasTerrain() const { return m_TerrainProg != 0; }
	void TerrainTypes(const unsigned char* g, int x0, int y0, int w, int h, float fogR, float fogG, float fogB);
	void TerrainVertex(float wx, float wy, float lr, float lg, float lb, float fog);
	// 타일 하나(삼각형 둘, 정점 6 × 6float) 를 한 번에 — 정점마다 push_back 하는 것보다 훨씬 싸다
	void TerrainQuad(const float* v36);

	// 화면 확대 — 지면·본 큐만 커진다. HUD(RQ_UI) 는 그대로
	void SetZoom(float z) { m_Zoom = z; }
	float Zoom() const { return m_Zoom; }
	float ZoomFor(int q) const { return q == RQ_UI ? 1.f : m_Zoom; }
	float Depth() const { return m_Depth; }

	// 3D 모델은 월드 좌표로 받는다. 화면 변환은 셰이더가 같은 쿼터뷰 식으로 한다.
	// camDepth = 카메라 중심의 월드 x + y — 깊이를 그 둘레로 모은다
	void SetCamera(float camSX, float camSY, float camDepth)
	{
		m_CamSX = camSX;
		m_CamSY = camSY;
		m_CamDepth = camDepth;
	}

	/* 3D 모델 (Models/models.gpk — Resource/_tools/export_engine.py 가 만든다) */
	bool LoadModels(const char* path);
	int FindModel(const char* name) const;
	int ModelCount() const { return (int)m_Models.size(); }
	float ModelTop(int id) const;

	// 위치는 월드 타일 (z 는 높이 타일), yaw 는 라디안. mul·add 는 DrawMesh 와 같은 빛·안개 값.
	// swayX·swayY 는 꼭대기의 흔들림 (타일) — 모델의 바람 가중만큼 옮겨진다
	void DrawModel(int id, float x, float y, float z, float yaw, float scale, float mul, float addR,
				   float addG, float addB, float alpha = 1.f, float swayX = 0.f, float swayY = 0.f);

	/* 스킨 모델 — 사람과 짐승 (Models/*.gsk). 같은 스켈레톤의 파츠를 골라 한 포즈로 그린다 */
	int LoadSkin(const char* path);
	int FindSkinPart(int set, const char* name) const;
	int FindClip(int set, const char* name) const;
	float ClipLength(int set, int clip) const;
	bool ClipLoops(int set, int clip) const;

	// 클립 A(시각 tA)와 B(tB)를 blend 비율로 섞는다 (B 쪽 가중 = blend). 틴트는 슬롯 0..9, w > 0 이면 그 색으로
	struct SkinDraw
	{
		int set;
		int parts[16];
		int partN;
		int clipA, clipB;
		float tA, tB, blend;
		float x, y, z, yaw;
		float scale, width;	   // 키 배율, 옆으로 퍼진 정도 (체격)
		float tint[10][4];	   // 선형 rgb + 켜짐
		float mul, addR, addG, addB, alpha;
	};

	void DrawSkinned(const SkinDraw& d);

	// 종 — 리소스 json 의 species (늑대·여우·사슴·표범 …). 파츠 번호와 틴트가 들어 있다
	struct SkinSpecies
	{
		std::string name;
		float scale;
		int parts[16];
		int partN;
		float tint[10][4];
	};

	int FindSpecies(int set, const char* name) const;

	// 본 — 이름으로 번호를 찾고, 그 본에 붙은 점(glTF 바인드 공간 미터)이 지금 자세에서
	// 월드 어디에 있는지 (x, y, 높이 z — 타일) 구한다. 낚싯대 끝처럼 손에 든 것의 끝을 찾을 때 쓴다
	int FindBone(int set, const char* name) const;
	bool SkinPoint(const SkinDraw& d, int bone, const float* p, float* out) const;
	const SkinSpecies* Species(int set, int id) const;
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
	void DeleteTargets();
	bool ReadFile(const char* filename, std::string* target);
	bool AddShader(GLuint program, const char* text, GLenum type);
	GLuint CompileShaders(const char* vs, const char* fs);

	// q 이전 큐까지 순서대로 비운 뒤 q 를 비운다.
	// 깊이 버퍼가 없으므로 큐 순서가 곧 그리는 순서다. 중간 플러시에서 이걸
	// 지키지 않으면 나중에 비워지는 앞 큐가 이미 그려진 것을 덮어쓴다.
	void FlushThrough(int q);

	void FlushShape(int q);
	void FlushFx(int q);
	void FlushTerrain(int q);
	void FlushModels(int q);
	void FlushSkins(int q);
	void SamplePose(int set, int clip, float t, float* out) const;
	void DepthFor(int q);
	void FlushGlyph(int slot, bool world);

	inline void PushV(int q, float x, float y, float r, float g, float b, float a)
	{
		float* p = m_SB[q] + m_SN[q];
		p[0] = x; p[1] = y; p[2] = DepthAt(y); p[3] = r; p[4] = g; p[5] = b; p[6] = a;
		m_SN[q] += SHAPE_FLOATS;
	}

	// 판 위의 화면 높이 y 에서의 깊이. 발밑보다 아래로 내려간 부분(그림자 따위)은 발밑 깊이로
	// 같은 판 위의 도형끼리는 나중에 그린 것이 아주 조금 앞이다 — 얼굴의 눈·입이 머리와 같은
	// 깊이로 다투며 지직거리지 않도록 (정점마다 깊이 버퍼 몇 칸씩)
	inline float DepthAt(float y)
	{
		if (!m_BillOn) return m_Depth;

		float h = (y - m_BillY) / 32.f;
		if (h < 0.f) h = 0.f;

		m_BillBias += 4e-7f;
		return -(m_BillD + h - m_CamDepth) * DEPTH_K - m_BillBias;
	}

	static constexpr float DEPTH_K = 1.f / 96.f;	// 월드 깊이 1타일 → NDC. 화면 안 ±40타일이 들어간다

	static const int SHAPE_FLOATS = 7;	   // x y 깊이 r g b a
	static const int INST_FLOATS = 16;	   // 모델 인스턴스 한 개

	void PushFx(float x, float y, float u, float v, int mode, float seed, float inten, float r,
				float g, float b, float a);

	bool m_Initialized = false;
	int m_W = 0, m_H = 0;
	int m_VertsLastFrame = 0;
	int m_DrawCalls = 0;
	int m_DrawCallsPrev = 0;
	int m_Q = RQ_MAIN;

	GLuint m_ShapeProg = 0, m_GlyphProg = 0, m_PostProg = 0, m_FxProg = 0, m_BloomProg = 0;
	GLuint m_ModelProg = 0, m_ModelVAO = 0, m_ModelVBO = 0, m_InstVBO = 0;
	GLuint m_DepthRB = 0;
	GLint m_uModelVP = -1, m_uModelCam = -1, m_uModelLight = -1, m_uModelDepth = -1;

	struct ModelInfo
	{
		std::string name;
		int first, count;
		float top;
	};

	std::vector<ModelInfo> m_Models;

	struct SkinClip
	{
		std::string name;
		int frames;
		float fps;
		bool loop;
		std::vector<float> mats;   // [프레임][본][12]
	};

	struct SkinPart
	{
		std::string name;
		int first, count;
	};

	struct SkinSet
	{
		int bones;
		std::vector<std::string> boneNames;
		std::vector<SkinClip> clips;
		std::vector<SkinPart> parts;
		std::vector<SkinSpecies> species;
	};

	static const int MAX_BONES = 32;

	struct SkinRecord
	{
		SkinDraw d;
		float pose[MAX_BONES * 12];
	};

	std::vector<SkinSet> m_Skins;
	std::vector<unsigned char> m_SkinData;	 // 모든 세트의 정점 — 세트를 더 읽을 때마다 VBO 를 다시 올린다
	std::vector<SkinRecord> m_SR[RQ_COUNT];
	GLuint m_SkinProg = 0, m_SkinVAO = 0, m_SkinVBO = 0;
	GLint m_uSkVP = -1, m_uSkCam = -1, m_uSkLight = -1, m_uSkDepth = -1, m_uSkBones = -1, m_uSkTint = -1;
	GLint m_uSkPos = -1, m_uSkScale = -1, m_uSkLit = -1;

	// 큐별 모델 인스턴스 — [모델 번호, 16 floats] 를 모아 플러시 때 모델별로 묶어 그린다
	std::vector<int> m_MIdx[RQ_COUNT];
	std::vector<float> m_MI[RQ_COUNT];
	std::vector<float> m_MSorted;

	float m_Depth = 0.999f;
	float m_Zoom = 1.f;
	bool m_BillOn = false;
	float m_BillBias = 0.f;
	float m_BillY = 0.f, m_BillD = 0.f, m_CamDepth = 0.f;
	float m_CamSX = 0.f, m_CamSY = 0.f;
	int m_ModelVerts = 0;
	GLuint m_ShapeVAO = 0, m_ShapeVBO = 0;
	GLuint m_GlyphVAO = 0, m_GlyphVBO = 0;
	GLuint m_FxVAO = 0, m_FxVBO = 0;
	GLuint m_PostVAO = 0, m_PostVBO = 0;

	GLint m_uShapeVP = -1, m_uGlyphVP = -1, m_uTex = -1;
	GLint m_uScene = -1, m_uTexel = -1, m_uFilter = -1, m_uTime = -1;
	GLint m_uExposure = -1, m_uBloomAmt = -1, m_uFade = -1;
	GLint m_uFxVP = -1, m_uFxTime = -1;

	// 지면
	GLuint m_TerrainProg = 0, m_TerrVAO = 0, m_TerrVBO = 0, m_TerrTex = 0;
	GLint m_uTrVP = -1, m_uTrCam = -1, m_uTrTypes = -1, m_uTrOrigin = -1, m_uTrSize = -1;
	GLint m_uTrFog = -1, m_uTrSun = -1;
	int m_TrX0 = 0, m_TrY0 = 0, m_TrW = 0, m_TrH = 0;
	float m_TrFog[3] = { 0.f, 0.f, 0.f };
	std::vector<float> m_TV;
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
	std::vector<float> m_GV[GLYPH_SLOTS];	// HUD 글자 — 맨 마지막
	std::vector<float> m_GVW[GLYPH_SLOTS];	// 월드에 붙은 글자(이름표 등) — HUD 도형보다 먼저 그려 창에 가려지게
	int m_GSlot = 0;

	float m_FR = 1.f, m_FG = 1.f, m_FB = 1.f;
	// GPU 타이머 쿼리 — CPU 병목인지 GPU 병목인지 가르는 유일한 근거
	GLuint m_GpuQuery[2];
	bool m_QueryUsed[2];
	int m_QueryIdx = 0;
	double m_GpuMs = 0.0;

	float m_Fade = 0.f, m_Time = 0.f;
};
