#include "stdafx.h"
#include "Renderer.h"
#include "Mesh.h"
#include "Profiler.h"

#include <cmath>
#include <fstream>
#include <iostream>

static const size_t SHAPE_CAP = 240000 * 6;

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
	}

	Initialize();
}

Renderer::~Renderer()
{
	if (m_ShapeVBO) glDeleteBuffers(1, &m_ShapeVBO);
	if (m_GlyphVBO) glDeleteBuffers(1, &m_GlyphVBO);
	if (m_FxVBO) glDeleteBuffers(1, &m_FxVBO);
	if (m_PostVBO) glDeleteBuffers(1, &m_PostVBO);
	if (m_ShapeVAO) glDeleteVertexArrays(1, &m_ShapeVAO);
	if (m_GlyphVAO) glDeleteVertexArrays(1, &m_GlyphVAO);
	if (m_FxVAO) glDeleteVertexArrays(1, &m_FxVAO);
	if (m_PostVAO) glDeleteVertexArrays(1, &m_PostVAO);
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

	if (!m_ShapeProg || !m_GlyphProg || !m_PostProg || !m_BloomProg || !m_FxProg) return;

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

	glGenVertexArrays(1, &m_ShapeVAO);
	glGenBuffers(1, &m_ShapeVBO);
	glBindVertexArray(m_ShapeVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_ShapeVBO);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 2));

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

	glBindVertexArray(0);

	glGenQueries(2, m_GpuQuery);

	if (!CreateTargets()) return;

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_DEPTH_TEST);

	m_Initialized = true;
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

	glGenFramebuffers(1, &m_FBO);
	glBindFramebuffer(GL_FRAMEBUFFER, m_FBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_SceneTex, 0);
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
	glClear(GL_COLOR_BUFFER_BIT);

	m_DrawCallsPrev = m_DrawCalls;   // HUD 는 플러시 전에 그려지므로 직전 값을 보여 준다
	m_VertsLastFrame = 0;
	m_DrawCalls = 0;
	m_Q = RQ_GROUND;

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
		FlushShape(i);
		FlushFx(i);
	}

	FlushShape(q);
}

void Renderer::FlushShape(int q)
{
	if (m_SN[q] == 0) return;

	m_VertsLastFrame += (int)(m_SN[q] / 6);

	glBindVertexArray(m_ShapeVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_ShapeVBO);
	glBufferData(GL_ARRAY_BUFFER, m_SN[q] * sizeof(float), m_SB[q], GL_STREAM_DRAW);
	glUseProgram(m_ShapeProg);
	glUniform2f(m_uShapeVP, m_W * 0.5f, m_H * 0.5f);
	glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(m_SN[q] / 6));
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
	glUniform2f(m_uFxVP, m_W * 0.5f, m_H * 0.5f);
	glUniform1f(m_uFxTime, m_Time);
	glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(m_FV[q].size() / 12));
	++m_DrawCalls;
	Profiler::Get().AddCount(CNT_FX_QUADS, (double)(m_FV[q].size() / 72));

	m_FV[q].clear();
}

void Renderer::FlushGlyph(int slot)
{
	if (m_GV[slot].empty() || m_GTex[slot] == 0) return;

	m_VertsLastFrame += (int)(m_GV[slot].size() / 8);

	glBindVertexArray(m_GlyphVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_GlyphVBO);
	glBufferData(GL_ARRAY_BUFFER, m_GV[slot].size() * sizeof(float), m_GV[slot].data(),
				 GL_STREAM_DRAW);
	glUseProgram(m_GlyphProg);
	glUniform2f(m_uGlyphVP, m_W * 0.5f, m_H * 0.5f);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_GTex[slot]);
	glUniform1i(m_uTex, 0);
	glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(m_GV[slot].size() / 8));
	++m_DrawCalls;
	Profiler::Get().AddCount(CNT_GLYPH_QUADS, (double)(m_GV[slot].size() / 48));

	m_GV[slot].clear();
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
		}

		for (int i = 0; i < GLYPH_SLOTS; ++i) m_GV[i].clear();
		return;
	}

	for (int q = 0; q < RQ_COUNT; ++q)
	{
		FlushShape(q);
		FlushFx(q);
	}

	for (int i = 0; i < GLYPH_SLOTS; ++i) FlushGlyph(i);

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
	P.SetCount(CNT_VERTICES, m_VertsLastFrame);
	P.SetCount(CNT_TRIANGLES, m_VertsLastFrame / 3);
}

/* ---------- 도형 ---------- */

void Renderer::Tri(float x0, float y0, float x1, float y1, float x2, float y2, float r, float g,
				   float b, float a)
{
	int q = m_Q;
	if (m_SN[q] + 18 > m_SCap) FlushThrough(q);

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
	if (m_SN[q] + 36 > m_SCap) FlushThrough(q);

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
	if (m_SN[q] + 18 > m_SCap) FlushThrough(q);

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
	size_t need = m.verts.size() * 6;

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
	f.push_back(0.f);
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
	FlushGlyph(0);
	m_GTex[0] = tex;
	m_GSlot = 0;
}

void Renderer::GlyphQuad(float x, float y, float w, float h, float u0, float v0, float u1, float v1,
						 float r, float g, float b, float a)
{
	std::vector<float>& G = m_GV[m_GSlot];

	const float vx[6] = { x, x, x + w, x, x + w, x + w };
	const float vy[6] = { y, y + h, y + h, y, y + h, y };
	const float vu[6] = { u0, u0, u1, u0, u1, u1 };
	const float vv[6] = { v1, v0, v0, v1, v0, v1 };

	for (int i = 0; i < 6; ++i)
	{
		G.push_back(vx[i]);
		G.push_back(vy[i]);
		G.push_back(vu[i]);
		G.push_back(vv[i]);
		G.push_back(r);
		G.push_back(g);
		G.push_back(b);
		G.push_back(a);
	}
}
