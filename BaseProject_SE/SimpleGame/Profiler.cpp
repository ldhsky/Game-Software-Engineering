#include "stdafx.h"
#include "Profiler.h"

#include <windows.h>

#include <cstdio>

static const char* SECTION_KEYS[PROF_COUNT] = {
	"frame",
	"sim",
	"sim.beasts",
	"sim.monitor",
	"sim.agents",
	"sim.combat",
	"sim.items",
	"sim.world_stream",
	"sim.chunk_props",
	"sim.scene_update",
	"render",
	"render.visible_range",
	"render.scene_collect",
	"render.scene_sort",
	"render.terrain",
	"render.decals",
	"render.objects",
	"render.overlay",
	"render.hud",
	"render.submit",
	"render.post",
};

static const char* COUNTER_KEYS[CNT_COUNT] = {
	"draw_calls",
	"vertices",
	"triangles",
	"fx_quads",
	"glyph_quads",
	"actors_total",
	"actors_drawn",
	"subtree_culled",
	"prop_actors",
	"layer_objects_drawn",
	"tiles_in_range",
	"tiles_drawn",
	"lights_active",
	"chunks_loaded",
	"enemies_alive",
	"items_active",
	"particles",
};

const char* Profiler::SectionKey(int s)
{
	return (s >= 0 && s < PROF_COUNT) ? SECTION_KEYS[s] : "?";
}

const char* Profiler::CounterKey(int c)
{
	return (c >= 0 && c < CNT_COUNT) ? COUNTER_KEYS[c] : "?";
}

Profiler& Profiler::Get()
{
	static Profiler p;
	return p;
}

Profiler::Profiler()
{
	LARGE_INTEGER f;
	QueryPerformanceFrequency(&f);
	m_Freq = f.QuadPart;

	for (int i = 0; i < PROF_COUNT; ++i)
	{
		m_Start[i] = 0;
		m_Last[i] = 0.0;

		for (int k = 0; k < WINDOW; ++k) m_Hist[i][k] = 0.0;
	}

	for (int i = 0; i < CNT_COUNT; ++i) m_Count[i] = 0.0;
	for (int k = 0; k < WINDOW; ++k) m_GpuHist[k] = 0.0;

	m_HistN = 0;
	m_HistPos = 0;
	m_GpuLast = 0.0;
	m_Fps = 0.0;
	m_FpsAcc = 0.0;
	m_FpsFrames = 0;
	m_Frame = 0;
	m_File = 0;
	m_RowsSinceFlush = 0;
}

static long long Now()
{
	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	return t.QuadPart;
}

void Profiler::Begin(int section)
{
	if (section < 0 || section >= PROF_COUNT) return;

	m_Start[section] = Now();
}

void Profiler::End(int section)
{
	if (section < 0 || section >= PROF_COUNT || m_Start[section] == 0) return;

	double ms = (double)(Now() - m_Start[section]) * 1000.0 / (double)m_Freq;

	// 한 프레임에 여러 번 호출되는 구간은 합산한다 (예: 여러 액터가 같은 구간을 쓴다)
	m_Last[section] += ms;
	m_Start[section] = 0;
}

void Profiler::SetCount(int c, double v)
{
	if (c >= 0 && c < CNT_COUNT) m_Count[c] = v;
}

void Profiler::AddCount(int c, double v)
{
	if (c >= 0 && c < CNT_COUNT) m_Count[c] += v;
}

void Profiler::SetGpuMs(double ms)
{
	m_GpuLast = ms;
}

void Profiler::BeginFrame()
{
	++m_Frame;

	for (int i = 0; i < PROF_COUNT; ++i)
	{
		m_Last[i] = 0.0;
		m_Start[i] = 0;
	}

	for (int i = 0; i < CNT_COUNT; ++i) m_Count[i] = 0.0;

	Begin(PROF_FRAME);
}

void Profiler::Push(int section, double ms)
{
	m_Hist[section][m_HistPos] = ms;
}

void Profiler::EndFrame()
{
	End(PROF_FRAME);

	for (int i = 0; i < PROF_COUNT; ++i) Push(i, m_Last[i]);

	m_GpuHist[m_HistPos] = m_GpuLast;

	m_HistPos = (m_HistPos + 1) % WINDOW;
	if (m_HistN < WINDOW) ++m_HistN;

	m_FpsAcc += m_Last[PROF_FRAME] / 1000.0;
	++m_FpsFrames;

	if (m_FpsAcc >= 0.4)
	{
		m_Fps = m_FpsFrames / m_FpsAcc;
		m_FpsAcc = 0.0;
		m_FpsFrames = 0;
	}

	if (m_File)
	{
		FILE* f = (FILE*)m_File;
		fprintf(f, "%d,%.3f,%.3f", m_Frame, m_Last[PROF_FRAME], m_GpuLast);

		for (int i = 1; i < PROF_COUNT; ++i) fprintf(f, ",%.3f", m_Last[i]);
		for (int i = 0; i < CNT_COUNT; ++i) fprintf(f, ",%.0f", m_Count[i]);

		fprintf(f, "\n");

		if (++m_RowsSinceFlush >= 120)
		{
			fflush(f);
			m_RowsSinceFlush = 0;
		}
	}
}

