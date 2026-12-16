#include "stdafx.h"
#include "Renderer.h"
#include "Mesh.h"
#include "Profiler.h"

#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>

static const size_t SHAPE_CAP = 240000 * 7;

Renderer::Renderer(int windowSizeX, int windowSizeY)
{
	m_W = windowSizeX;
	m_H = windowSizeY;
	m_SCap = SHAPE_CAP;

	for (int q = 0; q < RQ_COUNT; ++q)
	{
		m_SB[q] = new float[m_SCap];
		m_SN[q] = 0;
		m_FV[q].reserve(12 * 4096);
	}

	for (int i = 0; i < 2; ++i)
	{
		m_GpuQuery[i] = 0;
		m_QueryUsed[i] = false;
	}

	for (int i = 0; i < GLYPH_SLOTS; ++i)
	{
		m_GTex[i] = 0;
		m_GV[i].reserve(8 * 2048);
		m_GVW[i].reserve(8 * 2048);
	}

	Initialize();
}

Renderer::~Renderer()
{
	if (m_ShapeVBO) glDeleteBuffers(1, &m_ShapeVBO);
	if (m_GlyphVBO) glDeleteBuffers(1, &m_GlyphVBO);
	if (m_FxVBO) glDeleteBuffers(1, &m_FxVBO);
	if (m_PostVBO) glDeleteBuffers(1, &m_PostVBO);
	if (m_TerrVBO) glDeleteBuffers(1, &m_TerrVBO);
	if (m_TerrVAO) glDeleteVertexArrays(1, &m_TerrVAO);
	if (m_TerrTex) glDeleteTextures(1, &m_TerrTex);
	if (m_TerrainProg) glDeleteProgram(m_TerrainProg);
	if (m_ShapeVAO) glDeleteVertexArrays(1, &m_ShapeVAO);
	if (m_GlyphVAO) glDeleteVertexArrays(1, &m_GlyphVAO);
	if (m_FxVAO) glDeleteVertexArrays(1, &m_FxVAO);
	if (m_PostVAO) glDeleteVertexArrays(1, &m_PostVAO);
	if (m_ModelVBO) glDeleteBuffers(1, &m_ModelVBO);
	if (m_InstVBO) glDeleteBuffers(1, &m_InstVBO);
	if (m_ModelVAO) glDeleteVertexArrays(1, &m_ModelVAO);
	if (m_ModelProg) glDeleteProgram(m_ModelProg);
	if (m_SkinProg) glDeleteProgram(m_SkinProg);
	if (m_SkinVBO) glDeleteBuffers(1, &m_SkinVBO);
	if (m_SkinVAO) glDeleteVertexArrays(1, &m_SkinVAO);
	if (m_DepthRB) glDeleteRenderbuffers(1, &m_DepthRB);
	if (m_ShapeProg) glDeleteProgram(m_ShapeProg);
	if (m_GlyphProg) glDeleteProgram(m_GlyphProg);
	if (m_FxProg) glDeleteProgram(m_FxProg);
	if (m_PostProg) glDeleteProgram(m_PostProg);
	if (m_BloomProg) glDeleteProgram(m_BloomProg);
	if (m_SceneTex) glDeleteTextures(1, &m_SceneTex);
	if (m_BloomTex) glDeleteTextures(1, &m_BloomTex);
	if (m_FBO) glDeleteFramebuffers(1, &m_FBO);
	if (m_BloomFBO) glDeleteFramebuffers(1, &m_BloomFBO);

	if (m_GpuQuery[0]) glDeleteQueries(2, m_GpuQuery);

	for (int q = 0; q < RQ_COUNT; ++q) delete[] m_SB[q];
}

