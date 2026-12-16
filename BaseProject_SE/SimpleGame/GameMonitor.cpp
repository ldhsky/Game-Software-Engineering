#include "stdafx.h"
#include "Game.h"
#include "Monitor.h"
#include "Renderer.h"

#include <windows.h>

#include <cmath>

// 모니터로 나가는 메시지. 형식은 docs/MONITOR.md 의 gsw.monitor.v1 이다.
// 필드를 지우거나 뜻을 바꾸면 버전을 올린다. 더하는 것은 자유다 — 모니터는 모르는 필드를 무시한다.

static const char* const SCHEMA = "gsw.monitor.v1";
static const char* const WORLD_ID = "gsw-ldh";

// 기계가 읽는 id. 화면에 쓰는 한국어 이름은 hello 의 labels 로 따로 보낸다.
static const char* const GOAL_ID[GOAL_COUNT] = { "idle",	  "eat",  "sleep",		 "work",   "socialize", "trade",
												 "seek_help", "flee", "investigate", "report", "defend", "confront", "steal", "arrest", "jailed", "journey",
												 "fish", "hunt", "tell" };
static const char* const FACT_ID[FK_COUNT] = { "theft", "brawl", "arrest", "beast", "player" };
static const char* const STATE_ID[5] = { "idle", "travel", "perform", "inside", "downed" };
static const char* const NEED_ID[NEED_COUNT] = { "hunger", "fatigue", "safety", "money", "belonging", "meaning" };
static const char* const TRAIT_ID[TRAIT_COUNT] = { "greed",		 "piety",	   "courage",  "compassion",
												   "discipline", "curiosity", "suspicion" };
static const char* const FACTION_ID[FACTION_COUNT] = { "guild", "church", "village", "debtor" };
static const char* const AGE_ID[3] = { "child", "adult", "elder" };
static const char* const BUILD_ID[4] = { "thin", "normal", "stocky", "heavy" };
static const char* const BEAST_ID[BK_COUNT] = { "wolf", "deer", "panther", "fox" };
static const char* const STATE_KR[5] = { "대기", "이동", "수행", "실내", "쓰러짐" };

void Game::MonitorHelloCb(void* ctx, JsonWriter& w)
{
	((Game*)ctx)->WriteMonitorHello(w);
}

void Game::MonitorSnapshotCb(void* ctx, JsonWriter& w)
{
	((Game*)ctx)->WriteMonitorSnapshot(w);
}

// 주민이 속한 마을 — 사는 마을. 지금 있는 곳은 at 으로 따로 보낸다
static int VillageOf(const Agent& a)
{
	return a.village;
}

static void WriteLabels(JsonWriter& w, const char* key, const char* const* ids, const char* (*name)(int), int n)
{
	w.Key(key);
	w.BeginObject();

	for (int i = 0; i < n; ++i) w.KStr(ids[i], name(i));

	w.EndObject();
}

static const char* StateName(int s)
{
	return (s >= 0 && s < 5) ? STATE_KR[s] : "?";
}