static void Stats(const double* hist, int n, double* avg, double* mx)
{
	double s = 0.0;
	double m = 0.0;

	for (int i = 0; i < n; ++i)
	{
		s += hist[i];
		if (hist[i] > m) m = hist[i];
	}

	*avg = (n > 0) ? s / n : 0.0;
	*mx = m;
}

void Profiler::DumpReport()
{
	int n = m_HistN;
	if (n <= 0) return;

	double frameAvg, frameMax;
	Stats(m_Hist[PROF_FRAME], n, &frameAvg, &frameMax);

	double gpuAvg, gpuMax;
	Stats(m_GpuHist, n, &gpuAvg, &gpuMax);

	printf("\n=== GSW PROFILE ===\n");
	printf("schema=gsw.profile.v1\n");
	printf("window.frames=%d\n", n);
	printf("frame.index=%d\n", m_Frame);
	printf("frame.fps=%.1f\n", m_Fps);
	printf("frame.cpu_ms last=%.2f avg=%.2f max=%.2f\n", m_Last[PROF_FRAME], frameAvg, frameMax);
	printf("frame.gpu_ms last=%.2f avg=%.2f max=%.2f\n", m_GpuLast, gpuAvg, gpuMax);

	// 구간별 — 점유율은 프레임 평균 대비
	int top = -1;
	double topAvg = 0.0;

	for (int i = 1; i < PROF_COUNT; ++i)
	{
		double a, m;
		Stats(m_Hist[i], n, &a, &m);

		double share = (frameAvg > 0.0001) ? (a / frameAvg * 100.0) : 0.0;
		printf("section.%s.ms last=%.2f avg=%.2f max=%.2f share_pct=%.1f\n", SECTION_KEYS[i],
			   m_Last[i], a, m, share);

		// 상위 구간은 포함 관계가 없는 잎 구간에서만 고른다
		bool leaf = (i != PROF_SIM && i != PROF_RENDER);
		if (leaf && a > topAvg)
		{
			topAvg = a;
			top = i;
		}
	}

	for (int i = 0; i < CNT_COUNT; ++i) printf("counter.%s=%.0f\n", COUNTER_KEYS[i], m_Count[i]);

	// 파생 지표 — 비용의 밀도를 본다
	double tiles = m_Count[CNT_TILES_DRAWN];
	double tris = m_Count[CNT_TRIANGLES];
	double actorsDrawn = m_Count[CNT_ACTORS_DRAWN];
	double actorsTotal = m_Count[CNT_ACTORS_TOTAL];

	printf("derived.triangles_per_tile=%.1f\n", tiles > 0 ? tris / tiles : 0.0);
	printf("derived.triangles_per_drawcall=%.0f\n",
		   m_Count[CNT_DRAW_CALLS] > 0 ? tris / m_Count[CNT_DRAW_CALLS] : 0.0);
	printf("derived.actor_cull_ratio_pct=%.1f\n",
		   actorsTotal > 0 ? (1.0 - actorsDrawn / actorsTotal) * 100.0 : 0.0);
	printf("derived.cpu_gpu_ratio=%.2f\n", gpuAvg > 0.01 ? frameAvg / gpuAvg : 0.0);

	// 결론
	const char* bound = "unknown";
	if (gpuAvg > 0.01)
	{
		if (frameAvg > gpuAvg * 1.35)
			bound = "cpu";
		else if (gpuAvg > frameAvg * 0.85)
			bound = "gpu";
		else
			bound = "balanced";
	}

	printf("hint.bound=%s\n", bound);
	printf("hint.top_section=%s\n", top >= 0 ? SECTION_KEYS[top] : "none");
	printf("hint.top_section_ms=%.2f\n", topAvg);
	printf("hint.top_section_share_pct=%.1f\n", frameAvg > 0.0001 ? topAvg / frameAvg * 100.0 : 0.0);
	printf("hint.budget_ms_at_60fps=16.67\n");
	printf("hint.over_budget=%s\n", frameAvg > 16.67 ? "true" : "false");
	printf("=== END PROFILE ===\n");
}

void Profiler::ToggleFileLog()
{
	if (m_File)
	{
		fclose((FILE*)m_File);
		m_File = 0;
		printf("\nprofile.csv 기록을 멈췄다.\n");
		return;
	}

	FILE* f = 0;
	if (fopen_s(&f, "profile.csv", "w") != 0 || !f)
	{
		printf("\nprofile.csv 를 열 수 없다.\n");
		return;
	}

	fprintf(f, "frame,frame_cpu_ms,frame_gpu_ms");
	for (int i = 1; i < PROF_COUNT; ++i) fprintf(f, ",%s_ms", SECTION_KEYS[i]);
	for (int i = 0; i < CNT_COUNT; ++i) fprintf(f, ",%s", COUNTER_KEYS[i]);
	fprintf(f, "\n");

	m_File = f;
	m_RowsSinceFlush = 0;
	printf("\nprofile.csv 에 프레임마다 기록한다.\n");
}
