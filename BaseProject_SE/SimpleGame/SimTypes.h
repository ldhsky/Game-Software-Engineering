#pragma once

// 시뮬레이션 공용 열거형과 표.
// 수치의 출처는 docs/WORLD.md(직책·성향·욕구·신체)와 docs/SIMULATION.md(목표) 다.
// 표를 바꾸면 문서도 같이 바꾼다.

enum Role
{
	ROLE_ELDER = 0,
	ROLE_SCRIBE,
	ROLE_ASSAYER,
	ROLE_PRIEST,
	ROLE_SMITH,
	ROLE_FARMER,
	ROLE_FISHER,
	ROLE_WOODSMAN,
	ROLE_HUNTER,
	ROLE_GUARD,
	ROLE_PEDDLER,
	ROLE_INNKEEP,
	ROLE_CHILD,
	ROLE_CRONE,
	ROLE_MILLER,
	ROLE_WASHER,
	ROLE_SHEPHERD,
	ROLE_MINER,
	ROLE_WANDERER,
	ROLE_JAILER,
	ROLE_COUNT
};

enum Trait
{
	TR_GREED = 0,
	TR_PIETY,
	TR_COURAGE,
	TR_COMPASSION,
	TR_DISCIPLINE,
	TR_CURIOSITY,
	TR_SUSPICION,
	TRAIT_COUNT
};

enum Need
{
	ND_HUNGER = 0,
	ND_FATIGUE,
	ND_SAFETY,
	ND_MONEY,
	ND_BELONGING,
	ND_MEANING,
	NEED_COUNT
};

// SIMULATION.md 4절. MAKE_DEAL·STEAL·MOURN 은 장부(M4) 단계에서 붙인다.
enum Goal
{
	GOAL_IDLE = 0,
	GOAL_EAT,
	GOAL_SLEEP,
	GOAL_WORK,
	GOAL_SOCIALIZE,
	GOAL_TRADE_GOODS,
	GOAL_SEEK_HELP,
	GOAL_FLEE,
	GOAL_INVESTIGATE,
	GOAL_REPORT,
	GOAL_DEFEND,
	GOAL_CONFRONT,	// 플레이어에게 맞선다 (적대·도발)
	GOAL_STEAL,		// 남의 돈주머니를 노린다
	GOAL_ARREST,	// (순찰병) 죄인을 잡아 감옥으로 데려간다
	GOAL_JAILED,	// 호송되거나 감옥 안에 있다
	GOAL_JOURNEY,	// 다른 마을에 다녀온다. 소문은 이 사람들이 걸어서 나른다
	GOAL_FISH,		// 물가에서 낚시. 잡은 물고기는 집으로 가져간다
	GOAL_HUNT,		// 숲에서 짐승을 붙잡아 길들인다
	GOAL_TELL,		// 순찰병에게 가서 플레이어의 죄를 알린다 — 그래야 수배된다
	GOAL_COUNT
};

// REPUTATION.md 1절과 같은 순서
enum Faction
{
	FACTION_GUILD = 0,
	FACTION_CHURCH,
	FACTION_VILLAGE,
	FACTION_DEBTOR,
	FACTION_COUNT
};

// WORLD.md 신체 절
enum AgeClass
{
	AGE_CHILD = 0,
	AGE_ADULT,
	AGE_ELDER
};

enum BuildKind
{
	BUILD_THIN = 0,
	BUILD_NORMAL,
	BUILD_STOCKY,
	BUILD_HEAVY
};

struct RoleDef
{
	const char* id;
	const char* title;	   // 화면에 쓰는 이름
	int workPlace;		   // PlaceKind
	int wealth;			   // 기본 자산 (WORLD.md 3절)
	int workStart;		   // 근무 시작 시각. start > end 면 밤을 넘긴다
	int workEnd;
	int wage;			   // 근무 한 시간당 수입
	int faction;
	int hat;			   // CharStyle.hat
	float cloth[3];
	bool defender;		   // 짐승이 오면 맞서는 것이 직책의 일인가
	float buildBias;	   // 체격이 다부진 쪽으로 기우는 정도 0..1
};

const RoleDef& RoleOf(int role);

// 마을 규칙 (docs/LAW.md)
enum Crime
{
	CR_THEFT = 0,
	CR_ASSAULT,
	CR_MURDER,
	CR_CURFEW,
	CR_ESCAPE,
	CR_COUNT
};

struct LawDef
{
	const char* name;	// "절도"
	const char* rule;	// 게시판 문구
	int sentence;		// 형기 (게임 분)
	int fine;			// 벌금 (동전). 뒷돈 값의 바탕
};

const LawDef& LawOf(int crime);

// 소문 — 누가 무엇을 했다. 사람이 걸어서 날라야 다른 마을에 닿는다 (docs/SIMULATION.md 8절)
enum FactKind
{
	FK_THEFT = 0,	   // 주민이 주민의 돈을 털었다
	FK_BRAWL,		   // 주민끼리 주먹다짐
	FK_ARREST,		   // 주민이 감옥에 갇혔다
	FK_BEAST,		   // 짐승에게 물려 쓰러졌다
	FK_PLAYER,		   // 플레이어가 한 일 — crime 이 있으면 수배 사유가 된다
	FK_COUNT
};

enum ArrestOutcome
{
	ARREST_COMPLY = 0,
	ARREST_BRIBED,
	ARREST_BRIBE_FAILED,
	ARREST_RESIST
};
const char* TraitName(int trait);
const char* NeedName(int need);
const char* GoalName(int goal);
const char* FactionName(int faction);
const char* BuildName(int build);
const char* AgeName(int age);