void Renderer::Initialize()
{
	m_ShapeProg = CompileShaders("./Shaders/Shape.vs", "./Shaders/Shape.fs");
	m_GlyphProg = CompileShaders("./Shaders/Glyph.vs", "./Shaders/Glyph.fs");
	m_PostProg = CompileShaders("./Shaders/Post.vs", "./Shaders/Post.fs");
	m_BloomProg = CompileShaders("./Shaders/Post.vs", "./Shaders/Bloom.fs");
	m_FxProg = CompileShaders("./Shaders/Fx.vs", "./Shaders/Fx.fs");
	m_ModelProg = CompileShaders("./Shaders/Model.vs", "./Shaders/Model.fs");
	m_SkinProg = CompileShaders("./Shaders/Skin.vs", "./Shaders/Model.fs");

	if (!m_ShapeProg || !m_GlyphProg || !m_PostProg || !m_BloomProg || !m_FxProg || !m_ModelProg) return;

	m_uModelVP = glGetUniformLocation(m_ModelProg, "u_HalfViewport");
	m_uModelCam = glGetUniformLocation(m_ModelProg, "u_Cam");
	m_uModelLight = glGetUniformLocation(m_ModelProg, "u_Light");
	m_uModelDepth = glGetUniformLocation(m_ModelProg, "u_Depth");

	// 스킨 셰이더가 없어도 게임은 돈다 — 사람·짐승은 예전 도형으로
	if (m_SkinProg)
	{
		m_uSkVP = glGetUniformLocation(m_SkinProg, "u_HalfViewport");
		m_uSkCam = glGetUniformLocation(m_SkinProg, "u_Cam");
		m_uSkLight = glGetUniformLocation(m_SkinProg, "u_Light");
		m_uSkDepth = glGetUniformLocation(m_SkinProg, "u_Depth");
		m_uSkBones = glGetUniformLocation(m_SkinProg, "u_Bones");
		m_uSkTint = glGetUniformLocation(m_SkinProg, "u_Tint");
		m_uSkPos = glGetUniformLocation(m_SkinProg, "u_Pos");
		m_uSkScale = glGetUniformLocation(m_SkinProg, "u_Scale");
		m_uSkLit = glGetUniformLocation(m_SkinProg, "u_Lit");
	}

	m_uShapeVP = glGetUniformLocation(m_ShapeProg, "u_HalfViewport");
	m_uGlyphVP = glGetUniformLocation(m_GlyphProg, "u_HalfViewport");
	m_uTex = glGetUniformLocation(m_GlyphProg, "u_Tex");
	m_uScene = glGetUniformLocation(m_PostProg, "u_Scene");
	m_uTexel = glGetUniformLocation(m_PostProg, "u_Texel");
	m_uFilter = glGetUniformLocation(m_PostProg, "u_Filter");
	m_uTime = glGetUniformLocation(m_PostProg, "u_Time");
	m_uExposure = glGetUniformLocation(m_PostProg, "u_Exposure");
	m_uBloomAmt = glGetUniformLocation(m_PostProg, "u_BloomAmt");
	m_uFade = glGetUniformLocation(m_PostProg, "u_Fade");
	m_uPostBloom = glGetUniformLocation(m_PostProg, "u_Bloom");
	m_uBlScene = glGetUniformLocation(m_BloomProg, "u_Scene");
	m_uBlTexel = glGetUniformLocation(m_BloomProg, "u_Texel");
	m_uFxVP = glGetUniformLocation(m_FxProg, "u_HalfViewport");
	m_uFxTime = glGetUniformLocation(m_FxProg, "u_Time");

	// 지면 셰이더가 없으면 예전 마름모 지면으로 그린다
	m_TerrainProg = CompileShaders("./Shaders/Terrain.vs", "./Shaders/Terrain.fs");

	if (m_TerrainProg)
	{
		m_uTrVP = glGetUniformLocation(m_TerrainProg, "u_HalfViewport");
		m_uTrCam = glGetUniformLocation(m_TerrainProg, "u_Cam");
		m_uTrTypes = glGetUniformLocation(m_TerrainProg, "u_Types");
		m_uTrOrigin = glGetUniformLocation(m_TerrainProg, "u_Origin");
		m_uTrSize = glGetUniformLocation(m_TerrainProg, "u_Size");
		m_uTrFog = glGetUniformLocation(m_TerrainProg, "u_Fog");
		m_uTrSun = glGetUniformLocation(m_TerrainProg, "u_Sun");

		glGenVertexArrays(1, &m_TerrVAO);
		glGenBuffers(1, &m_TerrVBO);
		glBindVertexArray(m_TerrVAO);
		glBindBuffer(GL_ARRAY_BUFFER, m_TerrVBO);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)0);
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 2));

		glGenTextures(1, &m_TerrTex);
		glBindTexture(GL_TEXTURE_2D, m_TerrTex);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindTexture(GL_TEXTURE_2D, 0);

		m_TV.reserve(6 * 6 * 8192);
	}

	glGenVertexArrays(1, &m_ShapeVAO);
	glGenBuffers(1, &m_ShapeVBO);
	glBindVertexArray(m_ShapeVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_ShapeVBO);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * SHAPE_FLOATS, (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * SHAPE_FLOATS, (void*)(sizeof(float) * 3));

	glGenVertexArrays(1, &m_GlyphVAO);
	glGenBuffers(1, &m_GlyphVBO);
	glBindVertexArray(m_GlyphVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_GlyphVBO);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 8, (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 8, (void*)(sizeof(float) * 2));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 8, (void*)(sizeof(float) * 4));

	glGenVertexArrays(1, &m_FxVAO);
	glGenBuffers(1, &m_FxVBO);
	glBindVertexArray(m_FxVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_FxVBO);
	for (int i = 0; i < 4; ++i) glEnableVertexAttribArray(i);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 12, (void*)0);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 12, (void*)(sizeof(float) * 2));
	glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 12, (void*)(sizeof(float) * 4));
	glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 12, (void*)(sizeof(float) * 8));

	const float fq[] = {
		-1.f, -1.f, 0.f, 0.f, -1.f, 1.f, 0.f, 1.f, 1.f,  1.f, 1.f, 1.f,
		-1.f, -1.f, 0.f, 0.f, 1.f,  1.f, 1.f, 1.f, 1.f, -1.f, 1.f, 0.f,
	};
	glGenVertexArrays(1, &m_PostVAO);
	glGenBuffers(1, &m_PostVBO);
	glBindVertexArray(m_PostVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_PostVBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(fq), fq, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, (void*)(sizeof(float) * 2));

	// 모델 — 정점은 LoadModels 가 채운다. 인스턴스 속성 4~7 은 플러시 때 묶는다
	glGenVertexArrays(1, &m_ModelVAO);
	glGenBuffers(1, &m_ModelVBO);
	glGenBuffers(1, &m_InstVBO);
	glGenVertexArrays(1, &m_SkinVAO);
	glGenBuffers(1, &m_SkinVBO);

	glBindVertexArray(0);

	glGenQueries(2, m_GpuQuery);

	if (!CreateTargets()) return;

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_DEPTH_TEST);

	m_Initialized = true;
}

void Renderer::DeleteTargets()
{
	if (m_SceneTex) glDeleteTextures(1, &m_SceneTex);
	if (m_BloomTex) glDeleteTextures(1, &m_BloomTex);
	if (m_DepthRB) glDeleteRenderbuffers(1, &m_DepthRB);
	if (m_FBO) glDeleteFramebuffers(1, &m_FBO);
	if (m_BloomFBO) glDeleteFramebuffers(1, &m_BloomFBO);

	m_SceneTex = m_BloomTex = 0;
	m_DepthRB = 0;
	m_FBO = m_BloomFBO = 0;
}

void Renderer::Resize(int w, int h)
{
	if (w <= 0 || h <= 0 || (w == m_W && h == m_H)) return;

	m_W = w;
	m_H = h;
	DeleteTargets();
	CreateTargets();
}

bool Renderer::CreateTargets()
{
	glGenTextures(1, &m_SceneTex);
	glBindTexture(GL_TEXTURE_2D, m_SceneTex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, m_W, m_H, 0, GL_RGBA, GL_FLOAT, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	// 깊이 — 3D 모델이 서로를 가리는 데만 쓴다 (24비트)
	glGenRenderbuffers(1, &m_DepthRB);
	glBindRenderbuffer(GL_RENDERBUFFER, m_DepthRB);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, m_W, m_H);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);

	glGenFramebuffers(1, &m_FBO);
	glBindFramebuffer(GL_FRAMEBUFFER, m_FBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_SceneTex, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_DepthRB);
	GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	if (st != GL_FRAMEBUFFER_COMPLETE)
	{
		std::cout << "프레임버퍼 생성 실패\n";
		return false;
	}

	m_BW = m_W / 4;
	m_BH = m_H / 4;
	glGenTextures(1, &m_BloomTex);
	glBindTexture(GL_TEXTURE_2D, m_BloomTex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, m_BW, m_BH, 0, GL_RGBA, GL_FLOAT, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glGenFramebuffers(1, &m_BloomFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, m_BloomFBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_BloomTex, 0);
	st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	if (st != GL_FRAMEBUFFER_COMPLETE)
	{
		std::cout << "블룸 버퍼 생성 실패\n";
		return false;
	}

	return true;
}

bool Renderer::ReadFile(const char* filename, std::string* target)
{
	std::ifstream file(filename);
	if (file.fail())
	{
		std::cout << filename << " 파일을 열 수 없습니다.\n";
		return false;
	}

	std::string line;
	while (getline(file, line))
	{
		target->append(line);
		target->append("\n");
	}

	return true;
}

bool Renderer::AddShader(GLuint program, const char* text, GLenum type)
{
	GLuint obj = glCreateShader(type);
	if (obj == 0) return false;

	const GLchar* src[1] = { text };
	GLint len[1] = { (GLint)strlen(text) };
	glShaderSource(obj, 1, src, len);
	glCompileShader(obj);

	GLint ok = 0;
	glGetShaderiv(obj, GL_COMPILE_STATUS, &ok);

	if (!ok)
	{
		GLchar log[1024] = { 0 };
		glGetShaderInfoLog(obj, sizeof(log), NULL, log);
		std::cout << "셰이더 컴파일 실패: " << log << "\n";
		glDeleteShader(obj);
		return false;
	}

	glAttachShader(program, obj);
	glDeleteShader(obj);
	return true;
}

