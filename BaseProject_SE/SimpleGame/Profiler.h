#pragma once

// 성능 계측기.
//
// 출력은 사람이 아니라 "분석하는 쪽"이 읽기 좋게 맞췄다.
//   - 키는 점으로 구분된 고정 이름 (section.render.terrain.ms)
//   - 값에는 항상 단위가 붙는다 (_ms, _count, _pct)
//   - 구간마다 마지막/평균/최대/점유율을 함께 낸다 (한 프레임의 튐에 속지 않도록)
//   - 어디가 병목인지 hint.* 로 결론을 같이 적는다
//
// I 키로 전체 보고서를 콘솔에 찍고, O 키로 profile.csv 기록을 켠다.

enum ProfSection
{
	PROF_FRAME = 0,

	PROF_SIM,
	PROF_SIM_BEASTS,
	PROF_SIM_MONITOR,       // 모니터 서버 (접속·스냅숏 작성·전송)
	PROF_SIM_AGENTS,        // 주민 시뮬레이션 (결정·길찾기·이동)
	PROF_SIM_COMBAT,
	PROF_SIM_ITEMS,
	PROF_SIM_STREAM,        // 청크 지형 스트리밍
	PROF_SIM_CHUNKPROPS,    // 청크 소품 액터 동기화
	PROF_SIM_SCENE,         // 씬 변환·갱신·정리

	PROF_RENDER,
	PROF_R_VISRANGE,        // 가시 범위와 광원 수집
	PROF_R_COLLECT,         // 씬 순회와 컬링
	PROF_R_SORT,            // 깊이 정렬
	PROF_R_TERRAIN,
	PROF_R_DECALS,
	PROF_R_OBJECTS,
	PROF_R_OVERLAY,
	PROF_R_HUD,
	PROF_R_SUBMIT,          // 정점 업로드와 드로우콜
	PROF_R_POST,            // 블룸과 후처리

	PROF_COUNT
};

enum ProfCounter
{
	CNT_DRAW_CALLS = 0,
	CNT_VERTICES,
	CNT_TRIANGLES,
	CNT_FX_QUADS,
	CNT_GLYPH_QUADS,

	CNT_ACTORS_TOTAL,
	CNT_ACTORS_DRAWN,
	CNT_SUBTREE_CULLED,
	CNT_PROP_ACTORS,
	CNT_LAYER_OBJECTS,

	CNT_TILES_IN_RANGE,
	CNT_TILES_DRAWN,
	CNT_LIGHTS_ACTIVE,

	CNT_CHUNKS_LOADED,
	CNT_ENEMIES_ALIVE,
	CNT_ITEMS_ACTIVE,
	CNT_PARTICLES,

	CNT_COUNT
};

class Profiler
{
public:
	static Profiler& Get();

	void BeginFrame();
	void EndFrame();

	void Begin(int section);
	void End(int section);

	void SetCount(int counter, double v);
	void AddCount(int counter, double v);

	// GPU 시간은 렌더러가 타이머 쿼리로 재서 넣어 준다 (한 프레임 늦게 도착한다)
	void SetGpuMs(double ms);

	void DumpReport();
	void ToggleFileLog();
	bool FileLogging() const { return m_File != 0; }

	double FrameMs() const { return m_Last[PROF_FRAME]; }
	double GpuMs() const { return m_GpuLast; }
	double Fps() const { return m_Fps; }
	int FrameIndex() const { return m_Frame; }

	static const char* SectionKey(int s);
	static const char* CounterKey(int c);

private:
	Profiler();

	static const int WINDOW = 120;   // 통계를 내는 프레임 수 (약 2초)

	void Push(int section, double ms);

	long long m_Start[PROF_COUNT];
	double m_Last[PROF_COUNT];
	double m_Hist[PROF_COUNT][WINDOW];
	int m_HistN;
	int m_HistPos;

	double m_Count[CNT_COUNT];

	double m_GpuLast;
	double m_GpuHist[WINDOW];

	double m_Fps;
	double m_FpsAcc;
	int m_FpsFrames;

	int m_Frame;
	long long m_Freq;
	void* m_File;
	int m_RowsSinceFlush;
};

// 범위를 벗어나면 자동으로 끝나는 계측 구간
struct ProfScope
{
	explicit ProfScope(int section) : m_S(section) { Profiler::Get().Begin(m_S); }
	~ProfScope() { Profiler::Get().End(m_S); }

private:
	int m_S;
};

#define PROF_CAT2(a, b) a##b
#define PROF_CAT(a, b) PROF_CAT2(a, b)
#define PROFILE_SCOPE(sec) ProfScope PROF_CAT(profScope_, __LINE__)(sec)
