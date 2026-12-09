#pragma once

#include <vector>

#include "Farm.h"
#include "SimNav.h"
#include "SimTypes.h"
#include "World.h"

class World;
class Beasts;

// SIMULATION.md 2절. 실시간 1초 = 게임 2분. 배속은 SimWorld 가 곱한다.
struct WorldClock
{
	int day = 1;
	int minute = 6 * 60 + 30;
	float carry = 0.f;
	float minutesPerSecond = 2.f;

	int Hour() const { return minute / 60; }
};

// REPUTATION.md 1절 — 플레이어와 주민이 같은 모양을 쓴다
struct Standing
{
	float karma;
	float infamy;
	float affinity[FACTION_COUNT];
};

enum AgentState
{
	ST_IDLE = 0,   // 결정을 기다린다
	ST_TRAVEL,	   // 목적지로 걷는 중
	ST_PERFORM,	   // 목적지에서 행동 중
	ST_INSIDE,	   // 건물 안. 화면에 없다
	ST_DOWNED	   // 쓰러짐. 짐승이 더는 노리지 않는다
};

struct Agent
{
	int id;
	char name[48];
	int role;
	int faction;
	int authored;	// World::npcs 인덱스. 시드로 만든 주민은 -1

	// 신체 (WORLD.md 신체 절)
	int age;
	int build;
	float height;
	float vigor;	// 0..100. 걸음·완력·지구력
	float hp, maxHp;
	float cloth[3];
	int hat;

	float trait[TRAIT_COUNT];
	float need[NEED_COUNT];
	float recent[GOAL_COUNT];	// 방금 한 일을 또 고르지 않게 하는 감쇠

	// 위치와 걸음
	float x, y;
	float dirX, dirY;
	float walk;
	bool moving;

	int home;	// 건물 인덱스
	float homeX, homeY;
	bool nightShift;

	// 마을 — 사는 곳과 지금 있는 곳. 길 위에 있으면 at 은 -1
	int village;
	int at;

	// 여정 (GOAL_JOURNEY). 0 없음 1 가는 길 2 머무는 중 3 돌아오는 길
	int jStage;
	int jDest;
	int jCorr;			// 지나는 큰길 — 시작 마을이 아닌 쪽 마을 번호
	int lastTrip;		// 마지막으로 떠난 시각 (게임 분, 1일 0시 기준)

	// 아는 소문 — 비트 하나가 SimWorld 소문 칸 하나. counted 는 악명에 이미 반영한 것
	unsigned long long knows;
	unsigned long long counted;

	// 결정과 행동
	int goal;
	int state;
	float actTimer;		// 이번 행동의 남은 시간 (게임 분)
	float goalLeft;		// 목표 전체의 남은 시간 (게임 분). 여러 곳을 도는 일에 쓴다
	int target;			// 상대 에이전트 또는 짐승. 없으면 -1
	float goalX, goalY;
	std::vector<int> path;
	int pathPos;
	float repath;		// 움직이는 상대를 쫓을 때 경로를 다시 찾는 간격 (실제 초)
	float hitCd;
	int patrol;

	// 위협 — 가장 가까운 사나운 짐승
	int threat;
	float threatDist;
	float sawThreat;	// 마지막으로 위협을 본 뒤 흐른 게임 분

	int wealth;
	float wageAcc;		// 시급을 분 단위로 쌓는다
	bool wantInside;	// 도착하면 건물 안으로 들어간다
	int crime;			// 수배 중인 죄 (Crime). -1 없음
	float jailT;		// 남은 형기 (게임 분)
	int deficit;		// 결손 — 0 없음, 1 숙련(연장을 기억하지 못함)
	float provoked;		// 플레이어에게 맞았거나 맞는 것을 보고 화가 난 남은 시간 (게임 분)
	float sawViolence;	// 플레이어의 폭력을 본 뒤 겁먹은 남은 시간 (게임 분)
	float alarmCd;		// 위협 재평가 간격 (실제 초)
	bool alive;
	bool held;			// 대화 중
	unsigned int seed;
	int tickSlot;