GLuint Renderer::CompileShaders(const char* vsPath, const char* fsPath)
{
	GLuint program = glCreateProgram();
	if (program == 0) return 0;

	std::string vs, fs;
	if (!ReadFile(vsPath, &vs) || !ReadFile(fsPath, &fs))
	{
		glDeleteProgram(program);
		return 0;
	}

	if (!AddShader(program, vs.c_str(), GL_VERTEX_SHADER) ||
		!AddShader(program, fs.c_str(), GL_FRAGMENT_SHADER))
	{
		glDeleteProgram(program);
		return 0;
	}

	GLint ok = 0;
	glLinkProgram(program);
	glGetProgramiv(program, GL_LINK_STATUS, &ok);

	if (!ok)
	{
		GLchar log[1024] = { 0 };
		glGetProgramInfoLog(program, sizeof(log), NULL, log);
		std::cout << vsPath << " 링크 실패: " << log << "\n";
		glDeleteProgram(program);
		return 0;
	}

	return program;
}

/* ---------- 프레임 ---------- */

void Renderer::BeginFrame(float r, float g, float b)
{
	glBindFramebuffer(GL_FRAMEBUFFER, m_FBO);
	glViewport(0, 0, m_W, m_H);
	glClearColor(r, g, b, 1.f);
	glDepthMask(GL_TRUE);
	glClearDepth(1.0);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	m_DrawCallsPrev = m_DrawCalls;   // HUD 는 플러시 전에 그려지므로 직전 값을 보여 준다
	m_VertsLastFrame = 0;
	m_ModelVerts = 0;
	m_DrawCalls = 0;
	m_Q = RQ_GROUND;
	m_Depth = 0.999f;
	m_BillOn = false;

	if (m_GpuQuery[0]) glBeginQuery(GL_TIME_ELAPSED, m_GpuQuery[m_QueryIdx]);
}

// 중간 플러시 전용. 앞 큐를 먼저 비워 화면 순서를 지킨다.
//
// 이 렌더러는 깊이 버퍼 없이 화가 알고리즘으로 그린다. 순서가 전부다.
// RQ_MAIN 버퍼가 프레임 도중 가득 차서 그 자리에서 비워지면, 아직 버퍼에
// 남아 있던 RQ_GROUND 는 EndFrame 의 Flush() 에서 q=0 부터 도니까 그 뒤에
// 그려진다 — 지면이 소품과 캐릭터를 덮어쓴다. 소품이 "사라지던" 원인이 이것이다.
// 지형이 빽빽한 자리에서만 재현되던 이유도 거기서 버퍼가 넘치기 때문이다.
void Renderer::FlushThrough(int q)
{
	for (int i = 0; i < q && i < RQ_COUNT; ++i)
	{
		DepthFor(i);
		FlushTerrain(i);
		FlushModels(i);
		FlushSkins(i);
		FlushShape(i);
		FlushFx(i);
	}

	// 모델을 먼저 — 반투명 도형이 아직 그려지지 않은 모델을 깊이로 가리지 않도록
	DepthFor(q);
	FlushTerrain(q);
	FlushModels(q);
	FlushSkins(q);
	FlushShape(q);
}

// 지면과 HUD 는 깊이를 보지 않는다. 본 큐만 깊이를 시험하고 쓴다
void Renderer::DepthFor(int q)
{
	if (q == RQ_MAIN)
	{
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glDepthMask(GL_TRUE);
	}
	else
	{
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
	}
}

// 이후의 2D 도형은 월드 (wx, wy) 에 세운 판 위에 있다
void Renderer::SetBillboardAt(float wx, float wy)
{
	m_BillOn = true;
	m_BillBias = 0.f;
	m_BillY = -(wx + wy) * 16.f - m_CamSY;
	m_BillD = wx + wy;
}

void Renderer::FlushShape(int q)
{
	if (m_SN[q] == 0) return;

	m_VertsLastFrame += (int)(m_SN[q] / SHAPE_FLOATS);

	glBindVertexArray(m_ShapeVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_ShapeVBO);
	glBufferData(GL_ARRAY_BUFFER, m_SN[q] * sizeof(float), m_SB[q], GL_STREAM_DRAW);
	glUseProgram(m_ShapeProg);
	glUniform2f(m_uShapeVP, m_W * 0.5f / ZoomFor(q), m_H * 0.5f / ZoomFor(q));
	glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(m_SN[q] / SHAPE_FLOATS));
	++m_DrawCalls;

	m_SN[q] = 0;
}

void Renderer::FlushFx(int q)
{
	if (m_FV[q].empty()) return;

	m_VertsLastFrame += (int)(m_FV[q].size() / 12);

	glBindVertexArray(m_FxVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_FxVBO);
	glBufferData(GL_ARRAY_BUFFER, m_FV[q].size() * sizeof(float), m_FV[q].data(), GL_STREAM_DRAW);
	glUseProgram(m_FxProg);
	glUniform2f(m_uFxVP, m_W * 0.5f / ZoomFor(q), m_H * 0.5f / ZoomFor(q));
	glUniform1f(m_uFxTime, m_Time);

	// 빛무리·불꽃은 앞에 있는 모델에 가려지되, 자신은 깊이를 남기지 않는다 (겹쳐 더해지도록)
	glDepthMask(GL_FALSE);
	glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(m_FV[q].size() / 12));
	if (q == RQ_MAIN) glDepthMask(GL_TRUE);
	++m_DrawCalls;
	Profiler::Get().AddCount(CNT_FX_QUADS, (double)(m_FV[q].size() / 72));

	m_FV[q].clear();
}

/* ---------- 지면 ---------- */

