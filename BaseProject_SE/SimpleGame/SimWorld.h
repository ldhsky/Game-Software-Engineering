#pragma once

#include <vector>

#include "SimNav.h"
#include "SimTypes.h"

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
	char text[128];
};

class SimWorld
{
public:
	static const int MAX_AGENTS = 40;
	static const int EVENT_CAP = 48;
	static const int MAX_DOORS = 32;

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

	/* 이야기 진행 (GameStory.cpp 가 부른다) */
	float PlayerBond(int i) const { return (i >= 0 && i < m_Count) ? m_PlayerBond[i] : 0.f; }

	void StoryFaction(int faction, float d) { ApplyFactionDelta(faction, d); }

	void StoryLog(const char* text) { LogText(text); }

	void StoryKarma(float karma, float infamy);

	// 셈을 하나 일으킨다. 거래자를 돌려주고, 대가를 치른 사람은 target 에 담는다
	int StoryDeal(int* target);

	void SetDeficit(int i, bool on);

	bool DoorOf(int building, float* x, float* y) const;

	/* 마을 규칙과 감옥 */
	static const int PLAYER_TARGET = -10;	// 체포 대상이 플레이어일 때

	int PlayerCrime() const { return m_PlayerCrime; }

	float PlayerSentence() const { return m_PlayerSentence; }

	void AddPlayerCrime(int crime);
	void ClearPlayerCrime();
	void SetPlayerJailed(bool on);

	// 순찰병이 수배된 플레이어 앞에 섰다. 한 번 읽으면 지워진다.
	bool TakeArrestRequest(int* guard);
	void ResolveArrest(int guard, int outcome, int coins);

	int Jailer() const { return m_Jailer; }

	bool JailerOnDuty() const;
	void JailDoor(float* x, float* y) const;
	int BribePrice(int crime) const;
	void PayAgent(int i, int coins);
	int CountPrisoners() const;
	int CountWanted() const;

	void SetSpeed(int s) { m_Speed = s; }

	bool Visible(int i) const;

	// 짐승이 노릴 수 있는가 — 밖에 서 있고 쓰러지지 않았다
	bool Targetable(int i) const;

	// REPUTATION.md 7절. -100..100
	float Attitude(int i) const;

	const Standing& Player() const { return m_Player; }

	float EffAffinity(int faction) const;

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
	void MakeGenerated();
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

	bool TravelTo(Agent& a, float x, float y);
	bool PickNear(float cx, float cy, float r, float* ox, float* oy);
	bool PickForest(float* ox, float* oy);
	void PlaceOf(const Agent& a, int place, float* ox, float* oy);
	int PickPartner(const Agent& a);
	int NearestShelter(const Agent& a, float* ox, float* oy) const;

	void Say(Agent& a, const char* s);
	void Log(const Agent& a, const char* what);
	void LogText(const char* text);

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

	int m_PlayerCrime = -1;
	float m_PlayerSentence = 0.f;
	bool m_PlayerJailed = false;
	int m_ArrestReq = -1;	 // 플레이어 앞에 선 순찰병
	int m_Jailer = -1;
	float m_JailX = 14.f, m_JailY = 1.f;

	SimNav m_Nav;
	unsigned int m_Seed = 1u;

	SimEvent m_Events[EVENT_CAP];
	int m_EventN = 0;
	int m_EventHead = 0;
	int m_EventSeq = 0;

	float m_GateX[4], m_GateY[4];

	float m_DoorX[MAX_DOORS], m_DoorY[MAX_DOORS];
	int m_DoorN = 0;
};