	// 낚시·사냥 — 성격과 직업으로 정해지는 취미. like 0 이면 하지 않는다 (0..1)
	float fishLike, fishSkill;
	float huntLike, huntSkill;
	int fishN;			// 들고 있는 물고기 수
	int fishKind[6];	// 들고 있는 물고기 종류 (Fish.h 순서)
	int fishSpot;		// 낚시 자리 번호. -1 없음
	int carry;			// 1 이면 잡은 물고기를 집으로 가져가는 중
	int pet;			// 길들인 짐승 (BeastKind). -1 없음
	int report;			// 순찰병에게 알릴 플레이어의 죄 (소문 칸). -1 없음

	// 농사 — 농부가 지금 손보는 밭 칸과 하는 일 (1 심기·고르기 2 물 주기 3 거두기), 일한 시간
	int plot;
	int farmAct;
	float farmT;

	// 현상금 — 플레이어가 밧줄로 묶어 끌고 다니는 중이면 1
	int bound;

	// 연출
	char say[80];
	float sayT;
	float fxT;			// 타격 효과 잔여 시간
	float fxX, fxY;
};

struct SimEvent
{
	int seq;	// 1부터 늘어나는 순번. 모니터가 중복을 거른다
	int day, minute;
	int village;	// 일어난 마을. -1 이면 마을과 상관없는 알림
	char text[160];
};

// 소문 한 건. 마을 비트(known)는 그 마을에 아는 사람이 와 있었던 적이 있는가
struct Fact
{
	bool used;
	int seq;
	int kind;			// FactKind
	int village;		// 일어난 마을
	int subject;		// 한 사람. 플레이어면 -1
	int crime;			// 수배 사유. 없으면 -1
	bool resolved;		// 죗값을 치렀다 — 더는 수배 사유가 아니다
	float infamy;		// 마을 사람 모두가 알게 되면 오르는 악명
	int stamp;			// 일어난 시각 (게임 분)
	unsigned char known;
	unsigned char wanted;	// 이 죄로 수배한 마을 — 순찰병이 알아야 수배된다 (신고·목격·소문)
	char text[120];		// "누가 무엇을 했다" — 대사와 모니터에 쓴다
};

// 마을 분위기 — 모니터와 HUD 에 쓴다
struct VillageMood
{
	int pop;			// 사는 사람 (살아 있는)
	int dead;
	int present;		// 지금 마을 안에 있는 사람 (손님 포함)
	int away;			// 길을 떠난 주민
	int visitors;		// 다른 마을에서 온 손님
	int inside;
	int wanted;
	int prisoners;
	int rumors;			// 이 마을에 닿은 소문
	int incidents;		// 최근 하루 이 마을에서 일어난 사건
	float happiness;	// 0..100
	float fear;			// 0..100
	float order;		// 0..100 치안
	float infamy;		// 이 마을이 보는 플레이어 악명
	int playerCrime;	// 이 마을에서 플레이어의 수배 사유. 없으면 -1
	const char* label;	// "평온" "활기" "침체" "뒤숭숭" "공포"
};

class SimWorld
{
public:
	static const int MAX_AGENTS = 104;
	static const int EVENT_CAP = 64;
	static const int MAX_DOORS = 128;
	static const int FACT_CAP = 64;	  // Agent::knows 의 비트 수와 같다
	static const int RUMOR_LIFE = 4 * 1440;	  // 나흘 지난 소문은 더 퍼지지 않는다 (게임 분)

	void Init(World& w, unsigned int seed);

	// realDt 는 실제 초. 배속은 안에서 곱한다.
	void Update(float realDt, Beasts& beasts, float px, float py);

	int Count() const { return m_Count; }

	const Agent& At(int i) const { return m_A[i]; }

	const WorldClock& Clock() const { return m_Clock; }

	int Speed() const { return m_Speed; }

	void CycleSpeed();

	// 대화 중에는 멈춰 서서 플레이어를 본다
	void Hold(int i, bool on, float px, float py);

	// 짐승에게 물렸다
	void Hurt(int i, float dmg, int beast, const Beasts& beasts);

	// 플레이어가 짐승을 쓰러뜨렸다. 그 짐승에게 쫓기던 주민은 빚을 진다.
	void OnBeastKilledByPlayer(int beast, float bx, float by);