void Renderer::TerrainTypes(const unsigned char* g, int x0, int y0, int w, int h, float fogR, float fogG,
							float fogB)
{
	if (!m_TerrainProg || !g || w <= 0 || h <= 0) return;

	m_TrX0 = x0;
	m_TrY0 = y0;
	m_TrW = w;
	m_TrH = h;
	m_TrFog[0] = fogR;
	m_TrFog[1] = fogG;
	m_TrFog[2] = fogB;

	// 한 칸이 1바이트라 줄 맞춤을 1 로
	glBindTexture(GL_TEXTURE_2D, m_TerrTex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, g);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::TerrainVertex(float wx, float wy, float lr, float lg, float lb, float fog)
{
	const float v[6] = { wx, wy, lr, lg, lb, fog };
	m_TV.insert(m_TV.end(), v, v + 6);
}

void Renderer::TerrainQuad(const float* v36)
{
	size_t n = m_TV.size();
	m_TV.resize(n + 36);
	memcpy(&m_TV[n], v36, 36 * sizeof(float));
}

void Renderer::FlushTerrain(int q)
{
	if (q != RQ_GROUND || m_TV.empty() || !m_TerrainProg) return;

	m_VertsLastFrame += (int)(m_TV.size() / 6);

	glBindVertexArray(m_TerrVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_TerrVBO);
	glBufferData(GL_ARRAY_BUFFER, m_TV.size() * sizeof(float), m_TV.data(), GL_STREAM_DRAW);
	glUseProgram(m_TerrainProg);
	glUniform2f(m_uTrVP, m_W * 0.5f / ZoomFor(q), m_H * 0.5f / ZoomFor(q));
	glUniform2f(m_uTrCam, m_CamSX, m_CamSY);
	glUniform2i(m_uTrOrigin, m_TrX0, m_TrY0);
	glUniform2i(m_uTrSize, m_TrW, m_TrH);
	glUniform3f(m_uTrFog, m_TrFog[0], m_TrFog[1], m_TrFog[2]);
	glUniform3f(m_uTrSun, 0.50f, 0.147f, 0.853f);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_TerrTex);
	glUniform1i(m_uTrTypes, 0);

	glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(m_TV.size() / 6));
	++m_DrawCalls;

	m_TV.clear();
}

void Renderer::FlushGlyph(int slot, bool world)
{
	std::vector<float>& V = world ? m_GVW[slot] : m_GV[slot];
	if (V.empty() || m_GTex[slot] == 0) return;

	glDisable(GL_DEPTH_TEST);

	m_VertsLastFrame += (int)(V.size() / 8);

	glBindVertexArray(m_GlyphVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_GlyphVBO);
	glBufferData(GL_ARRAY_BUFFER, V.size() * sizeof(float), V.data(), GL_STREAM_DRAW);
	glUseProgram(m_GlyphProg);
	glUniform2f(m_uGlyphVP, m_W * 0.5f, m_H * 0.5f);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_GTex[slot]);
	glUniform1i(m_uTex, 0);
	glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(V.size() / 8));
	++m_DrawCalls;
	Profiler::Get().AddCount(CNT_GLYPH_QUADS, (double)(V.size() / 48));

	V.clear();
}

// 큐 순서대로 한 번씩만 내보낸다. 제출 도중에는 배치를 비우지 않는다.
void Renderer::Flush()
{
	if (!m_Initialized && !m_ShapeProg)
	{
		for (int q = 0; q < RQ_COUNT; ++q)
		{
			m_SN[q] = 0;
			m_FV[q].clear();
			m_MIdx[q].clear();
			m_MI[q].clear();
			m_SR[q].clear();
		}

		for (int i = 0; i < GLYPH_SLOTS; ++i)
		{
			m_GV[i].clear();
			m_GVW[i].clear();
		}
		m_TV.clear();
		return;
	}

	for (int q = 0; q < RQ_COUNT; ++q)
	{
		// 월드 글자(이름표·말풍선)는 HUD 도형보다 먼저 — HUD 창이 그 위를 덮는다
		if (q == RQ_UI)
		{
			glDisable(GL_DEPTH_TEST);
			glDepthMask(GL_FALSE);
			for (int i = 0; i < GLYPH_SLOTS; ++i) FlushGlyph(i, true);
		}

		DepthFor(q);
		FlushTerrain(q);
		FlushModels(q);
		FlushSkins(q);
		FlushShape(q);
		FlushFx(q);
	}

	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);

	for (int i = 0; i < GLYPH_SLOTS; ++i) FlushGlyph(i, false);

	glBindVertexArray(0);
}

void Renderer::EndFrame()
{
	{
		PROFILE_SCOPE(PROF_R_SUBMIT);
		Flush();
	}

	Profiler::Get().Begin(PROF_R_POST);

	glDisable(GL_BLEND);
	glBindVertexArray(m_PostVAO);

	glBindFramebuffer(GL_FRAMEBUFFER, m_BloomFBO);
	glViewport(0, 0, m_BW, m_BH);
	glUseProgram(m_BloomProg);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_SceneTex);
	glUniform1i(m_uBlScene, 0);
	glUniform2f(m_uBlTexel, 1.f / m_W, 1.f / m_H);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	++m_DrawCalls;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, m_W, m_H);
	glUseProgram(m_PostProg);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, m_BloomTex);
	glUniform1i(m_uPostBloom, 1);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_SceneTex);
	glUniform1i(m_uScene, 0);
	glUniform3f(m_uFilter, m_FR, m_FG, m_FB);
	glUniform1f(m_uTime, m_Time);
	glUniform1f(m_uExposure, 1.75f);
	glUniform1f(m_uBloomAmt, 1.85f);
	glUniform1f(m_uFade, m_Fade);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	++m_DrawCalls;

	glBindVertexArray(0);
	glEnable(GL_BLEND);

	Profiler::Get().End(PROF_R_POST);

	if (m_GpuQuery[0])
	{
		glEndQuery(GL_TIME_ELAPSED);
		m_QueryUsed[m_QueryIdx] = true;

		// 직전 프레임 것을 읽는다. 같은 프레임 것을 기다리면 파이프라인이 멈춘다.
		int prev = 1 - m_QueryIdx;
		if (m_QueryUsed[prev])
		{
			GLint ready = 0;
			glGetQueryObjectiv(m_GpuQuery[prev], GL_QUERY_RESULT_AVAILABLE, &ready);

			if (ready)
			{
				GLuint64 ns = 0;
				glGetQueryObjectui64v(m_GpuQuery[prev], GL_QUERY_RESULT, &ns);
				m_GpuMs = (double)ns / 1000000.0;
			}
		}

		m_QueryIdx = prev;
	}

	Profiler& P = Profiler::Get();
	P.SetGpuMs(m_GpuMs);
	P.SetCount(CNT_DRAW_CALLS, m_DrawCalls);
	m_DrawCallsPrev = m_DrawCalls;
	P.SetCount(CNT_VERTICES, m_VertsLastFrame + m_ModelVerts);
	P.SetCount(CNT_TRIANGLES, (m_VertsLastFrame + m_ModelVerts) / 3);
}

/* ---------- 도형 ---------- */

void Renderer::Tri(float x0, float y0, float x1, float y1, float x2, float y2, float r, float g,
				   float b, float a)
{
	int q = m_Q;
	if (m_SN[q] + 3 * SHAPE_FLOATS > m_SCap) FlushThrough(q);

	PushV(q, x0, y0, r, g, b, a);
	PushV(q, x1, y1, r, g, b, a);
	PushV(q, x2, y2, r, g, b, a);
}

void Renderer::Quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3,
					float r, float g, float b, float a)
{
	Tri(x0, y0, x1, y1, x2, y2, r, g, b, a);
	Tri(x0, y0, x2, y2, x3, y3, r, g, b, a);
}