void Game::WriteMonitorHello(JsonWriter& w)
{
	bool village = (m_Mode == MODE_TUTORIAL);

	w.BeginObject();
	w.KStr("schema", SCHEMA);
	w.KStr("type", "hello");

	w.Key("world");
	w.BeginObject();
	w.KStr("id", WORLD_ID);
	w.KStr("name", village ? "등가의 장부 · 시작 마을" : "등가의 장부 · 첫 레벨");
	w.KStr("mode", village ? "village" : "level1");
	w.KInt("port", m_Monitor.Port());
	w.KInt("pid", (long long)GetCurrentProcessId());
	w.EndObject();

	// 지도 범위 (타일). 모니터가 미니맵 축척을 여기서 정한다
	w.Key("bounds");
	w.BeginObject();

	if (village)
	{
		// 마을 다섯 곳과 그 사이 큰길이 모두 들어가도록
		float x0 = 0.f, y0 = 0.f, x1 = 0.f, y1 = 0.f;

		for (int v = 0; v < World_VillageCount(); ++v)
		{
			const Village& vi = World_Village(v);
			x0 = fminf(x0, vi.x - SimNav::HALF);
			y0 = fminf(y0, vi.y - SimNav::HALF);
			x1 = fmaxf(x1, vi.x + SimNav::HALF);
			y1 = fmaxf(y1, vi.y + SimNav::HALF);
		}

		w.KInt("minX", (int)x0);
		w.KInt("minY", (int)y0);
		w.KInt("maxX", (int)x1);
		w.KInt("maxY", (int)y1);
	}
	else
	{
		w.KInt("minX", 0);
		w.KInt("minY", 0);
		w.KInt("maxX", LEVEL_W);
		w.KInt("maxY", LEVEL_H);
	}

	w.EndObject();

	w.Key("villages");
	w.BeginArray();

	for (int v = 0; village && v < World_VillageCount(); ++v)
	{
		const Village& vi = World_Village(v);
		w.BeginObject();
		w.KInt("id", v);
		w.KStr("key", vi.key);
		w.KStr("name", vi.name);
		w.KNum("x", vi.x, 1);
		w.KNum("y", vi.y, 1);
		w.KNum("radius", vi.radius, 1);
		w.KNum("safeRadius", VILLAGE_SAFE_R, 1);
		w.EndObject();
	}

	w.EndArray();

	// 큰길 — 시작 마을 성문에서 바깥 마을 성문까지. 지도에 선으로 긋는다 (8타일마다 한 점)
	w.Key("roads");
	w.BeginArray();

	for (int v = 1; village && v < World_VillageCount(); ++v)
	{
		int dir = World_VillageDir(v);
		float ax, ay, bx, by;
		World_Gate(0, dir, &ax, &ay);
		World_Gate(v, dir ^ 1, &bx, &by);

		bool ew = (dir == 2 || dir == 3);
		int a0 = (int)(ew ? ax : ay), a1 = (int)(ew ? bx : by);
		int step = (a1 > a0) ? 8 : -8;

		w.BeginArray();

		for (int t = a0;; t += step)
		{
			bool last = (step > 0) ? (t >= a1) : (t <= a1);
			if (last) t = a1;

			w.BeginArray();
			w.Num(ew ? (float)t : (float)World_RoadX(t), 0);
			w.Num(ew ? (float)World_RoadY(t) : (float)t, 0);
			w.EndArray();

			if (last) break;
		}

		w.EndArray();
	}

	w.EndArray();

	w.Key("buildings");
	w.BeginArray();

	for (int i = 0; village && i < World_BuildingCount(); ++i)
	{
		const Building& b = World_Building(i);
		w.BeginObject();
		w.KInt("x", b.x);
		w.KInt("y", b.y);
		w.KStr("name", b.name ? b.name : "집");
		w.KBool("home", b.place == PL_HOME);
		w.EndObject();
	}

	w.EndArray();

	// 한국어 이름표 — 모니터는 id 만 알고 이름은 월드가 정한다
	w.Key("labels");
	w.BeginObject();
	WriteLabels(w, "goal", GOAL_ID, GoalName, GOAL_COUNT);
	WriteLabels(w, "state", STATE_ID, StateName, 5);
	WriteLabels(w, "need", NEED_ID, NeedName, NEED_COUNT);
	WriteLabels(w, "trait", TRAIT_ID, TraitName, TRAIT_COUNT);
	WriteLabels(w, "faction", FACTION_ID, FactionName, FACTION_COUNT);
	WriteLabels(w, "age", AGE_ID, AgeName, 3);
	WriteLabels(w, "build", BUILD_ID, BuildName, 4);
	WriteLabels(w, "mob", BEAST_ID, BeastName, BK_COUNT);
	w.EndObject();

	w.EndObject();
}