	// 플레이어가 주민을 쳤다. 평판·목격자·반응을 처리하고, 죽었으면 true
	bool PlayerHit(int i, float dmg);

	// 플레이어에게 덤비는 상태인가 — 도발당했거나 태도가 적대 문턱(-62) 아래
	bool HostileToPlayer(int i) const;

	// 이번 프레임에 주민들이 플레이어에게 준 피해. 읽으면 0 으로 돌아간다
	float TakePlayerDamage();

	// 플레이어가 쓰러졌다 — 도발을 거두고 맞서던 사람을 돌려보낸다
	void OnPlayerDown();

	int DeadCount() const;
	int DeadCountIn(int village) const;

	/* 이야기 진행 (GameStory.cpp 가 부른다) */
	float PlayerBond(int i) const { return (i >= 0 && i < m_Count) ? m_PlayerBond[i] : 0.f; }

	void StoryFaction(int faction, float d) { ApplyFactionDelta(faction, d); }

	void StoryLog(const char* text) { LogText(text); }

	void StoryKarma(float karma, float infamy);

	// 셈을 하나 일으킨다. 거래자를 돌려주고, 대가를 치른 사람은 target 에 담는다
	int StoryDeal(int* target);

	void SetDeficit(int i, bool on);

	/* 주민의 낚시 (GameFish.cpp · Game::DrawNpc 가 부른다) */
	// 지금 물가에서 낚싯대를 드리우고 있으면 찌 자리 (월드)
	bool FishingAt(int i, float* bx, float* by) const;

	// 플레이어가 물고기를 든 주민을 쳤다 — 떨어뜨린 물고기 종류를 out 에 담고 수를 돌려준다
	int RobFish(int i, bool killed, int* out, int max);

	// 돈주머니도 — 맞으면 절반 확률로 일부를, 쓰러지면 모두. 빼앗긴 동전 수
	int RobMoney(int i, bool killed);

	/* 낚시 (GameFish.cpp 가 부른다) */
	// 플레이어의 좋은 소문 — 둘레에서 본 사람부터 퍼진다. 악명은 오르지 않는다
	void PlayerDeed(const char* text);

	// 플레이어가 선물을 건넸다 — 호감이 오르고 한마디 한다
	void GiftFromPlayer(int i, float bond, const char* line);

	bool DoorOf(int building, float* x, float* y) const;

	/* 농사·날씨 (SimFarm.cpp) */
	bool Raining() const { return m_RainLeft > 0; }

	// 사육장 짐승의 거름이 마을 밭을 북돋는다 — 그 마을 밭이 자라는 빠르기 배율 (GamePetWork.cpp 가 정한다)
	void SetFieldBoost(int v, float k)
	{
		if (v >= 0 && v < VILLAGE_MAX) m_FieldBoost[v] = k;
	}

	// 거름을 주고 심었다
	void FertilizePlot(int i)
	{
		if (i >= 0 && i < m_PlotN) m_Plots[i].fert = true;
	}
	// 폭풍 — 비 가운데 일부. 작물이 쓰러지고 벼락이 친다. 안개 — 비 없는 새벽·밤
	bool Storming() const { return m_StormLeft > 0 && m_RainLeft > 0; }

	bool Foggy() const { return m_FogLeft > 0; }

	// 쓰러진 작물을 일으켜 세운다
	void RaisePlot(int i);
	// 계절 (SimFarm.cpp) — 1일부터 4일씩
	int Season() const { return ((m_Clock.day - 1) / SEASON_DAYS) % SEASON_COUNT; }

	int SeasonDay() const { return (m_Clock.day - 1) % SEASON_DAYS + 1; }

	// 계절의 마지막 날 10시~20시 — 마을마다 광장에서 축제
	bool FestivalNow() const;

	int PlotCount() const { return m_PlotN; }

	const Plot& PlotAt(int i) const { return m_Plots[i]; }

	// 그 칸의 밭 번호. 없으면 -1
	int PlotAtTile(int x, int y) const;