void Renderer::QuadC(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3,
					 const float* c)
{
	int q = m_Q;
	if (m_SN[q] + 6 * SHAPE_FLOATS > m_SCap) FlushThrough(q);

	PushV(q, x0, y0, c[0], c[1], c[2], c[3]);
	PushV(q, x1, y1, c[4], c[5], c[6], c[7]);
	PushV(q, x2, y2, c[8], c[9], c[10], c[11]);
	PushV(q, x0, y0, c[0], c[1], c[2], c[3]);
	PushV(q, x2, y2, c[8], c[9], c[10], c[11]);
	PushV(q, x3, y3, c[12], c[13], c[14], c[15]);
}

void Renderer::TriC(float x0, float y0, float x1, float y1, float x2, float y2, const float* c)
{
	int q = m_Q;
	if (m_SN[q] + 3 * SHAPE_FLOATS > m_SCap) FlushThrough(q);

	PushV(q, x0, y0, c[0], c[1], c[2], c[3]);
	PushV(q, x1, y1, c[4], c[5], c[6], c[7]);
	PushV(q, x2, y2, c[8], c[9], c[10], c[11]);
}

void Renderer::FxTri(int mode, const float* xy, const float* uv, float seed, float inten, float r,
					 float g, float b, float a)
{
	for (int i = 0; i < 3; ++i) PushFx(xy[i * 2], xy[i * 2 + 1], uv[i * 2], uv[i * 2 + 1], mode, seed, inten, r, g, b, a);
}

void Renderer::Rect(float cx, float cy, float w, float h, float r, float g, float b, float a)
{
	float hw = w * 0.5f;
	float hh = h * 0.5f;
	Quad(cx - hw, cy - hh, cx - hw, cy + hh, cx + hw, cy + hh, cx + hw, cy - hh, r, g, b, a);
}

void Renderer::Diamond(float cx, float cy, float w, float h, float r, float g, float b, float a)
{
	float hw = w * 0.5f;
	float hh = h * 0.5f;
	Quad(cx, cy - hh, cx - hw, cy, cx, cy + hh, cx + hw, cy, r, g, b, a);
}

void Renderer::Diamond4(float cx, float cy, float w, float h, const float* c)
{
	float hw = w * 0.5f;
	float hh = h * 0.5f;
	QuadC(cx, cy - hh, cx - hw, cy, cx, cy + hh, cx + hw, cy, c);
}

void Renderer::IsoBox(float sx, float sy, float hw, float hh, float height, float r, float g,
					  float b, float a)
{
	Quad(sx - hw, sy, sx, sy - hh, sx, sy - hh + height, sx - hw, sy + height, r * 0.52f, g * 0.52f,
		 b * 0.56f, a);
	Quad(sx, sy - hh, sx + hw, sy, sx + hw, sy + height, sx, sy - hh + height, r * 0.76f, g * 0.76f,
		 b * 0.79f, a);
	Diamond(sx, sy + height, hw * 2.f, hh * 2.f, r, g, b, a);
}

void Renderer::Ellipse(float cx, float cy, float rw, float rh, int segs, float r, float g, float b,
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

void Renderer::SoftShadow(float cx, float cy, float rw, float rh, float alpha)
{
	Ellipse(cx, cy, rw * 1.34f, rh * 1.34f, 8, 0.f, 0.f, 0.f, alpha * 0.26f);
	Ellipse(cx, cy, rw, rh, 9, 0.f, 0.f, 0.f, alpha * 0.46f);
}

void Renderer::DrawMesh(const Mesh& m, float sx, float sy, float mul, float addR, float addG,
						float addB, float alpha, float sway, float scale)
{
	if (m.verts.empty()) return;

	int q = m_Q;
	size_t need = m.verts.size() * SHAPE_FLOATS;

	if (m_SN[q] + need > m_SCap)
	{
		FlushThrough(q);
		if (need > m_SCap) return;
	}

	for (size_t i = 0; i < m.verts.size(); ++i)
	{
		const MeshVertex& v = m.verts[i];
		float x = v.x * scale;
		float y = v.y * scale;

		if (sway != 0.f && y > m.swayBase) x += sway * (y - m.swayBase) * 0.022f;

		PushV(q, sx + x, sy + y, v.r * mul + addR, v.g * mul + addG, v.b * mul + addB, v.a * alpha);
	}
}

/* ---------- 3D 모델 ---------- */

// 형식은 Resource/_tools/export_engine.py 머리말. 정점 하나 24바이트를 그대로 GPU 에 올린다
bool Renderer::LoadModels(const char* path)
{
	std::ifstream f(path, std::ios::binary);
	if (!f)
	{
		std::cout << path << " 없음 — 3D 모델 대신 예전 도형으로 그린다\n";
		return false;
	}

	char magic[4];
	unsigned int ver = 0, n = 0;
	f.read(magic, 4);
	f.read((char*)&ver, 4);
	f.read((char*)&n, 4);

	if (!f || magic[0] != 'G' || magic[1] != 'S' || magic[2] != 'M' || magic[3] != 'P' || ver != 2)
	{
		std::cout << path << " 형식이 다르다 (버전 " << ver << ")\n";
		return false;
	}

	std::vector<unsigned char> all;
	m_Models.clear();

	for (unsigned int i = 0; i < n; ++i)
	{
		char name[32];
		unsigned int count = 0;
		float bounds[6];

		f.read(name, 32);
		f.read((char*)&count, 4);
		f.read((char*)bounds, sizeof(bounds));
		if (!f) return false;

		name[31] = 0;

		ModelInfo mi;
		mi.name = name;
		mi.first = (int)(all.size() / 24);
		mi.count = (int)count;
		mi.top = bounds[5];
		m_Models.push_back(mi);

		size_t at = all.size();
		all.resize(at + (size_t)count * 24);
		f.read((char*)&all[at], (std::streamsize)count * 24);
		if (!f) return false;
	}

	glBindVertexArray(m_ModelVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_ModelVBO);
	glBufferData(GL_ARRAY_BUFFER, all.size(), all.data(), GL_STATIC_DRAW);

	// 0 위치 xyz f32 | 1 법선 s8 | 2 색 sRGB u8 + 발광 | 3 바람·틴트 u8
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, 24, (void*)12);
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, 24, (void*)16);
	glEnableVertexAttribArray(3);
	glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, 24, (void*)20);

	// 인스턴스 속성 — 버퍼 위치는 모델마다 FlushModels 가 다시 잡는다
	glBindBuffer(GL_ARRAY_BUFFER, m_InstVBO);
	for (int k = 0; k < 4; ++k)
	{
		glEnableVertexAttribArray(4 + k);
		glVertexAttribDivisor(4 + k, 1);
	}

	glBindVertexArray(0);

	std::cout << "3D 모델 " << n << "개 (" << all.size() / 24 << " 정점)\n";
	return true;
}