void Game::WriteMonitorSnapshot(JsonWriter& w)
{
	static long long seq = 0;
	bool village = (m_Mode == MODE_TUTORIAL);
	const WorldClock& c = m_Sim.Clock();

	w.BeginObject();
	w.KStr("schema", SCHEMA);
	w.KStr("type", "snapshot");
	w.KInt("seq", ++seq);
	w.KStr("worldId", WORLD_ID);
	w.KStr("mode", village ? "village" : "level1");
	w.KNum("uptime", m_Time, 1);

	int clues = 0;
	for (int c = 0; c < CL_COUNT; ++c)
		if (m_Story.clue[c]) ++clues;

	w.Key("story");
	w.BeginObject();
	w.KInt("chapter", m_Story.chapter);
	w.KStr("chapterName", ChapterName(m_Story.chapter));
	w.KInt("clues", clues);
	w.KStr("ending", EndingName(m_Story.ending));
	w.EndObject();

	w.Key("clock");
	w.BeginObject();
	w.KInt("day", c.day);
	w.KInt("minute", c.minute);
	w.KInt("speed", m_Sim.Speed());
	w.EndObject();

	/* 플레이어 */
	const Standing& st = m_Sim.Player();

	w.Key("player");
	w.BeginObject();
	w.KNum("x", m_PX);
	w.KNum("y", m_PY);
	w.KInt("hp", m_Stats.hp);
	w.KInt("maxHp", m_Stats.maxHp);
	w.KInt("level", m_Stats.level);
	w.KInt("xp", m_Stats.xp);
	w.KInt("xpNext", m_Stats.xpNext);
	w.KInt("kills", m_Stats.kills);
	w.KInt("village", m_Sim.PlayerVillage());
	w.KStr("wanted", m_Sim.PlayerCrime() >= 0 ? LawOf(m_Sim.PlayerCrime()).name : "");
	w.KBool("jailed", m_Jailed);
	w.KNum("karma", st.karma, 1);
	w.KNum("infamy", st.infamy, 1);
	w.Key("affinity");
	w.BeginObject();

	for (int f = 0; f < FACTION_COUNT; ++f) w.KNum(FACTION_ID[f], m_Sim.EffAffinity(f), 1);

	w.EndObject();
	w.EndObject();

	/* 몹 집계 — 마을 위협 계산에도 쓴다 */
	int mobTotal[BK_COUNT] = { 0 }, mobAlive[BK_COUNT] = { 0 };
	int alive = 0, hostile = 0, hunting = 0;

	for (int i = 0; i < m_Beasts.Count(); ++i)
	{
		const Beast& b = m_Beasts.At(i);
		int k = (b.kind >= 0 && b.kind < BK_COUNT) ? b.kind : 0;

		++mobTotal[k];
		if (!b.alive) continue;

		++mobAlive[k];
		++alive;
		if (b.hostile) ++hostile;
		if (b.hostile && b.prey != -2) ++hunting;
	}

	int npcN = village ? m_Sim.Count() : 0;
	int hostileNpc = 0;

	for (int i = 0; i < npcN; ++i)
		if (m_Sim.HostileToPlayer(i)) ++hostileNpc;

	w.Key("counts");
	w.BeginObject();
	w.KInt("npc", npcN);
	w.KInt("npcOutside", village ? npcN - m_Sim.CountState(ST_INSIDE) - m_Sim.DeadCount() : 0);
	w.KInt("npcDowned", village ? m_Sim.CountState(ST_DOWNED) : 0);
	w.KInt("npcDead", village ? m_Sim.DeadCount() : 0);
	w.KInt("npcHostile", village ? hostileNpc : 0);
	w.KInt("prisoners", village ? m_Sim.CountPrisoners() : 0);
	w.KInt("wanted", village ? m_Sim.CountWanted() : 0);
	w.KInt("travelers", village ? m_Sim.TravelerCount() : 0);
	w.KInt("mob", m_Beasts.Count());
	w.KInt("mobAlive", alive);
	w.KInt("mobHostile", hostile);
	w.KInt("mobHunting", hunting);
	w.EndObject();

	/* 마을별 */
	w.Key("villages");
	w.BeginArray();

	for (int v = 0; village && v < World_VillageCount(); ++v)
	{
		const Village& vi = World_Village(v);
		int pop = 0, byState[5] = { 0 }, byGoal[GOAL_COUNT] = { 0 }, byFaction[FACTION_COUNT] = { 0 };
		float needSum[NEED_COUNT] = { 0 }, hpSum = 0.f, attSum = 0.f;
		long long wealth = 0;

		for (int i = 0; i < m_Sim.Count(); ++i)
		{
			const Agent& a = m_Sim.At(i);
			if (!a.alive || VillageOf(a) != v) continue;

			++pop;
			if (a.state >= 0 && a.state < 5) ++byState[a.state];
			if (a.state != ST_DOWNED && a.goal >= 0 && a.goal < GOAL_COUNT) ++byGoal[a.goal];
			if (a.faction >= 0 && a.faction < FACTION_COUNT) ++byFaction[a.faction];

			for (int n = 0; n < NEED_COUNT; ++n) needSum[n] += a.need[n];

			hpSum += a.maxHp > 0.f ? a.hp / a.maxHp : 0.f;
			attSum += m_Sim.Attitude(i);
			wealth += a.wealth;
		}

		// 울타리 근처의 사나운 짐승
		int hostileNear = 0;
		float nearest = 9999.f;

		for (int i = 0; i < m_Beasts.Count(); ++i)
		{
			const Beast& b = m_Beasts.At(i);
			if (!b.alive || !b.hostile) continue;

			float d = sqrtf((b.x - vi.x) * (b.x - vi.x) + (b.y - vi.y) * (b.y - vi.y)) - vi.radius;
			if (d < nearest) nearest = d;
			if (d < 6.f) ++hostileNear;
		}

		float inv = pop > 0 ? 1.f / pop : 0.f;

		w.BeginObject();
		w.KInt("id", v);
		w.KStr("key", vi.key);
		w.KStr("name", vi.name);
		w.KInt("population", pop);

		w.Key("byState");
		w.BeginObject();
		for (int s = 0; s < 5; ++s) w.KInt(STATE_ID[s], byState[s]);
		w.EndObject();

		w.Key("byGoal");
		w.BeginObject();
		for (int g = 0; g < GOAL_COUNT; ++g) w.KInt(GOAL_ID[g], byGoal[g]);
		w.EndObject();

		w.Key("byFaction");
		w.BeginObject();
		for (int f = 0; f < FACTION_COUNT; ++f) w.KInt(FACTION_ID[f], byFaction[f]);
		w.EndObject();

		w.Key("needsAvg");
		w.BeginObject();
		for (int n = 0; n < NEED_COUNT; ++n) w.KNum(NEED_ID[n], needSum[n] * inv, 1);
		w.EndObject();

		w.KNum("hpAvgPct", hpSum * inv * 100.f, 1);
		w.KNum("attitudeAvg", attSum * inv, 1);
		w.KInt("wealth", wealth);

		w.Key("threat");
		w.BeginObject();
		w.KInt("hostileNear", hostileNear);
		w.KNum("nearestDist", nearest > 9000.f ? -1.f : nearest, 1);
		w.EndObject();

		// 분위기 — 행복·불안·치안과 소문
		VillageMood md;
		m_Sim.Mood(v, &md);

		w.Key("mood");
		w.BeginObject();
		w.KStr("label", md.label);
		w.KNum("happiness", md.happiness, 0);
		w.KNum("fear", md.fear, 0);
		w.KNum("order", md.order, 0);
		w.KInt("present", md.present);
		w.KInt("away", md.away);
		w.KInt("visitors", md.visitors);
		w.KInt("dead", md.dead);
		w.KInt("wanted", md.wanted);
		w.KInt("prisoners", md.prisoners);
		w.KInt("rumors", md.rumors);
		w.KInt("incidents", md.incidents);
		w.KNum("playerInfamy", md.infamy, 1);
		w.KStr("playerWanted", md.playerCrime >= 0 ? LawOf(md.playerCrime).name : "");
		w.EndObject();

		w.EndObject();
	}

	w.EndArray();

	/* 주민 */
	w.Key("agents");
	w.BeginArray();

	for (int i = 0; i < npcN; ++i)
	{
		const Agent& a = m_Sim.At(i);
		if (!a.alive) continue;

		w.BeginObject();
		w.KInt("id", a.id);
		w.KStr("name", a.name);
		w.KStr("role", RoleOf(a.role).id);
		w.KStr("roleName", RoleOf(a.role).title);
		w.KStr("faction", FACTION_ID[a.faction]);
		w.KInt("village", VillageOf(a));
		w.KInt("at", a.at);
		if (a.goal == GOAL_JOURNEY) w.KInt("journey", a.jStage);
		w.KBool("authored", a.authored >= 0);
		w.KStr("age", AGE_ID[a.age]);
		w.KStr("build", BUILD_ID[a.build]);
		w.KNum("height", a.height);
		w.KNum("vigor", a.vigor, 0);
		w.KNum("x", a.x);
		w.KNum("y", a.y);
		w.KStr("state", STATE_ID[a.state]);
		w.KStr("goal", GOAL_ID[a.goal]);
		w.KNum("hp", a.hp, 0);
		w.KNum("maxHp", a.maxHp, 0);
		w.KInt("wealth", a.wealth);
		w.KNum("attitude", m_Sim.Attitude(i), 0);
		w.KBool("nightShift", a.nightShift);
		w.KBool("hostile", m_Sim.HostileToPlayer(i));
		if (a.crime >= 0) w.KStr("crime", LawOf(a.crime).name);
		if (a.goal == GOAL_JAILED) w.KNum("jailMin", a.jailT, 0);

		if (a.target >= 0 && a.goal == GOAL_SOCIALIZE) w.KStr("with", m_Sim.At(a.target).name);
		if (a.threat >= 0) w.KNum("threatDist", a.threatDist, 1);
		if (a.sayT > 0.f) w.KStr("say", a.say);

		// 배열 순서는 hello 의 labels 순서와 같다
		w.Key("traits");
		w.BeginArray();
		for (int k = 0; k < TRAIT_COUNT; ++k) w.Num(a.trait[k], 0);
		w.EndArray();

		w.Key("needs");
		w.BeginArray();
		for (int k = 0; k < NEED_COUNT; ++k) w.Num(a.need[k], 0);
		w.EndArray();

		w.EndObject();
	}

	w.EndArray();

	/* 몹 */
	w.Key("mobs");
	w.BeginObject();

	w.Key("byKind");
	w.BeginObject();

	for (int k = 0; k < BK_COUNT; ++k)
	{
		w.Key(BEAST_ID[k]);
		w.BeginObject();
		w.KInt("alive", mobAlive[k]);
		w.KInt("total", mobTotal[k]);
		w.EndObject();
	}

	w.EndObject();

	// 살아 있는 것만. 지도에 점을 찍는 데 쓴다
	w.Key("list");
	w.BeginArray();

	for (int i = 0; i < m_Beasts.Count(); ++i)
	{
		const Beast& b = m_Beasts.At(i);
		if (!b.alive) continue;

		w.BeginObject();
		w.KInt("id", i);
		w.KStr("kind", BEAST_ID[(b.kind >= 0 && b.kind < BK_COUNT) ? b.kind : 0]);
		w.KNum("x", b.x, 1);
		w.KNum("y", b.y, 1);
		w.KInt("hp", b.hp);
		w.KInt("maxHp", b.maxHp);
		w.KBool("hostile", b.hostile);

		// 노리는 대상: player / 주민 id / 없음
		if (b.prey == -1)
			w.KStr("prey", "player");
		else if (b.prey >= 0)
			w.KInt("prey", b.prey);

		w.EndObject();
	}

	w.EndArray();
	w.EndObject();

	/* 소문 — 최근 것부터. known 은 이 소문이 닿은 마을 번호들 */
	w.Key("rumors");
	w.BeginArray();

	int order[SimWorld::FACT_CAP];
	int fn = 0;

	for (int f = 0; village && f < SimWorld::FACT_CAP; ++f)
		if (m_Sim.FactAt(f).used) order[fn++] = f;

	// 순번 내림차순 — 64개뿐이라 단순 삽입 정렬
	for (int i = 1; i < fn; ++i)
	{
		int k = order[i], j = i - 1;
		while (j >= 0 && m_Sim.FactAt(order[j]).seq < m_Sim.FactAt(k).seq)
		{
			order[j + 1] = order[j];
			--j;
		}
		order[j + 1] = k;
	}

	for (int i = 0; i < fn && i < 24; ++i)
	{
		const Fact& ft = m_Sim.FactAt(order[i]);
		w.BeginObject();
		w.KInt("seq", ft.seq);
		w.KStr("kind", FACT_ID[(ft.kind >= 0 && ft.kind < FK_COUNT) ? ft.kind : 0]);
		w.KInt("village", ft.village);
		w.KInt("stamp", ft.stamp);
		w.KStr("text", ft.text);
		if (ft.crime >= 0) w.KStr("crime", LawOf(ft.crime).name);
		w.KBool("resolved", ft.resolved);

		w.Key("known");
		w.BeginArray();
		for (int v = 0; v < World_VillageCount(); ++v)
			if (ft.known & (1u << v)) w.Int(v);
		w.EndArray();

		w.EndObject();
	}

	w.EndArray();

	/* 최근 사건 — seq 로 모니터가 중복을 거른다 */
	w.Key("events");
	w.BeginArray();

	int en = village ? m_Sim.EventCount() : 0;
	if (en > 20) en = 20;

	for (int k = en - 1; k >= 0; --k)
	{
		const SimEvent& e = m_Sim.EventAt(k);
		w.BeginObject();
		w.KInt("seq", e.seq);
		w.KInt("day", e.day);
		w.KInt("minute", e.minute);
		w.KStr("text", e.text);
		w.KInt("village", e.village);
		w.EndObject();
	}

	w.EndArray();

	/* 성능 */
	w.Key("perf");
	w.BeginObject();
	w.KNum("fps", m_Fps, 1);
	w.KInt("drawCalls", m_R ? m_R->DrawCalls() : 0);
	w.KInt("actors", m_Scene.ActorCount());
	w.KInt("actorsDrawn", m_Scene.DrawnCount());
	w.KInt("monitorClients", m_Monitor.StreamClients());
	w.KInt("snapshotBytes", m_Monitor.LastBytes());
	w.EndObject();

	w.EndObject();
}