	// 플레이어가 들판에 밭을 일군다. 새 밭 번호, 못 하면 -1 (자리 검사는 Game 이 한다)
	int TillPlot(int x, int y);
	int WildPlotCount() const;
	bool PlantPlot(int i, int crop);
	void WaterPlot(int i);
	void ClearPlot(int i);

	// 거둔다 — 거둔 개수, 종류는 crop 에. 남의 밭이면 서리 (본 사람이 있으면 절도로 소문이 난다)
	int HarvestPlot(int i, int* crop, bool* seen);

	// 마을 밭을 빌린다 — 빌린 칸 수. 이미 빌린 칸은 기한을 늘린다
	int RentPlots(int village, int tiles, int minutes);
	int RentedIn(int village, int* minutesLeft) const;
	bool HasField(int village) const;

	// 과일나무 — 들판의 나무 가운데 일부. FruitKind, 아니면 -1
	int FruitTreeAt(int x, int y) const;
	bool FruitReady(int x, int y) const;
	int PickFruit(int x, int y);

	// 농부가 밭에서 일하는 중이면 하는 일 (Agent::farmAct), 아니면 0
	int FarmingAt(int i) const;

	// 플레이어가 남의 것을 가져갔다. 본 사람이 있으면 true
	bool PlayerSteal(float x, float y, int owner, const char* what);

	/* 현상금 (GameBounty.cpp 가 부른다) */
	// 지친 수배자를 묶는다 — 체력이 6할 아래이거나 쓰러져 있어야 한다. 0 성공, 1 수배자 아님, 2 아직 힘이 남음
	int PlayerBind(int i);

	// 묶어 온 수배자를 순찰병에게 넘긴다 — 받은 현상금
	int DeliverBound(int guard);
	int BoundCount() const;
	void ReleaseBound();

	// 수배된 주민의 현상금 (벌금 ×2 + 5)
	int VillagerBounty(int i) const;

	// 플레이어에게 걸린 현상금 — 수배된 마을마다 벌금 ×3 + 그 마을 악명
	int PlayerBounty() const;
	int PlayerBountyVillage() const;

	// 현상금 사냥꾼에게 붙잡혔다 — 그 마을 감옥으로
	void SetPlayerVillage(int v)
	{
		if (v >= 0 && v < VILLAGE_MAX) m_PV = v;
	}
	/* 장부상인의 거래 (GameLedger.cpp 가 부른다) — 얻는 만큼 어딘가에서 같은 값이 빠진다 */
	int RipenPlayerPlots();
	int BlightVillage(int v);
	void LedgerAbsolve();
	int FrameInnocent(int village);
	int DrainWealth(int amount);
	void LedgerForget();
	void SetFishDrought(int minutes) { m_FishDrought = minutes; }

	/* 마을 규칙과 감옥 */
	static const int PLAYER_TARGET = -10;	// 체포 대상이 플레이어일 때

	// 플레이어가 지금 있는 (가장 가까운) 마을 기준. 수배는 마을마다 따로다 — 소문이 닿아야 안다
	int PlayerVillage() const { return m_PV; }

	int PlayerCrime() const { return PlayerCrimeIn(m_PV); }

	float PlayerSentence() const;

	int PlayerCrimeIn(int village) const;

	void AddPlayerCrime(int crime);
	void ClearPlayerCrime();
	void SetPlayerJailed(bool on);


	// 어느 마을에 새로 수배되었다 (신고·목격). 한 번 읽으면 지워진다
	bool TakeWantedNotice(int* village);

	// 순찰병이 수배된 플레이어 앞에 섰다. 한 번 읽으면 지워진다.
	bool TakeArrestRequest(int* guard);
	void ResolveArrest(int guard, int outcome, int coins);

	int Jailer() const { return m_Jailer[m_PV]; }

	bool JailerOnDuty() const;
	void JailDoor(float* x, float* y) const;
	int BribePrice(int crime, float minutesLeft) const;
	void PayAgent(int i, int coins);
	int CountPrisoners(int village = -1) const;
	int CountWanted(int village = -1) const;

	/* 마을과 소문 */
	void Mood(int village, VillageMood* out) const;

	float InfamyIn(int village) const { return (village >= 0 && village < VILLAGE_MAX) ? m_InfamyV[village] : 0.f; }