int Renderer::FindModel(const char* name) const
{
	for (size_t i = 0; i < m_Models.size(); ++i)
		if (m_Models[i].name == name) return (int)i;

	return -1;
}

float Renderer::ModelTop(int id) const
{
	return (id >= 0 && id < (int)m_Models.size()) ? m_Models[id].top : 0.f;
}

void Renderer::DrawModel(int id, float x, float y, float z, float yaw, float scale, float mul, float addR,
						 float addG, float addB, float alpha, float swayX, float swayY)
{
	if (id < 0 || id >= (int)m_Models.size()) return;

	int q = m_Q;
	m_MIdx[q].push_back(id);

	const float v[INST_FLOATS] = { x, y, z, yaw, scale, 0.f, swayX, swayY, addR, addG, addB, mul,
								   alpha, 0.f, 0.f, 0.f };
	m_MI[q].insert(m_MI[q].end(), v, v + INST_FLOATS);
}

// 모델 번호로 묶어 한 모델에 드로우콜 하나. 인스턴스 버퍼는 한 번만 올린다
void Renderer::FlushModels(int q)
{
	size_t n = m_MIdx[q].size();
	if (n == 0) return;

	// 계수 정렬 — 모델 수가 적어 비교 정렬보다 빠르고 같은 모델끼리 제출 순서가 유지된다
	size_t models = m_Models.size();
	std::vector<int> start(models + 1, 0);

	for (size_t i = 0; i < n; ++i) ++start[m_MIdx[q][i] + 1];
	for (size_t m = 0; m < models; ++m) start[m + 1] += start[m];

	std::vector<int> fill(start.begin(), start.end() - 1);
	m_MSorted.resize(n * INST_FLOATS);

	for (size_t i = 0; i < n; ++i)
	{
		int id = m_MIdx[q][i];
		int at = fill[id]++;
		memcpy(&m_MSorted[(size_t)at * INST_FLOATS], &m_MI[q][i * INST_FLOATS], sizeof(float) * INST_FLOATS);
	}

	glBindVertexArray(m_ModelVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_InstVBO);
	glBufferData(GL_ARRAY_BUFFER, m_MSorted.size() * sizeof(float), m_MSorted.data(), GL_STREAM_DRAW);

	glUseProgram(m_ModelProg);
	glUniform2f(m_uModelVP, m_W * 0.5f / ZoomFor(q), m_H * 0.5f / ZoomFor(q));
	glUniform2f(m_uModelCam, m_CamSX, m_CamSY);

	// 지금까지의 도형 명암(왼쪽 면 0.52, 오른쪽 면 0.76, 윗면 1.0)이 나오도록 맞춘 빛 방향
	glUniform3f(m_uModelLight, 0.50f, 0.147f, 0.853f);

	// 2D 판과 같은 깊이 식 — -(x + y + z - 카메라) * K
	glUniform2f(m_uModelDepth, m_CamDepth, DEPTH_K);

	const GLsizei stride = sizeof(float) * INST_FLOATS;

	for (size_t m = 0; m < models; ++m)
	{
		int cnt = start[m + 1] - start[m];
		if (cnt <= 0) continue;

		size_t base = (size_t)start[m] * stride;

		for (int k = 0; k < 4; ++k)
			glVertexAttribPointer(4 + k, 4, GL_FLOAT, GL_FALSE, stride, (void*)(base + sizeof(float) * 4 * k));

		glDrawArraysInstanced(GL_TRIANGLES, m_Models[m].first, m_Models[m].count, cnt);
		++m_DrawCalls;
		m_ModelVerts += m_Models[m].count * cnt;
	}

	m_MIdx[q].clear();
	m_MI[q].clear();
}

/* ---------- 스킨 모델 ---------- */

// 형식은 Resource/_tools/export_engine.py 의 스킨 절. 정점 32바이트를 그대로 올린다
int Renderer::LoadSkin(const char* path)
{
	std::ifstream f(path, std::ios::binary);
	if (!f || !m_SkinProg) return -1;

	char magic[4];
	unsigned int ver = 0, bones = 0;
	f.read(magic, 4);
	f.read((char*)&ver, 4);
	f.read((char*)&bones, 4);

	if (!f || magic[0] != 'G' || magic[1] != 'S' || magic[2] != 'K' || magic[3] != 'N' || (ver != 1 && ver != 2) ||
		bones > (unsigned int)MAX_BONES)
	{
		std::cout << path << " 형식이 다르다\n";
		return -1;
	}

	SkinSet s;
	s.bones = (int)bones;
	for (unsigned int b = 0; b < bones; ++b)
	{
		char bn[32];
		f.read(bn, 32);
		bn[31] = 0;
		s.boneNames.push_back(bn);
	}

	unsigned int nc = 0;
	f.read((char*)&nc, 4);

	for (unsigned int c = 0; c < nc; ++c)
	{
		char name[32];
		unsigned int frames = 0, loop = 0;
		float fps = 30.f;
		f.read(name, 32);
		f.read((char*)&frames, 4);
		f.read((char*)&fps, 4);
		f.read((char*)&loop, 4);
		name[31] = 0;

		SkinClip cl;
		cl.name = name;
		cl.frames = (int)frames;
		cl.fps = fps;
		cl.loop = loop != 0;
		cl.mats.resize((size_t)frames * bones * 12);
		f.read((char*)cl.mats.data(), (std::streamsize)(cl.mats.size() * sizeof(float)));
		s.clips.push_back(cl);
	}

	unsigned int np = 0;
	f.read((char*)&np, 4);

	for (unsigned int p = 0; p < np; ++p)
	{
		char name[32];
		unsigned int count = 0;
		f.read(name, 32);
		f.read((char*)&count, 4);
		name[31] = 0;

		SkinPart sp;
		sp.name = name;
		sp.first = (int)(m_SkinData.size() / 32);
		sp.count = (int)count;
		s.parts.push_back(sp);

		size_t at = m_SkinData.size();
		m_SkinData.resize(at + (size_t)count * 32);
		f.read((char*)&m_SkinData[at], (std::streamsize)count * 32);
	}

	if (!f) return -1;

	// 버전 2 — 종 표
	if (ver >= 2)
	{
		unsigned int ns = 0;
		f.read((char*)&ns, 4);

		for (unsigned int k = 0; k < ns && f; ++k)
		{
			SkinSpecies sp;
			char name[32];
			unsigned int pn = 0;
			f.read(name, 32);
			name[31] = 0;
			sp.name = name;
			f.read((char*)&sp.scale, 4);
			f.read((char*)&pn, 4);
			sp.partN = 0;

			for (unsigned int i = 0; i < pn; ++i)
			{
				char pname[32];
				f.read(pname, 32);
				pname[31] = 0;

				for (size_t j = 0; j < s.parts.size(); ++j)
				{
					if (s.parts[j].name != pname || sp.partN >= 16) continue;

					sp.parts[sp.partN++] = (int)j;
					break;
				}
			}

			f.read((char*)&sp.tint[0][0], sizeof(sp.tint));
			s.species.push_back(sp);
		}
	}

	glBindVertexArray(m_SkinVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_SkinVBO);
	glBufferData(GL_ARRAY_BUFFER, m_SkinData.size(), m_SkinData.data(), GL_STATIC_DRAW);

	// 0 위치 | 1 법선 | 2 색·발광 | 3 본 번호 | 4 가중 | 5 틴트 슬롯
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, 32, (void*)12);
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, 32, (void*)16);
	glEnableVertexAttribArray(3);
	glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_FALSE, 32, (void*)20);
	glEnableVertexAttribArray(4);
	glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, 32, (void*)24);
	glEnableVertexAttribArray(5);
	glVertexAttribPointer(5, 4, GL_UNSIGNED_BYTE, GL_FALSE, 32, (void*)28);
	glBindVertexArray(0);

	m_Skins.push_back(s);
	std::cout << "스킨 " << path << " — 클립 " << nc << ", 파츠 " << np << "\n";
	return (int)m_Skins.size() - 1;
}