	const Fact& FactAt(int i) const { return m_Facts[i]; }

	int TravelerCount() const;

	void SetSpeed(int s) { m_Speed = s; }

	bool Visible(int i) const;

	// 짐승이 노릴 수 있는가 — 밖에 서 있고 쓰러지지 않았다
	bool Targetable(int i) const;

	// REPUTATION.md 7절. -100..100
	float Attitude(int i) const;

	const Standing& Player() const { return m_Player; }

	float EffAffinity(int faction) const { return EffAffinityIn(faction, m_PV); }

	float EffAffinityIn(int faction, int village) const;

	// 지금 상태를 반영한 대사를 만든다. 쓴 줄 수를 돌려준다.
	// full 이면 소개와 성격까지, 아니면 지금 상태와 태도만.
	int BuildLines(int i, bool full, char (*buf)[192], int max) const;

	int EventCount() const { return m_EventN; }

	// back = 0 이 가장 최근
	const SimEvent& EventAt(int back) const;

	int CountGoal(int goal) const;

	int CountState(int state) const;

private:
	void MakeAuthored(World& w);
	void MakeGenerated(int village);
	void FinishBody(Agent& a);
	void AssignHomes();
	void MakeBonds();

	void MinuteTick();
	void NeedsTick(Agent& a);
	void Decide(Agent& a, bool force);
	void ReactToThreat(Agent& a);
	bool InWorkHours(const Agent& a) const;
	float Score(const Agent& a, int goal) const;
	void BeginGoal(Agent& a, int goal);
	void Arrive(Agent& a);
	void FinishPerform(Agent& a);
	void PerformTick(Agent& a);
	bool NextStop(Agent& a);

	void ScanThreats(const Beasts& beasts);
	void MoveAgent(Agent& a, float dt);
	void FightTick(Agent& a, float dt, Beasts& beasts);
	void ConfrontTick(Agent& a);
	void ReactToPlayer(Agent& a);
	float PlayerDist(const Agent& a) const;

	int PickMark(const Agent& a) const;
	int PickWanted(const Agent& g) const;
	void DoTheft(Agent& a);
	void Arrest(Agent& g, Agent& c);
	void ArrestTick(Agent& g);
	void JailTick(Agent& a);
	void Release(Agent& a);
	void CurfewCheck();
	void MaybeBrawl(Agent& a);

	// 여정
	float JourneyScore(const Agent& a) const;
	bool BuildJourney(Agent& a, int to);
	void BeginJourney(Agent& a, int to, int stage);
	void JourneyNext(Agent& a);
	void ArriveVillage(Agent& a, int v);
	void CountInfamy(Agent& a, int f);
	int NowStamp() const { return (m_Clock.day - 1) * 1440 + m_Clock.minute; }

	// 소문
	int NewFact(int kind, int village, int subject, int crime, float infamy, const char* text);
	void Learn(Agent& a, int f);
	void VillageLearns(int v, int f);
	void Share(Agent& from, Agent& to, float p);
	void GossipTick();
	void WitnessFact(int f, float x, float y, float r, int skip0, int skip1);
	int LatestRumor(const Agent& a) const;

	bool TravelTo(Agent& a, float x, float y);

	/* 낚시·사냥 */
	void MakeWanted(int v, int f);
	int GuardNear(const Agent& a) const;
	void ReportTo(Agent& a, Agent& g);
	void WantReport(Agent& a, int f, float base);
	bool OffGrid(const Agent& a) const;
	void DirectMove(Agent& a, float tx, float ty, float speed);
	void ChaseStep(Agent& a, float tx, float ty, float speed);
	void FindFishSpots(World& w);
	void SetHobbies(Agent& a);
	int PickFishSpot(const Agent& a);
	void FishTick(Agent& a);
	void HuntTick(Agent& a);
	bool CarryHome(Agent& a);
	void DeliverFish(Agent& a);
	void AddCatch(Agent& a, int kind);
	bool PickNear(int v, float cx, float cy, float r, float* ox, float* oy);
	bool PickForest(int v, float* ox, float* oy);
	// 농사
	void FarmInit();
	void FarmMinute();
	void WeatherHour();
	int PickPlot(const Agent& a) const;
	void FarmTick(Agent& a);
	void FarmerAct(Agent& a, Plot& p);
	int FarmerCrop(const Agent& a);
	int FarmerCropRoll(const Agent& a);

	int HereOf(const Agent& a) const { return a.at >= 0 ? a.at : a.village; }
	bool JailerOnDutyIn(int v) const;
	void PlaceOf(const Agent& a, int place, float* ox, float* oy);
	int PickPartner(const Agent& a);
	int NearestShelter(const Agent& a, float* ox, float* oy) const;

	void Say(Agent& a, const char* s);
	void Log(const Agent& a, const char* what);
	void LogText(const char* text, int village = -1);

	void ApplyFactionDelta(int f, float d);

	float Rnd();

	Agent m_A[MAX_AGENTS];
	int m_Count = 0;

	float m_Bond[MAX_AGENTS][MAX_AGENTS];
	float m_PlayerBond[MAX_AGENTS];

	Standing m_Player;
	WorldClock m_Clock;
	int m_Speed = 1;
	float m_Px = 0.f, m_Py = 0.f;
	float m_PendingDmg = 0.f;

	int m_PV = 0;				// 플레이어가 있는 (가장 가까운) 마을
	float m_SentenceExtra = 0.f;	// 뇌물이 들통나 늘어난 형기
	bool m_PlayerJailed = false;
	int m_ArrestReq = -1;	 // 플레이어 앞에 선 순찰병
	int m_Jailer[VILLAGE_MAX];
	float m_JailX[VILLAGE_MAX], m_JailY[VILLAGE_MAX];
	float m_InfamyV[VILLAGE_MAX];
	int m_Pop[VILLAGE_MAX];		// 처음 주민 수 — 악명이 퍼지는 비율의 분모

	Fact m_Facts[FACT_CAP];
	int m_FactSeq = 0;

	SimNav m_Nav[VILLAGE_MAX];
	World* m_W = 0;
	float m_Dt = 0.f;			 // 이번 프레임의 게임 초 (쫓기)
	int m_WantedNotice = -1;
	unsigned int m_Seed = 1u;

	SimEvent m_Events[EVENT_CAP];
	int m_EventN = 0;
	int m_EventHead = 0;
	int m_EventSeq = 0;

	float m_GateX[VILLAGE_MAX][4], m_GateY[VILLAGE_MAX][4];

	// 낚시 자리 — 마을 격자 안, 물에 닿은 빈 칸. (x, y) 에 서서 (bx, by) 에 찌를 던진다
	static const int FISH_SPOTS = 24;
	float m_SpotX[VILLAGE_MAX][FISH_SPOTS], m_SpotY[VILLAGE_MAX][FISH_SPOTS];
	float m_SpotBX[VILLAGE_MAX][FISH_SPOTS], m_SpotBY[VILLAGE_MAX][FISH_SPOTS];
	int m_SpotHab[VILLAGE_MAX][FISH_SPOTS];
	int m_SpotN[VILLAGE_MAX] = {};

	// 농사 — 밭 칸과 칸 → 번호 찾기표, 딴 과일나무 (칸 → 딴 시각), 비
	Plot m_Plots[PLOT_CAP];
	int m_PlotN = 0;
	std::unordered_map<long long, int> m_PlotIdx;
	std::unordered_map<long long, int> m_Picked;
	int m_RainLeft = 0;		// 남은 비 (게임 분)
	float m_FieldBoost[VILLAGE_MAX] = { 1.f, 1.f, 1.f, 1.f, 1.f };
	int m_StormLeft = 0;	// 남은 폭풍 (게임 분)
	int m_FogLeft = 0;		// 남은 안개 (게임 분)
	int m_FishDrought = 0;	// 장부 거래의 대가 — 남은 동안 주민 어부가 허탕을 친다 (게임 분)
	int m_TheftFact = -1, m_TheftStamp = -100000, m_TheftVillage = -2;

	float m_DoorX[MAX_DOORS], m_DoorY[MAX_DOORS];
	int m_DoorN = 0;
};