int Renderer::FindBone(int set, const char* name) const
{
	if (set < 0 || set >= (int)m_Skins.size() || !name) return -1;

	const SkinSet& s = m_Skins[set];
	for (size_t i = 0; i < s.boneNames.size(); ++i)
		if (s.boneNames[i] == name) return (int)i;

	return -1;
}

// Skin.vs 와 같은 식 — 본 행렬, (x, z, y) / 2, 배율·체격, 회전, 위치
bool Renderer::SkinPoint(const SkinDraw& d, int bone, const float* p, float* out) const
{
	if (d.set < 0 || d.set >= (int)m_Skins.size()) return false;

	const SkinSet& s = m_Skins[d.set];
	if (bone < 0 || bone >= s.bones) return false;

	float pose[MAX_BONES * 12];
	SamplePose(d.set, d.clipA, d.tA, pose);

	if (d.blend > 0.f && d.clipB >= 0)
	{
		float other[MAX_BONES * 12];
		SamplePose(d.set, d.clipB, d.tB, other);

		for (int i = 0; i < s.bones * 12; ++i) pose[i] += (other[i] - pose[i]) * d.blend;
	}

	const float* m = pose + bone * 12;
	float g[3];
	for (int r = 0; r < 3; ++r) g[r] = m[r * 4 + 0] * p[0] + m[r * 4 + 1] * p[1] + m[r * 4 + 2] * p[2] + m[r * 4 + 3];

	float ex = g[0] * 0.5f * d.scale * d.width;
	float ey = g[2] * 0.5f * d.scale * d.width;
	float ez = g[1] * 0.5f * d.scale;

	float c = cosf(d.yaw), sn = sinf(d.yaw);
	out[0] = ex * c - ey * sn + d.x;
	out[1] = ex * sn + ey * c + d.y;
	out[2] = ez + d.z;
	return true;
}

int Renderer::FindSpecies(int set, const char* name) const
{
	if (set < 0 || set >= (int)m_Skins.size()) return -1;

	const SkinSet& s = m_Skins[set];
	for (size_t i = 0; i < s.species.size(); ++i)
		if (s.species[i].name == name) return (int)i;

	return -1;
}

const Renderer::SkinSpecies* Renderer::Species(int set, int id) const
{
	if (set < 0 || set >= (int)m_Skins.size() || id < 0 || id >= (int)m_Skins[set].species.size()) return 0;

	return &m_Skins[set].species[id];
}

int Renderer::FindSkinPart(int set, const char* name) const
{
	if (set < 0 || set >= (int)m_Skins.size()) return -1;

	const SkinSet& s = m_Skins[set];
	for (size_t i = 0; i < s.parts.size(); ++i)
		if (s.parts[i].name == name) return (int)i;

	return -1;
}

int Renderer::FindClip(int set, const char* name) const
{
	if (set < 0 || set >= (int)m_Skins.size()) return -1;

	const SkinSet& s = m_Skins[set];
	for (size_t i = 0; i < s.clips.size(); ++i)
		if (s.clips[i].name == name) return (int)i;

	return -1;
}

float Renderer::ClipLength(int set, int clip) const
{
	if (set < 0 || set >= (int)m_Skins.size() || clip < 0 || clip >= (int)m_Skins[set].clips.size()) return 1.f;

	const SkinClip& c = m_Skins[set].clips[clip];
	return (c.frames > 1) ? (c.frames - 1) / c.fps : 1.f / c.fps;
}

bool Renderer::ClipLoops(int set, int clip) const
{
	if (set < 0 || set >= (int)m_Skins.size() || clip < 0 || clip >= (int)m_Skins[set].clips.size()) return false;

	return m_Skins[set].clips[clip].loop;
}

// 클립의 t 초 자세 — 앞뒤 프레임 행렬을 선형으로 섞는다 (30fps 라 회전이 작아 충분하다)
void Renderer::SamplePose(int set, int clip, float t, float* out) const
{
	const SkinSet& s = m_Skins[set];
	int n = s.bones * 12;

	if (clip < 0 || clip >= (int)s.clips.size())
	{
		// 클립이 없으면 바인드 포즈 (단위 행렬)
		for (int b = 0; b < s.bones; ++b)
		{
			float* m = out + b * 12;
			for (int k = 0; k < 12; ++k) m[k] = (k == 0 || k == 5 || k == 10) ? 1.f : 0.f;
		}
		return;
	}

	const SkinClip& c = s.clips[clip];
	float len = (c.frames > 1) ? (c.frames - 1) / c.fps : 0.f;

	if (c.loop && len > 0.f)
		t = fmodf(t, len) + (t < 0.f ? len : 0.f);
	else if (t > len)
		t = len;

	if (t < 0.f) t = 0.f;

	float fr = t * c.fps;
	int f0 = (int)fr;
	if (f0 >= c.frames - 1) f0 = c.frames - 1;
	int f1 = (f0 + 1 < c.frames) ? f0 + 1 : f0;
	float k = fr - (float)f0;

	const float* a = &c.mats[(size_t)f0 * n];
	const float* b = &c.mats[(size_t)f1 * n];

	for (int i = 0; i < n; ++i) out[i] = a[i] + (b[i] - a[i]) * k;
}

void Renderer::DrawSkinned(const SkinDraw& d)
{
	if (d.set < 0 || d.set >= (int)m_Skins.size()) return;

	int q = m_Q;
	m_SR[q].push_back(SkinRecord());
	SkinRecord& r = m_SR[q].back();
	r.d = d;

	int n = m_Skins[d.set].bones * 12;
	SamplePose(d.set, d.clipA, d.tA, r.pose);

	if (d.blend > 0.f && d.clipB >= 0)
	{
		float other[MAX_BONES * 12];
		SamplePose(d.set, d.clipB, d.tB, other);

		for (int i = 0; i < n; ++i) r.pose[i] += (other[i] - r.pose[i]) * d.blend;
	}
}

// 인물마다 본 행렬을 올리고 파츠 수만큼 그린다 (화면에 보이는 사람만 오므로 많지 않다)
void Renderer::FlushSkins(int q)
{
	if (m_SR[q].empty()) return;

	glBindVertexArray(m_SkinVAO);
	glUseProgram(m_SkinProg);
	glUniform2f(m_uSkVP, m_W * 0.5f / ZoomFor(q), m_H * 0.5f / ZoomFor(q));
	glUniform2f(m_uSkCam, m_CamSX, m_CamSY);
	glUniform3f(m_uSkLight, 0.50f, 0.147f, 0.853f);
	glUniform2f(m_uSkDepth, m_CamDepth, DEPTH_K);

	for (size_t i = 0; i < m_SR[q].size(); ++i)
	{
		const SkinRecord& r = m_SR[q][i];
		const SkinDraw& d = r.d;
		const SkinSet& s = m_Skins[d.set];

		glUniform4fv(m_uSkBones, s.bones * 3, r.pose);
		glUniform4fv(m_uSkTint, 10, &d.tint[0][0]);
		glUniform4f(m_uSkPos, d.x, d.y, d.z, d.yaw);
		glUniform4f(m_uSkScale, d.scale, d.width, d.alpha, 0.f);
		glUniform4f(m_uSkLit, d.addR, d.addG, d.addB, d.mul);

		for (int p = 0; p < d.partN; ++p)
		{
			int pi = d.parts[p];
			if (pi < 0 || pi >= (int)s.parts.size()) continue;

			glDrawArrays(GL_TRIANGLES, s.parts[pi].first, s.parts[pi].count);
			++m_DrawCalls;
			m_ModelVerts += s.parts[pi].count;
		}
	}

	m_SR[q].clear();
}

/* ---------- 셰이더 효과 ---------- */

void Renderer::PushFx(float x, float y, float u, float v, int mode, float seed, float inten,
					  float r, float g, float b, float a)
{
	std::vector<float>& f = m_FV[m_Q];
	f.push_back(x);
	f.push_back(y);
	f.push_back(u);
	f.push_back(v);
	f.push_back((float)mode);
	f.push_back(seed);
	f.push_back(inten);
	f.push_back(DepthAt(y));	// 여분 칸을 깊이로 쓴다
	f.push_back(r);
	f.push_back(g);
	f.push_back(b);
	f.push_back(a);
}

void Renderer::FxQuad(int mode, float cx, float cy, float w, float h, float u0, float v0, float u1,
					  float v1, float seed, float inten, float r, float g, float b, float a)
{
	float hw = w * 0.5f;
	float hh = h * 0.5f;

	PushFx(cx - hw, cy - hh, u0, v0, mode, seed, inten, r, g, b, a);
	PushFx(cx - hw, cy + hh, u0, v1, mode, seed, inten, r, g, b, a);
	PushFx(cx + hw, cy + hh, u1, v1, mode, seed, inten, r, g, b, a);
	PushFx(cx - hw, cy - hh, u0, v0, mode, seed, inten, r, g, b, a);
	PushFx(cx + hw, cy + hh, u1, v1, mode, seed, inten, r, g, b, a);
	PushFx(cx + hw, cy - hh, u1, v0, mode, seed, inten, r, g, b, a);
}

void Renderer::FxDiamond(int mode, float cx, float cy, float w, float h, float u0, float v0,
						 float u1, float v1, float seed, float inten, float r, float g, float b,
						 float a)
{
	float hw = w * 0.5f;
	float hh = h * 0.5f;

	PushFx(cx, cy - hh, u1, v1, mode, seed, inten, r, g, b, a);
	PushFx(cx - hw, cy, u0, v1, mode, seed, inten, r, g, b, a);
	PushFx(cx, cy + hh, u0, v0, mode, seed, inten, r, g, b, a);
	PushFx(cx, cy - hh, u1, v1, mode, seed, inten, r, g, b, a);
	PushFx(cx, cy + hh, u0, v0, mode, seed, inten, r, g, b, a);
	PushFx(cx + hw, cy, u1, v0, mode, seed, inten, r, g, b, a);
}

/* ---------- 텍스처와 글자 ---------- */

GLuint Renderer::CreateAlphaTexture(int w, int h)
{
	GLuint tex = 0;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);

	std::vector<unsigned char> zero((size_t)w * h, 0);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, zero.data());
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	return tex;
}

void Renderer::UpdateAlphaTexture(GLuint tex, int x, int y, int w, int h, const unsigned char* px)
{
	glBindTexture(GL_TEXTURE_2D, tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RED, GL_UNSIGNED_BYTE, px);
}

// 아틀라스마다 칸을 따로 준다. 글꼴을 바꿔도 배치를 비우지 않는다.
void Renderer::SetGlyphAtlas(GLuint tex)
{
	for (int i = 0; i < GLYPH_SLOTS; ++i)
	{
		if (m_GTex[i] != tex) continue;

		m_GSlot = i;
		return;
	}

	for (int i = 0; i < GLYPH_SLOTS; ++i)
	{
		if (m_GTex[i] != 0) continue;

		m_GTex[i] = tex;
		m_GSlot = i;
		return;
	}

	// 칸이 모자라면 첫 칸을 비우고 재사용한다
	FlushGlyph(0, true);
	FlushGlyph(0, false);
	m_GTex[0] = tex;
	m_GSlot = 0;
}

void Renderer::GlyphQuad(float x, float y, float w, float h, float u0, float v0, float u1, float v1,
						 float r, float g, float b, float a)
{
	std::vector<float>& G = (m_Q == RQ_UI) ? m_GV[m_GSlot] : m_GVW[m_GSlot];

	// 글자는 큐와 상관없이 마지막에 한 번에 그린다 — 월드에 붙은 글자는 여기서 확대해 둔다
	if (m_Q != RQ_UI)
	{
		x *= m_Zoom;
		y *= m_Zoom;
		w *= m_Zoom;
		h *= m_Zoom;
	}

	const float vx[6] = { x, x, x + w, x, x + w, x + w };
	const float vy[6] = { y, y + h, y + h, y, y + h, y };
	const float vu[6] = { u0, u0, u1, u0, u1, u1 };
	const float vv[6] = { v1, v0, v0, v1, v0, v1 };

	// 한 번에 붙인다 — push_back 48번은 디버그 빌드에서 꽤 무겁다
	float v[48];
	for (int i = 0; i < 6; ++i)
	{
		float* p = v + i * 8;
		p[0] = vx[i];
		p[1] = vy[i];
		p[2] = vu[i];
		p[3] = vv[i];
		p[4] = r;
		p[5] = g;
		p[6] = b;
		p[7] = a;
	}
	size_t n = G.size();
	G.resize(n + 48);
	memcpy(&G[n], v, 48 * sizeof(float));
}
