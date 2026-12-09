#include "stdafx.h"
#include "SimWorld.h"

#include "Actors.h"
#include "Char.h"
#include "World.h"
#include "Fish.h"

#include <algorithm>

#include <cmath>
#include <cstdio>
#include <cstring>

/* ---------- 표 ---------- */

// WORLD.md 3절. 순서는 Role 열거형과 같다.
static const RoleDef ROLES[ROLE_COUNT] = {
	{ "elder", "촌장", PL_PLAZA, 60, 8, 18, 2, FACTION_VILLAGE, 2, { 0.62f, 0.50f, 0.34f }, false, 0.3f },
	{ "scribe", "서기", PL_GUILD, 40, 8, 17, 3, FACTION_GUILD, 0, { 0.32f, 0.28f, 0.40f }, false, 0.1f },
	{ "assayer", "환산사", PL_GUILD, 80, 9, 18, 5, FACTION_GUILD, 0, { 0.26f, 0.30f, 0.46f }, false, 0.2f },
	{ "priest", "사제", PL_CHURCH, 45, 7, 19, 2, FACTION_CHURCH, 3, { 0.30f, 0.26f, 0.36f }, false, 0.2f },
	{ "smith", "대장장이", PL_SMITHY, 50, 7, 17, 4, FACTION_VILLAGE, 0, { 0.34f, 0.24f, 0.20f }, false, 0.9f },
	{ "farmer", "농부", PL_FIELD, 25, 6, 17, 2, FACTION_VILLAGE, 2, { 0.36f, 0.40f, 0.24f }, false, 0.5f },
	{ "fisher", "어부", PL_LAKE, 25, 5, 13, 2, FACTION_VILLAGE, 1, { 0.30f, 0.42f, 0.46f }, false, 0.4f },
	{ "woodsman", "나무꾼", PL_WOODYARD, 30, 7, 16, 3, FACTION_VILLAGE, 1, { 0.40f, 0.30f, 0.20f }, false, 0.8f },
	{ "hunter", "사냥꾼", PL_FOREST, 35, 5, 14, 3, FACTION_VILLAGE, 3, { 0.28f, 0.34f, 0.22f }, true, 0.6f },
	{ "guard", "순찰병", PL_PLAZA, 40, 6, 18, 3, FACTION_VILLAGE, 1, { 0.24f, 0.28f, 0.32f }, true, 0.8f },
	{ "peddler", "행상인", PL_PLAZA, 55, 9, 18, 3, FACTION_GUILD, 2, { 0.46f, 0.34f, 0.16f }, false, 0.3f },
	{ "innkeep", "여관 주인", PL_INN, 70, 10, 23, 4, FACTION_VILLAGE, 0, { 0.42f, 0.28f, 0.22f }, false, 0.6f },
	{ "child", "아이", PL_PLAZA, 0, 9, 18, 0, FACTION_VILLAGE, 0, { 0.52f, 0.46f, 0.30f }, false, 0.f },
	{ "crone", "노파", PL_HOME, 20, 9, 17, 0, FACTION_VILLAGE, 1, { 0.24f, 0.22f, 0.24f }, false, 0.f },
	{ "miller", "방앗간 주인", PL_MILL, 45, 6, 17, 3, FACTION_VILLAGE, 2, { 0.44f, 0.40f, 0.30f }, false, 0.7f },
	{ "washer", "빨래꾼", PL_LAKE, 20, 7, 15, 2, FACTION_VILLAGE, 1, { 0.40f, 0.36f, 0.42f }, false, 0.2f },
	{ "shepherd", "목동", PL_PASTURE, 20, 6, 17, 2, FACTION_VILLAGE, 2, { 0.34f, 0.38f, 0.26f }, false, 0.3f },
	{ "miner", "광부", PL_MINE, 35, 7, 16, 4, FACTION_VILLAGE, 1, { 0.24f, 0.24f, 0.26f }, false, 0.8f },
	{ "wanderer", "떠돌이", PL_FOREST, 10, 10, 18, 0, FACTION_DEBTOR, 3, { 0.26f, 0.22f, 0.24f }, false, 0.3f },
	{ "jailer", "간수", PL_JAIL, 40, 6, 22, 3, FACTION_VILLAGE, 1, { 0.22f, 0.22f, 0.25f }, true, 0.7f },
};

static const char* TRAIT_KR[TRAIT_COUNT] = { "탐욕", "신심", "용기", "연민", "규율", "호기심", "의심" };
static const char* NEED_KR[NEED_COUNT] = { "허기", "피로", "불안", "돈", "소속감", "의미" };
static const char* GOAL_KR[GOAL_COUNT] = { "쉬는 중", "식사", "잠",	  "일",	"이야기",	 "거래",
										   "치료",	  "도망", "탐색", "기도", "짐승과 맞섬", "플레이어와 맞섬", "도둑질", "체포", "수감", "여행", "낚시", "사냥", "신고" };
static const char* FACTION_KR[FACTION_COUNT] = { "환산 길드", "교회", "마을", "채무자" };
static const char* BUILD_KR[4] = { "마름", "보통", "다부짐", "풍채" };
static const char* AGE_KR[3] = { "아이", "어른", "노인" };

const RoleDef& RoleOf(int role)
{
	if (role < 0 || role >= ROLE_COUNT) role = ROLE_WANDERER;

	return ROLES[role];
}

const char* TraitName(int t)
{
	return (t >= 0 && t < TRAIT_COUNT) ? TRAIT_KR[t] : "?";
}

const char* NeedName(int n)
{
	return (n >= 0 && n < NEED_COUNT) ? NEED_KR[n] : "?";
}

const char* GoalName(int g)
{
	return (g >= 0 && g < GOAL_COUNT) ? GOAL_KR[g] : "?";
}

const char* FactionName(int f)
{
	return (f >= 0 && f < FACTION_COUNT) ? FACTION_KR[f] : "?";
}

const char* BuildName(int b)
{
	return (b >= 0 && b < 4) ? BUILD_KR[b] : "?";
}

const char* AgeName(int a)
{
	return (a >= 0 && a < 3) ? AGE_KR[a] : "?";
}

/* ---------- 수작업 주민 ---------- */

// World::npcs 와 같은 순서. 성향 순서는 탐욕·신심·용기·연민·규율·호기심·의심.
struct AuthoredDef
{
	int role;
	int faction;
	int age;
	float trait[TRAIT_COUNT];
};

static const AuthoredDef AUTHORED[NPC_COUNT] = {
	{ ROLE_ELDER, FACTION_VILLAGE, AGE_ELDER, { 20, 55, 60, 70, 80, 30, 45 } },
	{ ROLE_FISHER, FACTION_VILLAGE, AGE_ADULT, { 35, 40, 45, 55, 50, 25, 30 } },
	{ ROLE_WOODSMAN, FACTION_VILLAGE, AGE_ADULT, { 30, 35, 70, 45, 65, 20, 40 } },
	{ ROLE_CHILD, FACTION_VILLAGE, AGE_CHILD, { 20, 30, 25, 60, 20, 95, 15 } },
	{ ROLE_SMITH, FACTION_VILLAGE, AGE_ADULT, { 55, 25, 75, 35, 70, 30, 55 } },
	{ ROLE_PEDDLER, FACTION_GUILD, AGE_ADULT, { 85, 20, 40, 30, 45, 70, 35 } },
	{ ROLE_PRIEST, FACTION_CHURCH, AGE_ADULT, { 30, 95, 50, 60, 80, 25, 75 } },
	{ ROLE_GUARD, FACTION_VILLAGE, AGE_ADULT, { 35, 45, 80, 40, 85, 20, 65 } },
	{ ROLE_SCRIBE, FACTION_GUILD, AGE_ADULT, { 45, 35, 25, 40, 90, 55, 50 } },
	{ ROLE_MILLER, FACTION_VILLAGE, AGE_ADULT, { 60, 40, 35, 45, 60, 30, 40 } },
	{ ROLE_WASHER, FACTION_VILLAGE, AGE_ADULT, { 25, 55, 35, 80, 60, 40, 30 } },
	{ ROLE_CRONE, FACTION_VILLAGE, AGE_ELDER, { 15, 30, 65, 50, 40, 75, 60 } },
	{ ROLE_HUNTER, FACTION_VILLAGE, AGE_ADULT, { 40, 20, 85, 30, 55, 60, 55 } },
	{ ROLE_INNKEEP, FACTION_VILLAGE, AGE_ADULT, { 65, 30, 40, 55, 60, 65, 45 } },
	{ ROLE_SHEPHERD, FACTION_VILLAGE, AGE_CHILD, { 20, 40, 45, 65, 55, 50, 20 } },
	{ ROLE_MINER, FACTION_VILLAGE, AGE_ADULT, { 50, 25, 70, 35, 50, 85, 40 } },
	{ ROLE_SCRIBE, FACTION_GUILD, AGE_ADULT, { 40, 45, 20, 45, 95, 35, 55 } },
	{ ROLE_WANDERER, FACTION_DEBTOR, AGE_ADULT, { 55, 15, 55, 40, 15, 80, 50 } },
};

// 시드로 만들 주민의 직책 — 마을마다 20명이 되도록 채운다.
// 시작 마을은 수작업 주민 18명에 넷만 더한다 (순찰병·간수·농부 둘). 나머지 마을은 그 마을의 생업 쪽으로 기운다.
static const int ROLES_START[] = { ROLE_GUARD, ROLE_JAILER, ROLE_FARMER, ROLE_FARMER };

static const int ROLES_MINE[] = {
	ROLE_GUARD,	 ROLE_GUARD,  ROLE_JAILER, ROLE_INNKEEP, ROLE_SMITH, ROLE_MINER,   ROLE_MINER,
	ROLE_MINER,	 ROLE_MINER,  ROLE_MINER,  ROLE_PRIEST,	 ROLE_PEDDLER, ROLE_CHILD, ROLE_CHILD,
	ROLE_CHILD,	 ROLE_CRONE,  ROLE_FARMER, ROLE_WANDERER, ROLE_HUNTER, ROLE_ASSAYER,
};

static const int ROLES_FERRY[] = {
	ROLE_GUARD,	 ROLE_GUARD,  ROLE_JAILER, ROLE_INNKEEP, ROLE_FISHER, ROLE_FISHER, ROLE_FISHER,
	ROLE_FISHER, ROLE_WASHER, ROLE_WASHER, ROLE_PEDDLER, ROLE_PRIEST, ROLE_CHILD,  ROLE_CHILD,
	ROLE_CHILD,	 ROLE_CRONE,  ROLE_FARMER, ROLE_MILLER,	 ROLE_HUNTER, ROLE_WANDERER,
};

static const int ROLES_FARM[] = {
	ROLE_GUARD,	   ROLE_GUARD,	  ROLE_JAILER,	ROLE_INNKEEP, ROLE_FARMER, ROLE_FARMER, ROLE_FARMER,
	ROLE_FARMER,   ROLE_FARMER,	  ROLE_MILLER,	ROLE_SHEPHERD, ROLE_SHEPHERD, ROLE_PEDDLER, ROLE_PRIEST,
	ROLE_CHILD,	   ROLE_CHILD,	  ROLE_CHILD,	ROLE_CRONE,	  ROLE_SMITH,  ROLE_WANDERER,
};

static const int ROLES_PINE[] = {
	ROLE_GUARD,	   ROLE_GUARD,	  ROLE_JAILER, ROLE_INNKEEP, ROLE_WOODSMAN, ROLE_WOODSMAN, ROLE_WOODSMAN,
	ROLE_WOODSMAN, ROLE_HUNTER,	  ROLE_HUNTER, ROLE_HUNTER,	 ROLE_PRIEST,	ROLE_PEDDLER,  ROLE_CHILD,
	ROLE_CHILD,	   ROLE_CHILD,	  ROLE_CRONE,  ROLE_SMITH,	 ROLE_WANDERER, ROLE_WOODSMAN,
};

struct VillageRoles
{
	const int* roles;
	int count;
};

#define ROLE_LIST(a) { a, (int)(sizeof(a) / sizeof((a)[0])) }

// World.cpp 의 마을 순서와 같다
static const VillageRoles VILLAGE_ROLES[VILLAGE_MAX] = {
	ROLE_LIST(ROLES_START), ROLE_LIST(ROLES_MINE), ROLE_LIST(ROLES_FERRY), ROLE_LIST(ROLES_FARM), ROLE_LIST(ROLES_PINE),
};

static const char* EPITHET_HI[TRAIT_COUNT] = { "셈 빠른", "독실한", "겁 없는", "다정한",
											   "꼼꼼한", "호기심 많은", "의심 많은" };
static const char* EPITHET_LO[TRAIT_COUNT] = { "욕심 없는", "불경한", "겁 많은", "매정한",
											   "게으른", "무심한", "귀 얇은" };
static const char* CHILD_EPITHET[5] = { "주근깨", "맨발의", "코흘리개", "말괄량이", "개구쟁이" };

/* ---------- 대사 ---------- */

static const char* ROLE_INTRO[ROLE_COUNT][2] = {
	{ "마을 일은 내가 접수하오. 규정대로.", "광장에 서 있으면 다 보이오. 보이는 것만." },
	{ "장부에 적히지 않은 일은 일어나지 않은 거요.", "기입할 게 산더미라 말 걸지 마시오. 아, 이미 걸었군." },
	{ "환산사요. 모든 것에는 값이 있지. 모르는 값도.", "오늘 환율? 어제보다 조금 더 불리하오. 늘 그렇소." },
	{ "셈은 금지요. 기도는 무료요.", "교회 문은 열려 있소. 나가는 문도." },
	{ "쇠는 정직하오. 두드린 만큼만 휘지.", "칼은 안 팔아. 괭이는 팔지." },
	{ "올해 이랑은 곧게 났소. 곡식이 곧게 자랄지는 모르지만.", "비가 오면 좋고, 안 오면 기도하고. 둘 다 공짜는 아니오." },
	{ "물은 차갑고 고기는 영리하오.", "호숫가에 서 있으면 마음이 편하오. 호수가 보이든 말든." },
	{ "나무는 넘어갈 때 소리를 내오. 사람은 안 그렇지.", "장작 필요하면 말하시오. 값은 환산표대로." },
	{ "숲은 넓고 늑대는 많소. 화살은 적고.", "발자국은 거짓말을 안 하오. 사람 발자국은 빼고." },
	{ "울타리 안은 내 소관이오. 울타리 밖은 규정상 아니오.", "순찰 중이오. 수상한 사람을 찾고 있지. 당신 말고. 아마." },
	{ "좋은 물건 있소. 값은 보고 나서 정하쇼.", "환산표 최신판! 틀린 곳이 작년보다 적소!" },
	{ "방 있소. 손님이 줄어서.", "소문은 공짜요. 술은 아니고." },
	{ "아저씨 누구야? 이름 없어?", "늑대 봤어? 나는 두 번 봤어. 한 번은 꿈이었고." },
	{ "…자네 눈을 보니 이미 뭘 치렀군.", "나이 들면 잊는 게 많소. 다행이지." },
	{ "맷돌은 돌고 밀은 줄지 않소. 이상하지.", "밀가루 필요하시오? 공짜는 수상하니 값을 받겠소." },
	{ "빨래는 끝이 없소. 입는 사람은 줄어도.", "호숫물로 빨면 얼룩이 지워지오. 가끔 무늬도." },
	{ "양은 세면 항상 같아요. 이상하죠?", "늑대가 오면 양보다 제가 먼저 뛰어요." },
	{ "갱도 아래는 조용하오. 너무 조용하지.", "돌에 글자가 있소. 읽으면 잊소." },
	{ "길은 어디든 이어지오. 돌아오는 길만 빼고.", "나는 어디서 왔는지 모르오. 값은 아직 안 냈는데." },
	{ "간수요. 열쇠는 내가 쥐고 있소.", "감옥은 늘 반쯤 비어 있소. 반쯤만." },
};

static const char* TRAIT_LINE_HI[TRAIT_COUNT] = {
	"공짜는 없소. 특히 내 쪽에서는.",
	"신께서 보고 계시오. 장부보다 먼저.",
	"짐승이 오면 내가 먼저 나가겠소.",
	"다친 데는 없소? 얼굴이 창백하구려.",
	"일과는 지키라고 있는 거요.",
	"울타리 밖에 뭐가 있는지 궁금하지 않소?",
	"당신, 처음 보는 얼굴이군. 적어 두겠소.",
};

static const char* TRAIT_LINE_LO[TRAIT_COUNT] = {
	"많이 가져서 뭐 하겠소. 들고 갈 데도 없는데.",
	"기도? 효과 봤다는 사람을 장부에서 못 봤소.",
	"늑대 소리만 들려도 다리가 풀리오.",
	"남 걱정할 여유는 없소.",
	"내일 할 수 있는 건 모레 하는 게 원칙이오.",
	"알아서 좋을 게 없소. 모르는 게 약이지.",
	"당신 좋은 사람 같소. 다들 그렇게 말하던데.",
};

// 아이 말투. 어른 표와 같은 순서 (탐욕·신심·용기·연민·규율·호기심·의심)
static const char* KID_TRAIT_HI[TRAIT_COUNT] = {
	"이거 내 거야. 안 줄 거야.",
	"자기 전에 기도 꼭 해야 돼. 안 하면 큰일 나.",
	"나 늑대 하나도 안 무서워!",
	"아저씨 아파? 호 해 줄까?",
	"엄마가 해 지기 전에 들어오랬어. 난 약속 지켜.",
	"저 울타리 밖에는 뭐가 있어? 가 봤어?",
	"아저씨 누구야? 진짜 이름 말해 봐.",
};

static const char* KID_TRAIT_LO[TRAIT_COUNT] = {
	"이거 가질래? 난 또 주우면 돼.",
	"기도 하기 싫어. 지루해.",
	"늑대 소리 났어? 나 숨을래…",
	"몰라. 내 알 바 아니야.",
	"숙제? 내일 할 거야. 아마.",
	"아무거나 상관없어.",
	"아저씨 말 다 믿어!",
};

static const char* KID_BARK[GOAL_COUNT] = {
	"심심해~",		 "배고파!",		 "졸려…",	"놀러 가자!",	"같이 놀 사람!",	 "심부름 가야지.",
	"아파…",		 "엄마!!",		 "저기 뭐지?", "기도하러 가야 돼.", "늑대 무서워…", "나쁜 사람!",
	"…",			 "…",			 "잘못했어요…",	 "놀러 갔다 올게!",
	"물고기 잡으러 가자!", "…", "순찰병 아저씨한테 이를 거야!",
};

// 목표를 시작할 때 가끔 혼잣말을 한다. 유머는 인간 쪽에만 (WORLD.md 8절)
static const char* BARK[GOAL_COUNT][2] = {
	{ "잠깐 숨 좀 돌리자.", "쉬는 것도 일이지." },
	{ "배가 등가죽에 붙겠군.", "밥값은 장부에 안 적히겠지?" },
	{ "눈꺼풀이 무겁군.", "오늘 치 일은 끝이야." },
	{ "일하러 가야지.", "오늘도 규정대로." },
	{ "누구 말동무 없나?", "소식 좀 들어 볼까." },
	{ "싸게 사야 할 텐데.", "길드에 볼일이 있어." },
	{ "아이고… 사제님께 가야겠다.", "상처가 욱신거려." },
	{ "짐승이다! 문 닫아!", "살려 줘!" },
	{ "저 너머엔 뭐가 있을까.", "어제 뭔가 봤는데…" },
	{ "고해할 게 있어.", "교회에 알려야겠어." },
	{ "물러서라, 짐승!", "덤벼라!" },
	{ "거기 서라!", "가만두지 않겠다!" },
	{ "슬쩍…", "아무도 안 보겠지." },
	{ "규칙은 규칙이오.", "거기 서시오!" },
	{ "억울하오!", "알았소, 알았소." },
	{ "이웃 마을에 다녀오겠소.", "길 떠날 채비를 해야지." },
	{ "물때가 좋군. 낚싯대 챙겨야지.", "오늘은 뭐가 물려나." },
	{ "숲에 덫을 놓으러 가야지.", "길들일 놈 하나 찾아볼까." },
	{ "순찰병에게 알려야겠어.", "가만두지 않겠다. 신고해야지." },
};

static const char* WORK_BARK[ROLE_COUNT] = {
	"광장을 지켜야지.",	   "기입할 게 산더미야.", "오늘 환율이 흥미롭군.", "기도할 시간이오.",
	"쇠가 식기 전에.",	   "이랑이 기다린다.",	  "호수가… 거기 있겠지.", "도끼가 어디 있더라.",
	"오늘은 사슴 한 마리.", "순찰 시간이다.",		"환산표 사세요!",		  "손님 맞을 준비를.",
	"놀러 가자!",		   "…",					  "맷돌을 돌려야지.",	  "빨래가 쌓였어.",
	"양 세러 가야지.",	   "갱도로 간다.",		  "길은 어디든 이어져.", "열쇠 꾸러미를 세야지.",
};

/* ---------- 도움 함수 ---------- */

static float Clampf(float v, float lo, float hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

// 임계 부근에서 급상승하는 곡선 (SIMULATION.md 4절)
static float Curve(float n, float th, float k)
{
	return 1.f / (1.f + expf(-(n - th) / k));
}

// 목적격 조사. 마지막 글자에 받침이 있으면 '을', 없으면 '를'.
static const char* ObjParticle(const char* word)
{
	size_t n = strlen(word);
	if (n < 3) return "을(를)";

	const unsigned char* p = (const unsigned char*)word + n - 3;
	if ((p[0] & 0xF0) != 0xE0) return "을(를)";

	int cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
	if (cp < 0xAC00 || cp > 0xD7A3) return "을(를)";

	return ((cp - 0xAC00) % 28) ? "을" : "를";
}

// "이"/"가" — 받침이 있으면 "이"
static const char* SubjParticle(const char* word)
{
	const char* o = ObjParticle(word);
	if (strcmp(o, "을") == 0) return "이";
	if (strcmp(o, "를") == 0) return "가";

	return "이(가)";
}

// "와"/"과" — 받침이 있으면 "과"
static const char* WithParticle(const char* word)
{
	// 을/를 판정을 그대로 빌린다
	const char* o = ObjParticle(word);
	if (strcmp(o, "을") == 0) return "과";
	if (strcmp(o, "를") == 0) return "와";

	return "와(과)";
}

static float Dist(float ax, float ay, float bx, float by)
{
	float dx = ax - bx, dy = ay - by;
	return sqrtf(dx * dx + dy * dy);
}

float SimWorld::Rnd()
{
	m_Seed = m_Seed * 1664525u + 1013904223u;
	return ((m_Seed >> 8) & 0xFFFF) / 65535.f;
}

/* ---------- 초기화 ---------- */

void SimWorld::Init(World& w, unsigned int seed)
{
	m_Seed = seed ? seed : 1u;
	m_W = &w;
	m_Count = 0;
	m_EventN = 0;
	m_EventHead = 0;
	m_Clock = WorldClock();
	m_Speed = 1;

	// REPUTATION.md 8절 시작 스탯
	m_Player.karma = -15.f;
	m_Player.infamy = 0.f;
	m_Player.affinity[FACTION_GUILD] = 0.f;
	m_Player.affinity[FACTION_CHURCH] = 10.f;
	m_Player.affinity[FACTION_VILLAGE] = 25.f;
	m_Player.affinity[FACTION_DEBTOR] = -30.f;

	m_PV = 0;
	m_SentenceExtra = 0.f;
	m_FactSeq = 0;

	for (int f = 0; f < FACT_CAP; ++f) m_Facts[f].used = false;

	// 마을마다 통행 격자와 성문 — 성문은 길이 울타리를 지나는 자리
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		const Village& vi = World_Village(v);
		m_Nav[v].Build(w, (int)vi.x, (int)vi.y);

		for (int k = 0; k < 4; ++k) World_Gate(v, k, &m_GateX[v][k], &m_GateY[v][k]);

		m_InfamyV[v] = 0.f;
		m_Jailer[v] = -1;
		m_JailX[v] = vi.x;
		m_JailY[v] = vi.y;
		m_Pop[v] = 1;
	}

	// 건물 문 앞
	m_DoorN = World_BuildingCount();
	if (m_DoorN > MAX_DOORS) m_DoorN = MAX_DOORS;

	for (int i = 0; i < m_DoorN; ++i)
	{
		const Building& b = World_Building(i);
		const SimNav& nav = m_Nav[World_BuildingVillage(i)];

		// 쿼터뷰에서 +x,+y 쪽이 정면이다. 정면부터 빈 칸을 찾는다.
		static const int CAND[6][2] = { { 1, 2 }, { 0, 2 }, { 2, 1 }, { 2, 0 }, { -1, 0 }, { 0, -1 } };
		int dx = b.x + 1, dy = b.y + 2;
		bool found = false;

		for (int k = 0; k < 6 && !found; ++k)
		{
			int tx = b.x + CAND[k][0], ty = b.y + CAND[k][1];
			if (nav.Blocked(tx, ty)) continue;

			dx = tx;
			dy = ty;
			found = true;
		}

		if (!found) nav.NearestFree(b.x + 1.f, b.y + 2.f, &dx, &dy);

		m_DoorX[i] = (float)dx;
		m_DoorY[i] = (float)dy;
	}

	MakeAuthored(w);
	for (int v = 0; v < VILLAGE_MAX; ++v) MakeGenerated(v);
	AssignHomes();
	MakeBonds();

	FindFishSpots(w);
	for (int i = 0; i < m_Count; ++i) SetHobbies(m_A[i]);
	FarmInit();

	// 감옥 문과 간수 — 마을마다
	for (int b = 0; b < m_DoorN; ++b)
	{
		if (World_Building(b).place != PL_JAIL) continue;

		int v = World_BuildingVillage(b);
		m_JailX[v] = m_DoorX[b];
		m_JailY[v] = m_DoorY[b];
	}

	m_PlayerJailed = false;
	m_ArrestReq = -1;

	for (int v = 0; v < VILLAGE_MAX; ++v) m_Pop[v] = 0;

	for (int i = 0; i < m_Count; ++i)
	{
		const Agent& a = m_A[i];
		++m_Pop[a.village];
		if (a.role == ROLE_JAILER && m_Jailer[a.village] < 0) m_Jailer[a.village] = i;
	}

	for (int v = 0; v < VILLAGE_MAX; ++v)
		if (m_Pop[v] < 1) m_Pop[v] = 1;

	char buf[128];
	sprintf_s(buf, "마을 %d곳, 주민 %d명이 하루를 시작한다.", VILLAGE_MAX, m_Count);
	LogText(buf);
}

void SimWorld::MakeAuthored(World& w)
{
	for (int i = 0; i < NPC_COUNT && m_Count < MAX_AGENTS; ++i)
	{
		const Npc& n = w.npcs[i];
		const AuthoredDef& d = AUTHORED[i];
		Agent& a = m_A[m_Count];

		a = Agent();
		a.id = m_Count;
		a.authored = i;
		a.village = 0;
		a.at = 0;
		strcpy_s(a.name, n.name);
		a.role = d.role;
		a.faction = d.faction;
		a.age = n.child ? AGE_CHILD : d.age;
		a.build = n.build;
		a.hat = n.hat;
		a.cloth[0] = n.r;
		a.cloth[1] = n.g;
		a.cloth[2] = n.b;

		for (int t = 0; t < TRAIT_COUNT; ++t) a.trait[t] = d.trait[t];

		a.seed = (unsigned int)(i * 31 + 5);
		a.height = (a.age == AGE_CHILD) ? 0.70f : (a.age == AGE_ELDER ? 0.90f : 0.96f + Rnd() * 0.14f);

		FinishBody(a);
		++m_Count;
	}
}

void SimWorld::MakeGenerated(int village)
{
	int childEp = (int)(Rnd() * 5.f);
	const VillageRoles& vr = VILLAGE_ROLES[village];
	int first = m_Count;

	for (int g = 0; g < vr.count && m_Count < MAX_AGENTS; ++g)
	{
		int role = vr.roles[g];
		const RoleDef& rd = RoleOf(role);
		Agent& a = m_A[m_Count];

		a = Agent();
		a.id = m_Count;
		a.authored = -1;
		a.village = village;
		a.at = village;
		a.role = role;
		a.faction = rd.faction;
		a.hat = rd.hat;
		a.seed = 9000u + (unsigned int)village * 1000u + (unsigned int)g * 131u;

		// 성향 — 평균 근처에서 흔든 뒤 직책 쪽으로 기울인다
		float bias[TRAIT_COUNT] = { 0, 0, 0, 0, 0, 0, 0 };

		switch (role)
		{
		case ROLE_GUARD:
			bias[TR_COURAGE] = 25;
			bias[TR_DISCIPLINE] = 20;
			bias[TR_SUSPICION] = 10;
			break;
		case ROLE_HUNTER:
			bias[TR_COURAGE] = 22;
			bias[TR_CURIOSITY] = 10;
			break;
		case ROLE_PRIEST:
			bias[TR_PIETY] = 35;
			bias[TR_SUSPICION] = 10;
			break;
		case ROLE_ASSAYER:
			bias[TR_GREED] = 28;
			bias[TR_DISCIPLINE] = 10;
			break;
		case ROLE_PEDDLER:
			bias[TR_GREED] = 22;
			bias[TR_CURIOSITY] = 15;
			break;
		case ROLE_CHILD:
			bias[TR_CURIOSITY] = 28;
			bias[TR_DISCIPLINE] = -25;
			bias[TR_COURAGE] = -12;
			break;
		case ROLE_CRONE:
			bias[TR_SUSPICION] = 15;
			bias[TR_PIETY] = 10;
			break;
		case ROLE_FARMER:
			bias[TR_DISCIPLINE] = 10;
			break;
		case ROLE_MINER:
			bias[TR_COURAGE] = 10;
			bias[TR_SUSPICION] = 10;
			break;
		default:
			break;
		}

		for (int t = 0; t < TRAIT_COUNT; ++t) a.trait[t] = Clampf(50.f + (Rnd() - 0.5f) * 50.f + bias[t], 0.f, 100.f);

		// 뚜렷한 성격 하나와 모자란 성격 하나 — 같은 직책끼리도 다르게 움직이도록
		int hi = (int)(Rnd() * TRAIT_COUNT) % TRAIT_COUNT;
		int lo = (hi + 1 + (int)(Rnd() * (TRAIT_COUNT - 1))) % TRAIT_COUNT;
		a.trait[hi] = 82.f + Rnd() * 16.f;
		a.trait[lo] = 4.f + Rnd() * 14.f;

		// 신체
		if (role == ROLE_CHILD)
			a.age = AGE_CHILD;
		else if (role == ROLE_CRONE)
			a.age = AGE_ELDER;
		else
			a.age = (Rnd() < (rd.defender ? 0.05f : 0.18f)) ? AGE_ELDER : AGE_ADULT;

		float r = Rnd();
		float pStocky = 0.15f + 0.45f * rd.buildBias;
		float pHeavy = 0.08f + 0.10f * rd.buildBias;
		float pThin = 0.30f * (1.f - rd.buildBias);

		if (a.age == AGE_CHILD)
			a.build = (r < 0.4f) ? BUILD_THIN : BUILD_NORMAL;
		else if (r < pThin)
			a.build = BUILD_THIN;
		else if (r < pThin + pStocky)
			a.build = BUILD_STOCKY;
		else if (r < pThin + pStocky + pHeavy)
			a.build = BUILD_HEAVY;
		else
			a.build = BUILD_NORMAL;

		if (a.age == AGE_CHILD)
			a.height = 0.66f + Rnd() * 0.10f;
		else if (a.age == AGE_ELDER)
			a.height = 0.86f + Rnd() * 0.14f;
		else
			a.height = 0.86f + Rnd() * 0.32f;

		// 옷 — 직책 색에서 조금씩 벗어난다
		for (int c = 0; c < 3; ++c) a.cloth[c] = Clampf(rd.cloth[c] * (0.82f + Rnd() * 0.36f), 0.08f, 0.8f);

		if (a.age == AGE_ELDER && a.hat == 0) a.hat = 1;

		// 이름 — 두드러진 성격이나 몸에서 별명을 딴다
		char nm[48];
		bool ok = false;

		for (int tryN = 0; tryN < 8 && !ok; ++tryN)
		{
			const char* ep = 0;
			float pick = Rnd();

			if (a.age == AGE_CHILD)
			{
				ep = CHILD_EPITHET[(childEp + tryN) % 5];
				if (tryN == 0) childEp = (childEp + 1) % 5;
			}
			else if (pick < 0.55f || tryN >= 4)
			{
				ep = (Rnd() < 0.6f) ? EPITHET_HI[hi] : EPITHET_LO[lo];
				if (tryN >= 5) ep = (tryN % 2) ? EPITHET_HI[(hi + tryN) % TRAIT_COUNT] : EPITHET_LO[(lo + tryN) % TRAIT_COUNT];
			}
			else if (a.age == AGE_ELDER)
				ep = "늙은";
			else if (a.height > 1.10f)
				ep = "키 큰";
			else if (a.height < 0.92f)
				ep = "작달막한";
			else if (a.build == BUILD_HEAVY)
				ep = "배불뚝이";
			else if (a.build == BUILD_STOCKY)
				ep = "다부진";
			else if (a.build == BUILD_THIN)
				ep = "깡마른";
			else
				ep = EPITHET_HI[hi];

			sprintf_s(nm, "%s %s", ep, rd.title);

			// 이름은 같은 마을 안에서만 겹치지 않으면 된다 — 사건 기록에는 마을 이름이 붙는다
			ok = true;
			for (int k = (village == 0 ? 0 : first); k < m_Count; ++k)
			{
				if (m_A[k].village == village && strcmp(m_A[k].name, nm) == 0)
				{
					ok = false;
					break;
				}
			}
		}

		if (!ok) sprintf_s(nm, "%s %d호", rd.title, m_Count);

		strcpy_s(a.name, nm);

		FinishBody(a);
		++m_Count;
	}
}

// 몸이 정해지면 활력·체력·욕구 초기값을 채운다
void SimWorld::FinishBody(Agent& a)
{
	float base = (a.age == AGE_CHILD) ? 55.f : (a.age == AGE_ELDER ? 36.f : 68.f);
	float adj = 0.f;

	if (a.build == BUILD_THIN) adj = -6.f;
	if (a.build == BUILD_STOCKY) adj = 12.f;
	if (a.build == BUILD_HEAVY) adj = -4.f;

	a.vigor = Clampf(base + adj + (Rnd() - 0.5f) * 30.f, 10.f, 100.f);
	a.maxHp = ((a.age == AGE_CHILD) ? 26.f : 34.f) + a.vigor * 0.55f +
			  (a.build == BUILD_STOCKY ? 10.f : (a.build == BUILD_HEAVY ? 18.f : 0.f));
	// 순찰병과 간수는 맞는 게 일이다 — 훨씬 질기다
	// 순찰병과 간수는 훈련받은 사람이다 — 맞고도 오래 버틴다
	if (a.role == ROLE_GUARD) a.maxHp += 140.f;
	if (a.role == ROLE_JAILER) a.maxHp += 110.f;

	a.hp = a.maxHp;

	a.need[ND_HUNGER] = 12.f + Rnd() * 30.f;
	a.need[ND_FATIGUE] = 4.f + Rnd() * 18.f;
	a.need[ND_SAFETY] = 0.f;
	a.need[ND_MONEY] = 20.f + Rnd() * 40.f;
	a.need[ND_BELONGING] = 20.f + Rnd() * 40.f;
	a.need[ND_MEANING] = 10.f + Rnd() * 55.f;

	for (int g = 0; g < GOAL_COUNT; ++g) a.recent[g] = 0.f;

	a.wealth = RoleOf(a.role).wealth + (int)(Rnd() * 12.f);
	a.alive = true;
	a.held = false;
	a.goal = GOAL_IDLE;
	a.state = ST_IDLE;
	a.target = -1;
	a.threat = -1;
	a.threatDist = 999.f;
	a.sawThreat = 9999.f;
	a.home = -1;
	a.dirX = 0.f;
	a.dirY = 1.f;
	a.tickSlot = a.id % 8;
	a.say[0] = 0;
	a.sayT = 0.f;
	a.fxT = 0.f;
	a.hitCd = 0.f;
	a.alarmCd = 0.f;
	a.deficit = 0;
	a.crime = -1;
	a.jailT = 0.f;
	a.provoked = 0.f;
	a.sawViolence = 0.f;
	a.wageAcc = 0.f;
	a.wantInside = false;
	a.nightShift = false;
	a.jStage = 0;
	a.jDest = -1;
	a.jCorr = -1;
	a.lastTrip = -(int)(Rnd() * 2400.f);	// 첫날 모두가 한꺼번에 떠나지 않도록
	a.knows = 0ull;
	a.counted = 0ull;
}

void SimWorld::AssignHomes()
{
	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		int homes[MAX_DOORS];
		int homeN = 0;

		for (int i = 0; i < m_DoorN; ++i)
		{
			if (World_BuildingVillage(i) != v) continue;
			if (World_Building(i).place == PL_HOME && i != World_EmptyHouse()) homes[homeN++] = i;
		}

		int next = 0;
		bool priestHoused = false;
		int adults[MAX_AGENTS];
		int adultN = 0;
		int guards = 0;

		for (int i = 0; i < m_Count; ++i)
		{
			Agent& a = m_A[i];
			if (a.village != v) continue;

			int want = -1;

			switch (a.role)
			{
			case ROLE_ELDER:
				want = PL_ELDER_HOUSE;
				break;
			case ROLE_INNKEEP:
				want = PL_INN;
				break;
			case ROLE_SMITH:
				want = PL_SMITHY;
				break;
			case ROLE_MILLER:
				want = PL_MILL;
				break;
			case ROLE_PRIEST:
				if (!priestHoused) want = PL_CHURCH;
				priestHoused = true;
				break;
			default:
				break;
			}

			if (a.role == ROLE_GUARD)
			{
				// 순찰병은 둘 중 하나가 밤을 맡는다
				a.nightShift = (guards % 2) == 1;
				++guards;
			}

			if (want >= 0)
			{
				for (int k = 0; k < m_DoorN; ++k)
				{
					if (World_BuildingVillage(k) == v && World_Building(k).place == want) a.home = k;
				}
			}

			if (a.home < 0 && a.age != AGE_CHILD && homeN > 0)
			{
				a.home = homes[next % homeN];
				++next;
			}

			if (a.age != AGE_CHILD && a.home >= 0) adults[adultN++] = i;
		}

		// 아이는 어른이 사는 집에 붙인다
		for (int i = 0; i < m_Count; ++i)
		{
			Agent& a = m_A[i];
			if (a.village != v || a.home >= 0) continue;

			a.home = (adultN > 0) ? m_A[adults[(i * 5) % adultN]].home : (homeN > 0 ? homes[0] : 0);
		}
	}

	for (int i = 0; i < m_Count; ++i)
	{
		Agent& a = m_A[i];
		a.homeX = m_DoorX[a.home];
		a.homeY = m_DoorY[a.home];
		a.x = a.homeX + (Rnd() - 0.5f) * 0.6f;
		a.y = a.homeY + (Rnd() - 0.5f) * 0.6f;

		// 밤 근무자는 아침에 지쳐 있다
		if (a.nightShift) a.need[ND_FATIGUE] = 62.f;
	}
}

void SimWorld::MakeBonds()
{
	for (int i = 0; i < m_Count; ++i)
	{
		m_PlayerBond[i] = (m_A[i].role == ROLE_ELDER) ? 8.f : 0.f;

		for (int j = 0; j < m_Count; ++j) m_Bond[i][j] = 0.f;
	}

	for (int i = 0; i < m_Count; ++i)
	{
		for (int j = i + 1; j < m_Count; ++j)
		{
			const Agent& a = m_A[i];
			const Agent& b = m_A[j];

			// 다른 마을 사람은 얼굴만 아는 사이다
			if (a.village != b.village)
			{
				m_Bond[i][j] = m_Bond[j][i] = (Rnd() - 0.5f) * 16.f;
				continue;
			}

			float v = (Rnd() - 0.5f) * 30.f;
			if (a.home == b.home) v += 45.f;
			if (a.faction == b.faction) v += 12.f;
			if (a.role == b.role) v += 18.f;

			v += (a.trait[TR_COMPASSION] + b.trait[TR_COMPASSION] - 100.f) * 0.15f;
			v -= (a.trait[TR_SUSPICION] + b.trait[TR_SUSPICION] - 100.f) * 0.12f;

			m_Bond[i][j] = m_Bond[j][i] = Clampf(v, -100.f, 100.f);
		}
	}
}

/* ---------- 조회 ---------- */

bool SimWorld::Visible(int i) const
{
	if (i < 0 || i >= m_Count) return false;

	return m_A[i].alive && m_A[i].state != ST_INSIDE;
}

bool SimWorld::Targetable(int i) const
{
	if (!Visible(i)) return false;

	return m_A[i].state != ST_DOWNED;
}

int SimWorld::CountGoal(int goal) const
{
	int n = 0;
	for (int i = 0; i < m_Count; ++i)
		if (m_A[i].alive && m_A[i].goal == goal && m_A[i].state != ST_DOWNED) ++n;

	return n;
}

int SimWorld::CountState(int state) const
{
	int n = 0;
	for (int i = 0; i < m_Count; ++i)
		if (m_A[i].alive && m_A[i].state == state) ++n;

	return n;
}

const SimEvent& SimWorld::EventAt(int back) const
{
	int k = (m_EventHead - 1 - back + EVENT_CAP * 4) % EVENT_CAP;
	return m_Events[k];
}

void SimWorld::CycleSpeed()
{
	m_Speed = (m_Speed == 1) ? 5 : (m_Speed == 5 ? 20 : 1);
}

void SimWorld::Hold(int i, bool on, float px, float py)
{
	if (i < 0 || i >= m_Count) return;

	Agent& a = m_A[i];
	a.held = on;

	if (!on) return;

	a.moving = false;
	float dx = px - a.x, dy = py - a.y;
	float d = sqrtf(dx * dx + dy * dy);

	if (d > 0.01f)
	{
		a.dirX = dx / d;
		a.dirY = dy / d;
	}
}

/* ---------- 평판 (REPUTATION.md) ---------- */

static const float KARMA_BIAS[FACTION_COUNT] = { 0.20f, 0.90f, 0.35f, -0.75f };
static const float INFAMY_WEIGHT[FACTION_COUNT] = { -0.10f, -0.80f, -0.60f, 0.45f };
static const float FACTION_REL[FACTION_COUNT][FACTION_COUNT] = {
	{ 0.f, -40.f, 20.f, -60.f },
	{ -40.f, 0.f, 35.f, -60.f },
	{ 20.f, 35.f, 0.f, -60.f },
	{ -60.f, -60.f, -60.f, 0.f },
};

// 악명은 마을마다 다르다 — 그 마을에 닿은 소문만큼만 안다
float SimWorld::EffAffinityIn(int f, int village) const
{
	float v = m_Player.affinity[f] + KARMA_BIAS[f] * m_Player.karma + INFAMY_WEIGHT[f] * InfamyIn(village);
	return Clampf(v, -100.f, 100.f);
}

float SimWorld::Attitude(int i) const
{
	const Agent& a = m_A[i];
	float fac = EffAffinityIn(a.faction, a.village);
	float pers = m_PlayerBond[i];
	float loyalty = a.trait[TR_DISCIPLINE] / 100.f;

	return fac * (0.35f + 0.55f * loyalty) + pers * (0.65f - 0.55f * loyalty);
}

void SimWorld::ApplyFactionDelta(int f, float d)
{
	m_Player.affinity[f] = Clampf(m_Player.affinity[f] + d, -100.f, 100.f);

	for (int g = 0; g < FACTION_COUNT; ++g)
	{
		if (g == f) continue;

		float spill = d * (FACTION_REL[f][g] / 100.f) * 0.45f;
		m_Player.affinity[g] = Clampf(m_Player.affinity[g] + spill, -100.f, 100.f);
	}
}

void SimWorld::OnBeastKilledByPlayer(int beast, float bx, float by)
{
	bool saved = false;

	for (int i = 0; i < m_Count; ++i)
	{
		Agent& a = m_A[i];
		bool chased = (a.threat == beast) || (a.goal == GOAL_DEFEND && a.target == beast);
		if (!a.alive || !chased) continue;

		m_PlayerBond[i] = Clampf(m_PlayerBond[i] + 12.f, -100.f, 100.f);
		Say(a, "고맙소! 빚을 졌구려.");

		if (!saved) Log(a, "플레이어 덕에 짐승을 피했다");
		saved = true;
	}

	if (saved) ApplyFactionDelta(FACTION_VILLAGE, 1.2f);

	// 마을 근처의 짐승을 치우는 것만으로도 조금은 인정받는다
	const Village& vi = World_Village(World_NearestVillage(bx, by));
	if (Dist(bx, by, vi.x, vi.y) < VILLAGE_R + 6.f) ApplyFactionDelta(FACTION_VILLAGE, 0.25f);
}

/* ---------- 기록 ---------- */

void SimWorld::LogText(const char* text, int village)
{
	SimEvent& e = m_Events[m_EventHead];
	e.day = m_Clock.day;
	e.minute = m_Clock.minute;
	e.seq = ++m_EventSeq;
	e.village = village;
	strcpy_s(e.text, text);

	m_EventHead = (m_EventHead + 1) % EVENT_CAP;
	if (m_EventN < EVENT_CAP) ++m_EventN;

	printf("[%d일 %02d:%02d] %s\n", e.day, e.minute / 60, e.minute % 60, text);
}

// 시작 마을 밖의 일에는 마을 이름을 붙인다 — 같은 별명이 마을마다 있을 수 있다
void SimWorld::Log(const Agent& a, const char* what)
{
	char buf[160];

	if (a.at < 0)
		sprintf_s(buf, "[길 위] %s · %s", a.name, what);
	else if (a.at > 0 || a.village > 0)
		sprintf_s(buf, "[%s] %s · %s", World_Village(a.at).name, a.name, what);
	else
		sprintf_s(buf, "%s · %s", a.name, what);

	LogText(buf, a.at);
}

void SimWorld::Say(Agent& a, const char* s)
{
	strcpy_s(a.say, s);
	a.sayT = 3.2f;
}

/* ---------- 갱신 ---------- */

void SimWorld::Update(float realDt, Beasts& beasts, float px, float py)
{
	m_Px = px;
	m_Py = py;

	// 플레이어가 있는 마을 — 악명·수배·감옥은 이 마을 기준으로 보인다
	m_PV = World_NearestVillage(px, py);
	m_Player.infamy = m_InfamyV[m_PV];

	float dt = realDt * (float)m_Speed;
	m_Dt = dt;

	m_Clock.carry += dt * m_Clock.minutesPerSecond;

	int guard = 0;
	while (m_Clock.carry >= 1.f && guard++ < 400)
	{
		m_Clock.carry -= 1.f;
		MinuteTick();
	}

	ScanThreats(beasts);

	for (int i = 0; i < m_Count; ++i)
	{
		Agent& a = m_A[i];
		if (!a.alive) continue;

		if (a.sayT > 0.f) a.sayT -= realDt;
		if (a.fxT > 0.f) a.fxT -= realDt;
		if (a.hitCd > 0.f) a.hitCd -= dt;
		if (a.alarmCd > 0.f) a.alarmCd -= dt;
		if (a.repath > 0.f) a.repath -= dt;

		// 묶인 수배자 — 플레이어 뒤를 끌려 따라온다
		if (a.bound)
		{
			float d = Dist(a.x, a.y, px, py);

			// 너무 떨어졌으면 (달려서 따돌렸거나 막혔다) 뒤로 끌려온다 — 밧줄은 끊기지 않는다
			if (d > 10.f)
			{
				a.x = px + (a.x - px) / d * 1.5f;
				a.y = py + (a.y - py) / d * 1.5f;
				d = 1.5f;
			}

			if (d > 1.4f)
				DirectMove(a, px, py, d > 4.f ? 7.f : 4.2f);
			else
				a.moving = false;

			a.moving = d > 1.4f;
			int v = World_VillageAt(a.x, a.y);
			if (v >= 0) a.at = v;
			continue;
		}

		if (a.held || a.state == ST_DOWNED || a.state == ST_INSIDE)
		{
			a.moving = false;
			continue;
		}

		// 플레이어가 위협이 되는가 — 1초에 한 번 다시 본다
		if ((a.provoked > 0.f || a.sawViolence > 0.f || HostileToPlayer(i)) && a.alarmCd <= 0.f &&
			PlayerDist(a) < 10.f)
		{
			a.alarmCd = 1.f;
			ReactToPlayer(a);
		}

		// 쫓다가 마을 격자 밖으로 나갔다 — 쫓는 일이 끝났으면 곧장 마을로 걸어 돌아온다
		if (OffGrid(a) && a.goal != GOAL_ARREST && a.goal != GOAL_CONFRONT)
		{
			const Village& vi = World_Village(a.at);
			a.path.clear();
			a.state = ST_PERFORM;
			a.actTimer = 5.f;
			DirectMove(a, vi.x, vi.y, 1.9f);
			continue;
		}

		if (a.state == ST_IDLE) Decide(a, true);

		// 움직이는 상대를 쫓는 이야기 — 가끔 경로를 다시 잡는다
		if ((a.goal == GOAL_SOCIALIZE || a.goal == GOAL_STEAL || a.goal == GOAL_TELL) && a.state == ST_TRAVEL &&
			a.target >= 0 && a.repath <= 0.f)
		{
			const Agent& b = m_A[a.target];
			a.repath = 1.5f;

			if (Visible(b.id) && Dist(a.goalX, a.goalY, b.x, b.y) > 1.5f) TravelTo(a, b.x, b.y);
		}

		if (a.state == ST_TRAVEL) MoveAgent(a, dt);

		bool fighting = (a.goal == GOAL_DEFEND) || (a.goal == GOAL_WORK && a.role == ROLE_HUNTER);
		if (fighting) FightTick(a, dt, beasts);

		if (a.goal == GOAL_CONFRONT) ConfrontTick(a);
		if (a.goal == GOAL_ARREST) ArrestTick(a);
	}
}

void SimWorld::MinuteTick()
{
	++m_Clock.minute;

	if (m_Clock.minute >= 24 * 60)
	{
		m_Clock.minute = 0;
		++m_Clock.day;

		char buf[64];
		sprintf_s(buf, "— %d일차 —", m_Clock.day);
		LogText(buf);

		for (int v = 0; v < VILLAGE_MAX; ++v) m_InfamyV[v] *= 0.985f;
		m_Player.karma += (0.f - m_Player.karma) * 0.0015f;
	}

	for (int i = 0; i < m_Count; ++i)
	{
		Agent& a = m_A[i];
		if (!a.alive) continue;

		NeedsTick(a);
		if (a.bound) continue;

		for (int g = 0; g < GOAL_COUNT; ++g)
		{
			a.recent[g] -= 0.15f / 60.f;
			if (a.recent[g] < 0.f) a.recent[g] = 0.f;
		}

		a.sawThreat += 1.f;

		if (a.provoked > 0.f) a.provoked -= 1.f;
		if (a.sawViolence > 0.f) a.sawViolence -= 1.f;

		if (a.goal == GOAL_JAILED && a.state == ST_INSIDE)
		{
			JailTick(a);
			continue;
		}

		switch (a.state)
		{
		case ST_PERFORM:
		case ST_INSIDE:
			PerformTick(a);
			a.actTimer -= 1.f;
			a.goalLeft -= 1.f;
			if (a.actTimer <= 0.f) FinishPerform(a);
			break;

		case ST_TRAVEL:
			a.goalLeft -= 1.f;

			// 길이 너무 멀면 포기하고 다시 생각한다
			if (a.goalLeft < -90.f)
			{
				a.path.clear();
				a.state = ST_IDLE;
			}
			break;

		case ST_DOWNED:
			a.actTimer -= 1.f;

			if (a.actTimer <= 0.f)
			{
				a.hp = a.maxHp * 0.35f;
				a.state = ST_IDLE;
				Log(a, "정신을 차렸다");
			}
			break;

		default:
			break;
		}
	}

	// 밭은 매 분, 날씨는 매시
	FarmMinute();

	if (m_Clock.minute % 60 == 0)
	{
		CurfewCheck();
		GossipTick();
		WeatherHour();
	}

	// 결정 틱을 8등분해 퍼뜨린다 (SIMULATION.md 5절)
	if (m_Clock.minute % 5 == 0)
	{
		int slot = (m_Clock.minute / 5) % 8;

		for (int i = 0; i < m_Count; ++i)
		{
			Agent& a = m_A[i];
			if (a.alive && a.tickSlot == slot && (a.state == ST_PERFORM || a.state == ST_TRAVEL))
				Decide(a, false);
		}
	}
}

// WORLD.md 5절 — 시간당 증가량을 분 단위로 나눈다
void SimWorld::NeedsTick(Agent& a)
{
	const float H = 1.f / 60.f;
	bool sleeping = (a.goal == GOAL_SLEEP && a.state == ST_INSIDE);

	a.need[ND_HUNGER] += 4.f * H * (a.age == AGE_CHILD ? 1.2f : 1.f) * (sleeping ? 0.5f : 1.f);

	if (sleeping)
		a.need[ND_FATIGUE] -= 12.f * H;
	else
		a.need[ND_FATIGUE] += 3.f * H * (1.3f - a.vigor / 100.f * 0.6f) * (a.age == AGE_ELDER ? 1.25f : 1.f);

	a.need[ND_MONEY] += (a.wealth < 5 ? 3.f : 1.f) * H;
	a.need[ND_BELONGING] += 1.5f * H;
	a.need[ND_MEANING] += 0.5f * H;

	if (a.threat < 0) a.need[ND_SAFETY] -= 40.f * H;

	for (int n = 0; n < NEED_COUNT; ++n) a.need[n] = Clampf(a.need[n], 0.f, 100.f);
}

bool SimWorld::InWorkHours(const Agent& a) const
{
	const RoleDef& rd = RoleOf(a.role);
	int s = rd.workStart, e = rd.workEnd;

	if (a.nightShift)
	{
		s = 18;
		e = 6;
	}

	int h = m_Clock.Hour();

	if (s < e) return h >= s && h < e;

	return h >= s || h < e;
}

float SimWorld::Score(const Agent& a, int goal) const
{
	float greed = a.trait[TR_GREED] / 100.f;
	float piety = a.trait[TR_PIETY] / 100.f;
	float courage = a.trait[TR_COURAGE] / 100.f;
	float comp = a.trait[TR_COMPASSION] / 100.f;
	float disc = a.trait[TR_DISCIPLINE] / 100.f;
	float cur = a.trait[TR_CURIOSITY] / 100.f;
	float susp = a.trait[TR_SUSPICION] / 100.f;

	int h = m_Clock.Hour();
	bool night = a.nightShift ? (h >= 9 && h < 17) : (h >= 22 || h < 5);
	bool day = (h >= 8 && h < 18);
	bool meal = (h == 7 || h == 12 || h == 18);

	float s = 0.f;

	switch (goal)
	{
	case GOAL_EAT:
		s = 1.15f * Curve(a.need[ND_HUNGER], 62.f, 8.f) + (meal ? 0.45f * Curve(a.need[ND_HUNGER], 22.f, 8.f) : 0.f);
		break;

	case GOAL_SLEEP:
		s = 1.1f * Curve(a.need[ND_FATIGUE], 68.f, 7.f) +
			(night ? (0.45f + 0.4f * disc) * Curve(a.need[ND_FATIGUE], 18.f, 8.f) : 0.f);
		break;

	case GOAL_WORK:
		if (InWorkHours(a))
			s = 0.42f + 0.38f * disc + 0.25f * Curve(a.need[ND_MONEY], 50.f, 15.f);
		else
			s = 0.02f + 0.08f * greed;
		break;

	case GOAL_SOCIALIZE:
		s = Curve(a.need[ND_BELONGING], 52.f, 10.f) * (0.45f + 0.6f * comp) + ((h >= 17 && h < 21) ? 0.15f : 0.f);

		// 축제 날에는 순찰병·간수 말고 다들 광장으로 모인다
		if (FestivalNow() && a.role != ROLE_GUARD && a.role != ROLE_JAILER) s += 0.75f;
		break;

	case GOAL_TRADE_GOODS:
		if (a.age != AGE_CHILD && h >= 9 && h < 18) s = Curve(a.need[ND_MONEY], 52.f, 12.f) * (0.3f + 0.8f * greed);
		break;

	case GOAL_SEEK_HELP:
		if (a.hp < a.maxHp * 0.6f) s = (1.f - a.hp / a.maxHp) * 1.5f;
		break;

	case GOAL_FLEE:
		if (a.threat >= 0)
			s = 1.6f * Curve(a.need[ND_SAFETY], 38.f, 8.f) * (1.25f - courage) *
				(a.age == AGE_CHILD ? 1.5f : 1.f) * (a.age == AGE_ELDER ? 1.2f : 1.f);

		// 플레이어가 휘두르는 것을 봤거나 맞았다
		if ((a.sawViolence > 0.f || a.provoked > 0.f) && PlayerDist(a) < 12.f)
		{
			float p = 1.3f * (1.25f - courage) * (a.age == AGE_CHILD ? 1.6f : 1.f) * (a.age == AGE_ELDER ? 1.2f : 1.f);
			if (a.hp < a.maxHp * 0.35f) p += 0.8f;
			if (p > s) s = p;
		}
		break;

	case GOAL_CONFRONT:
		// 아이는 덤비지 않는다. 다친 사람도.
		if (HostileToPlayer(a.id) && a.age != AGE_CHILD && a.hp > a.maxHp * 0.35f && PlayerDist(a) < 14.f)
			s = (0.3f + 1.1f * courage) * (RoleOf(a.role).defender ? 1.4f : 0.8f) * (0.5f + a.vigor / 140.f) *
				(PlayerDist(a) < 9.f ? 1.f : 0.6f);
		break;

	case GOAL_DEFEND:
		if (a.threat >= 0 && a.age != AGE_CHILD && a.hp > a.maxHp * 0.4f)
			s = Curve(a.need[ND_SAFETY], 28.f, 8.f) * (0.2f + 1.1f * courage) *
				(RoleOf(a.role).defender ? 1.35f : 0.75f) * (0.5f + a.vigor / 140.f);
		break;

	case GOAL_INVESTIGATE:
		if (day) s = Curve(a.need[ND_MEANING], 48.f, 12.f) * (0.12f + 0.95f * cur);
		break;

	case GOAL_REPORT:
		s = Curve(a.need[ND_MEANING], 58.f, 12.f) * (0.15f + 0.9f * piety) +
			((a.sawThreat < 120.f && susp > 0.6f) ? 0.25f : 0.f);
		break;

	case GOAL_STEAL:
		// 탐욕스럽고 규율 없는 사람이 돈이 급할 때. 밤에 조금 더
		if (a.age != AGE_CHILD && a.crime < 0 && greed > 0.45f && disc < 0.6f)
			s = Curve(a.need[ND_MONEY], 60.f, 10.f) * (greed - disc * 0.5f) * 0.9f * ((h >= 19 || h < 6) ? 1.2f : 1.f);
		break;

	case GOAL_ARREST:
		if (a.role == ROLE_GUARD && a.at >= 0 && a.provoked <= 0.f && a.hp > a.maxHp * 0.4f)
		{
			// 이 마을에 소문이 닿은 죄만 묻는다
			const Village& vi = World_Village(a.at);
			bool player = (PlayerCrimeIn(a.at) >= 0 && !m_PlayerJailed && PlayerDist(a) < 60.f &&
						   Dist(m_Px, m_Py, vi.x, vi.y) < 75.f);
			if (PickWanted(a) >= 0 || player) s = InWorkHours(a) ? 1.35f : 0.5f;
		}
		break;

	case GOAL_JOURNEY:
		s = JourneyScore(a);
		break;

	case GOAL_FISH:
		// 낚시를 좋아하는 사람만. 배고프거나 무료하면 더 자주 간다
		if (a.fishLike > 0.f && a.fishN < 4 && h >= 5 && h < 20 && a.at == a.village && m_SpotN[a.village] > 0)
			s = a.fishLike * (0.28f + 0.25f * Curve(a.need[ND_HUNGER], 40.f, 12.f) + 0.2f * Curve(a.need[ND_MEANING], 45.f, 12.f));
		break;

	case GOAL_HUNT:
		// 짐승을 길들이려는 사람 — 용감한 어른, 아직 데리고 다니는 짐승이 없을 때. 낮에만
		if (a.huntLike > 0.f && a.pet < 0 && a.age != AGE_CHILD && h >= 6 && h < 18 && a.hp > a.maxHp * 0.7f &&
			a.at == a.village)
			s = a.huntLike * (0.22f + 0.25f * Curve(a.need[ND_MEANING], 45.f, 12.f) + 0.15f * Curve(a.need[ND_MONEY], 55.f, 15.f));
		break;

	case GOAL_TELL:
		// 알릴 게 있고 순찰병이 마을에 있다. 플레이어가 코앞이면 먼저 피한다 (도망 점수가 더 높다)
		if (a.report >= 0 && a.at == a.village && GuardNear(a) >= 0) s = 1.25f;
		break;

	case GOAL_IDLE:
		s = 0.16f;
		break;

	default:
		break;
	}

	// 방금 한 일은 덜 고른다. 생존과 직결된 목표는 예외다.
	if (goal == GOAL_SOCIALIZE || goal == GOAL_TRADE_GOODS || goal == GOAL_INVESTIGATE || goal == GOAL_REPORT ||
		goal == GOAL_IDLE || goal == GOAL_DEFEND || goal == GOAL_STEAL || goal == GOAL_ARREST || goal == GOAL_FISH ||
		goal == GOAL_HUNT)
		s *= (1.f - a.recent[goal]);

	return s < 0.f ? 0.f : s;
}

void SimWorld::Decide(Agent& a, bool force)
{
	if (!a.alive || a.held || a.bound || a.state == ST_DOWNED || a.goal == GOAL_JAILED) return;

	// 여정 중에는 다른 일을 고르지 않는다. 떠나 있는 동안 다른 일을 마쳤으면 집으로 돌아간다
	if (a.goal == GOAL_JOURNEY && a.state != ST_IDLE) return;

	if (a.at != a.village)
	{
		BeginJourney(a, a.village, 3);
		return;
	}

	// 자는 사람과 숨은 사람은 스스로 나올 때까지 둔다
	if (!force && a.state == ST_INSIDE && (a.goal == GOAL_SLEEP || a.goal == GOAL_FLEE)) return;

	// 싸우는 중에는 결정 틱이 끼어들지 않는다
	if (!force && (a.goal == GOAL_DEFEND || a.goal == GOAL_CONFRONT || a.goal == GOAL_ARREST)) return;

	int best = GOAL_IDLE;
	float bestS = -1.f;

	for (int g = 0; g < GOAL_COUNT; ++g)
	{
		float s = Score(a, g);

		if (s > bestS)
		{
			bestS = s;
			best = g;
		}
	}

	// 히스테리시스 — 조금 더 나은 정도로는 하던 일을 바꾸지 않는다
	if (!force && a.state != ST_IDLE)
	{
		float cur = Score(a, a.goal);
		if (best == a.goal || bestS < cur * 1.25f + 0.08f) return;
	}

	BeginGoal(a, best);
}

void SimWorld::ReactToThreat(Agent& a)
{
	if (a.held || a.state == ST_INSIDE || a.state == ST_DOWNED || a.goal == GOAL_JAILED) return;

	// 길 위의 나그네는 숨을 곳이 없다 — 걸음을 재촉할 뿐이다
	if (a.at < 0) return;
	if (a.goal == GOAL_FLEE || a.goal == GOAL_DEFEND || a.goal == GOAL_CONFRONT) return;

	float sf = Score(a, GOAL_FLEE);
	float sd = Score(a, GOAL_DEFEND);
	float cur = (a.state == ST_IDLE) ? 0.f : Score(a, a.goal);

	if (sf < cur && sd < cur) return;

	BeginGoal(a, (sd > sf) ? GOAL_DEFEND : GOAL_FLEE);
}

/* ---------- 신고와 수배 ---------- */

static const char* VPrefix(int v, char* buf, int n);

// 순찰병·간수가 알았다 — 이 마을에 수배된다
void SimWorld::MakeWanted(int v, int f)
{
	if (v < 0 || v >= VILLAGE_MAX || f < 0 || f >= FACT_CAP) return;

	Fact& ft = m_Facts[f];
	if (!ft.used || ft.kind != FK_PLAYER || ft.crime < 0 || ft.resolved) return;

	unsigned char bit = (unsigned char)(1u << v);
	if (ft.wanted & bit) return;

	ft.wanted |= bit;
	ft.known |= bit;

	char pre[48], buf[200];
	VPrefix(v, pre, 48);
	sprintf_s(buf, "%s플레이어가 %s 혐의로 수배되었다", pre, LawOf(ft.crime).name);
	LogText(buf, v);

	m_WantedNotice = v;
}

bool SimWorld::TakeWantedNotice(int* village)
{
	if (m_WantedNotice < 0) return false;

	*village = m_WantedNotice;
	m_WantedNotice = -1;
	return true;
}

// 같은 마을의 가장 가까운 순찰병 (없으면 간수)
int SimWorld::GuardNear(const Agent& a) const
{
	int best = -1;
	float bd = 1e9f;

	for (int pass = 0; pass < 2 && best < 0; ++pass)
	{
		int role = (pass == 0) ? ROLE_GUARD : ROLE_JAILER;

		for (int j = 0; j < m_Count; ++j)
		{
			const Agent& g = m_A[j];
			if (j == a.id || g.role != role || !Targetable(j) || g.at != a.at || g.goal == GOAL_JAILED) continue;

			float d = Dist(a.x, a.y, g.x, g.y);
			if (d < bd)
			{
				bd = d;
				best = j;
			}
		}
	}

	return best;
}

// 이 사람이 순찰병에게 알리러 갈까 — 규율·의심이 높으면 알리고, 연민이 깊거나 용감해 직접 맞서는 사람은 덜 간다
void SimWorld::WantReport(Agent& a, int f, float base)
{
	if (!a.alive || (a.age == AGE_CHILD && Rnd() < 0.5f)) return;

	float p = base + 0.35f * a.trait[TR_DISCIPLINE] / 100.f + 0.25f * a.trait[TR_SUSPICION] / 100.f -
			  0.2f * a.trait[TR_COMPASSION] / 100.f - 0.15f * a.trait[TR_COURAGE] / 100.f;

	if (Rnd() < p) a.report = f;
}

// 순찰병 앞에 섰다 — 알리면 그 마을에 수배되고, 순찰병이 잡으러 나선다
void SimWorld::ReportTo(Agent& a, Agent& g)
{
	int f = a.report;
	a.report = -1;
	a.recent[GOAL_TELL] = 1.f;

	if (f < 0 || f >= FACT_CAP || !m_Facts[f].used || m_Facts[f].kind != FK_PLAYER || m_Facts[f].resolved) return;

	float dx = g.x - a.x, dy = g.y - a.y, d = sqrtf(dx * dx + dy * dy);
	if (d > 0.01f)
	{
		a.dirX = dx / d;
		a.dirY = dy / d;
		g.dirX = -a.dirX;
		g.dirY = -a.dirY;
	}

	Say(a, (a.age == AGE_CHILD) ? "아저씨! 저 길손이 사람을 때렸어요!" : "순찰병! 그 길손이 사람을 쳤소!");
	Say(g, "알겠소. 잡아 오겠소.");

	char buf[128];
	sprintf_s(buf, "%s에게 플레이어의 %s%s 알렸다", g.name, LawOf(m_Facts[f].crime).name, ObjParticle(LawOf(m_Facts[f].crime).name));
	Log(a, buf);

	Learn(g, f);
	MakeWanted(HereOf(a), f);	// 순찰병이 알았으니 이 마을에 수배된다

	if (g.goal != GOAL_ARREST && g.goal != GOAL_CONFRONT && g.goal != GOAL_JAILED && !g.held) BeginGoal(g, GOAL_ARREST);
}

// 마을 격자 밖에 서 있는가 (쫓다 나갔다)
bool SimWorld::OffGrid(const Agent& a) const
{
	if (a.at < 0 || a.goal == GOAL_JOURNEY) return false;

	return !m_Nav[a.at].Inside((int)floorf(a.x + 0.5f), (int)floorf(a.y + 0.5f));
}

// 격자 밖의 상대를 쫓는다 — 격자 안에서는 상대 쪽 가장자리까지 길을 찾고(울타리 문으로 나간다), 밖에서는 곧장
void SimWorld::ChaseStep(Agent& a, float tx, float ty, float speed)
{
	const Village& vi = World_Village(HereOf(a));
	float lim = (float)SimNav::HALF - 2.f;
	bool edge = fabsf(a.x - vi.x) > lim - 1.6f || fabsf(a.y - vi.y) > lim - 1.6f;	// 이미 가장자리에 닿았다

	if (!OffGrid(a) && !edge)
	{
		float ex = fminf(fmaxf(tx, vi.x - lim), vi.x + lim);
		float ey = fminf(fmaxf(ty, vi.y - lim), vi.y + lim);

		if (Dist(a.x, a.y, ex, ey) > 1.5f)
		{
			if (a.state != ST_TRAVEL || a.repath <= 0.f)
			{
				a.repath = 0.8f;
				if (TravelTo(a, ex, ey)) return;
			}
			else
				return;	// 가는 중 — MoveAgent 가 옮긴다
		}
	}

	a.path.clear();
	a.state = ST_PERFORM;
	a.actTimer = 5.f;
	DirectMove(a, tx, ty, speed);
}

// 길찾기 없이 곧장 — 막히면 한 축으로 미끄러지고, 그래도 막히면 비스듬히 돌아간다
void SimWorld::DirectMove(Agent& a, float tx, float ty, float speed)
{
	float dx = tx - a.x, dy = ty - a.y, d = sqrtf(dx * dx + dy * dy);

	if (d < 0.05f)
	{
		a.moving = false;
		return;
	}

	float step = speed * m_Dt;
	if (step > d) step = d;

	float ux = dx / d, uy = dy / d;
	float ox = a.x, oy = a.y;

	for (int t = 0; t < 3; ++t)
	{
		// 0 곧장, 1·2 왼쪽·오른쪽으로 60도
		float c = (t == 0) ? 1.f : 0.5f, s = (t == 0) ? 0.f : (t == 1 ? 0.866f : -0.866f);
		float mx = ux * c - uy * s, my = ux * s + uy * c;
		float nx = a.x + mx * step, ny = a.y + my * step;

		if (!m_W || !m_W->Blocked((int)floorf(nx + 0.5f), (int)floorf(a.y + 0.5f))) a.x = nx;
		if (!m_W || !m_W->Blocked((int)floorf(a.x + 0.5f), (int)floorf(ny + 0.5f))) a.y = ny;

		if (a.x != ox || a.y != oy) break;
	}

	a.dirX = dx / d;
	a.dirY = dy / d;
	a.moving = true;
	a.walk += m_Dt * (speed / 1.9f) / (float)(m_Speed > 1 ? m_Speed : 1);
}

/* ---------- 낚시·사냥 ---------- */

// 낚시 자리를 미리 찾아 둔다 — 마을 격자 안에서 물에 닿은 빈 칸. 가까운 것부터, 서로 세 칸 넘게 떨어지게
void SimWorld::FindFishSpots(World& w)
{
	struct Cand
	{
		int x, y, k;
		float d;
	};

	static const int DX[4] = { 1, -1, 0, 0 };
	static const int DY[4] = { 0, 0, 1, -1 };

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		const SimNav& nav = m_Nav[v];
		const Village& vi = World_Village(v);
		int cx = (int)vi.x, cy = (int)vi.y;
		std::vector<Cand> c;

		m_SpotN[v] = 0;

		for (int y = -40; y <= 40; ++y)
		{
			for (int x = -40; x <= 40; ++x)
			{
				int tx = cx + x, ty = cy + y;
				if (x * x + y * y > 40 * 40 || !nav.Inside(tx, ty) || nav.Blocked(tx, ty)) continue;
				if (w.G(tx, ty) == G_WATER) continue;

				// 두 칸 넘게 물이 이어지는 쪽 — 찌를 던질 곳
				for (int k = 0; k < 4; ++k)
				{
					if (w.G(tx + DX[k], ty + DY[k]) != G_WATER || w.G(tx + 2 * DX[k], ty + 2 * DY[k]) != G_WATER) continue;

					Cand cd = { tx, ty, k, sqrtf((float)(x * x + y * y)) };
					c.push_back(cd);
					break;
				}
			}
		}

		std::sort(c.begin(), c.end(), [](const Cand& a, const Cand& b) { return a.d < b.d; });

		for (size_t i = 0; i < c.size() && m_SpotN[v] < FISH_SPOTS; ++i)
		{
			bool near = false;
			for (int s = 0; s < m_SpotN[v] && !near; ++s)
				near = Dist((float)c[i].x, (float)c[i].y, m_SpotX[v][s], m_SpotY[v][s]) < 3.f;
			if (near) continue;

			int n = m_SpotN[v]++;
			m_SpotX[v][n] = (float)c[i].x;
			m_SpotY[v][n] = (float)c[i].y;
			m_SpotBX[v][n] = c[i].x + DX[c[i].k] * 2.2f;
			m_SpotBY[v][n] = c[i].y + DY[c[i].k] * 2.2f;

			// 사는 물 — 늪가, 마을 연못, 바깥 호수
			int hab = FH_LAKE;
			for (int yy = -3; yy <= 3 && hab == FH_LAKE; ++yy)
				for (int xx = -3; xx <= 3; ++xx)
					if (w.G(c[i].x + xx, c[i].y + yy) == G_MARSH)
					{
						hab = FH_MARSH;
						break;
					}

			if (hab == FH_LAKE && World_VillageAt((float)c[i].x, (float)c[i].y) >= 0) hab = FH_POND;
			m_SpotHab[v][n] = hab;
		}
	}
}

// 취미 — 성격과 직업으로 정한다. 하지 않는 사람, 자주 하는 사람, 잘하는 사람이 갈린다
void SimWorld::SetHobbies(Agent& a)
{
	float disc = a.trait[TR_DISCIPLINE] / 100.f;
	float cour = a.trait[TR_COURAGE] / 100.f;
	bool kid = (a.age == AGE_CHILD), old = (a.age == AGE_ELDER);

	// 낚시 — 참을성(규율) 있는 사람이 즐기고 잘한다. 셋 중 하나는 아예 하지 않는다
	a.fishLike = 0.f;
	a.fishSkill = Clampf(0.15f + 0.45f * disc + 0.3f * Rnd() + (old ? 0.1f : 0.f), 0.f, 1.f);
	if (Rnd() > 0.35f) a.fishLike = Clampf((0.15f + 0.6f * Rnd()) * (0.5f + 0.5f * disc + (old ? 0.3f : 0.f)), 0.f, 1.f);

	if (a.role == ROLE_FISHER)
	{
		a.fishLike = 0.9f;
		a.fishSkill = 0.75f + 0.25f * Rnd();
	}
	if (a.role == ROLE_GUARD || a.role == ROLE_JAILER) a.fishLike *= 0.3f;
	if (kid) a.fishSkill *= 0.6f;

	// 사냥(길들이기) — 용감한 어른만. 절반은 관심이 없다
	a.huntLike = 0.f;
	a.huntSkill = Clampf(0.1f + 0.5f * cour + 0.3f * Rnd(), 0.f, 1.f);
	if (!kid && cour > 0.35f && Rnd() > 0.5f) a.huntLike = Clampf((0.15f + 0.6f * Rnd()) * cour, 0.f, 1.f);

	if (a.role == ROLE_HUNTER)
	{
		a.huntLike = 0.85f;
		a.huntSkill = 0.7f + 0.3f * Rnd();
	}
	if (a.role == ROLE_SHEPHERD && !kid)
	{
		if (a.huntLike < 0.4f) a.huntLike = 0.4f;
		if (a.huntSkill < 0.5f) a.huntSkill = 0.5f;
	}

	a.fishN = 0;
	a.fishSpot = -1;
	a.carry = 0;
	a.pet = -1;
	a.report = -1;
	a.plot = -1;
	a.farmAct = 0;
	a.farmT = 0.f;
	a.bound = 0;
}

// 낚시 자리 — 셋을 뽑아 집에서 가장 가까운 것. 다른 사람이 쓰고 있는 자리는 피한다
int SimWorld::PickFishSpot(const Agent& a)
{
	int v = HereOf(a);
	int n = m_SpotN[v];
	if (n <= 0) return -1;

	int best = -1;
	float bd = 1e9f;

	for (int t = 0; t < 3; ++t)
	{
		int s = (int)(Rnd() * n) % n;
		bool used = false;

		for (int j = 0; j < m_Count && !used; ++j)
		{
			const Agent& o = m_A[j];
			used = (j != a.id && o.alive && o.fishSpot == s && (o.goal == GOAL_FISH || (o.goal == GOAL_WORK && o.role == ROLE_FISHER)));
		}
		if (used) continue;

		float d = Dist(a.homeX, a.homeY, m_SpotX[v][s], m_SpotY[v][s]);
		if (d < bd)
		{
			bd = d;
			best = s;
		}
	}

	return best;
}

// 물가에서 1분 — 솜씨가 좋을수록 자주, 귀한 것도 낚는다
void SimWorld::FishTick(Agent& a)
{
	if (a.carry) return;
	if (m_FishDrought > 0) return;	// 장부 거래의 대가 — 물고기가 물지 않는다

	int v = HereOf(a);
	if (a.fishSpot < 0 || a.fishSpot >= m_SpotN[v]) return;
	if (Dist(a.x, a.y, m_SpotX[v][a.fishSpot], m_SpotY[v][a.fishSpot]) > 1.6f) return;

	// 물을 바라본다
	float dx = m_SpotBX[v][a.fishSpot] - a.x, dy = m_SpotBY[v][a.fishSpot] - a.y;
	float d = sqrtf(dx * dx + dy * dy);
	if (d > 0.01f)
	{
		a.dirX = dx / d;
		a.dirY = dy / d;
	}

	a.need[ND_MEANING] -= 0.4f;
	if (Rnd() > 0.012f + 0.05f * a.fishSkill) return;

	// 무엇이 물었나 — 이 물·이 시각에 나오는 것. 솜씨 좋은 사람은 귀한 것을 더 자주 낚는다
	int h = m_Clock.Hour();
	int tb = (h < 6 || h >= 19) ? FT_NIGHT : FT_DAY;
	int hab = m_SpotHab[v][a.fishSpot];
	float sum = 0.f, wgt[FISH_KIND_COUNT];

	for (int k = 0; k < FISH_KIND_COUNT; ++k)
	{
		const FishKind& K = FishKindAt(k);
		wgt[k] = ((K.habitat & hab) && (K.time & tb)) ? K.weight * (K.weight <= 2.f ? 0.4f + 1.6f * a.fishSkill : 1.f) : 0.f;
		sum += wgt[k];
	}

	if (sum <= 0.f) return;

	float r = Rnd() * sum;
	int kind = 0;
	for (int k = 0; k < FISH_KIND_COUNT; ++k)
	{
		r -= wgt[k];
		if (r <= 0.f)
		{
			kind = k;
			break;
		}
	}

	AddCatch(a, kind);

	int cap = 2 + (int)(a.fishSkill * 4.f);
	if (a.fishN >= cap || a.fishN >= 6) a.actTimer = 0.f;
}

void SimWorld::AddCatch(Agent& a, int kind)
{
	if (a.fishN >= 6) return;

	a.fishKind[a.fishN++] = kind;

	const FishKind& K = FishKindAt(kind);
	char buf[96];

	if (K.weight <= 2.f)
	{
		Say(a, (a.age == AGE_CHILD) ? "우와! 엄청 큰 거 잡았다!" : "이런 대물이!");
		sprintf_s(buf, "귀한 %s%s 낚았다", K.name, ObjParticle(K.name));
		Log(a, buf);
	}
	else if (Rnd() < 0.35f)
		Say(a, (a.age == AGE_CHILD) ? "잡았다!" : (a.fishSkill > 0.7f ? "옳지, 또 한 마리." : "어이쿠, 물었다!"));
}

// 잡은 물고기를 집으로 — 집에 들어가면 내려놓는다 (PerformTick)
bool SimWorld::CarryHome(Agent& a)
{
	a.carry = 1;
	a.wantInside = true;
	a.actTimer = 6.f;
	a.goalLeft = 120.f;

	if (Rnd() < 0.4f) Say(a, (a.fishN >= 3) ? "오늘은 풍어로군!" : "저녁거리는 됐다.");

	if (!TravelTo(a, a.homeX, a.homeY))
	{
		a.carry = 0;
		a.wantInside = false;
		return false;
	}

	return true;
}

void SimWorld::DeliverFish(Agent& a)
{
	int value = 0;
	bool rare = false;

	for (int k = 0; k < a.fishN; ++k)
	{
		const FishKind& K = FishKindAt(a.fishKind[k]);
		value += K.price;
		if (K.weight <= 2.f) rare = true;
	}

	// 반은 식구가 먹고 반은 내다 판다
	a.wealth += value / 2 + 1;
	a.need[ND_HUNGER] = Clampf(a.need[ND_HUNGER] - 8.f * a.fishN, 0.f, 100.f);
	a.need[ND_MONEY] = Clampf(a.need[ND_MONEY] - value * 0.3f, 0.f, 100.f);

	if (a.fishN >= 3 || rare)
	{
		char buf[96];
		sprintf_s(buf, "물고기 %d마리를 집에 가져왔다", a.fishN);
		Log(a, buf);
	}

	a.fishN = 0;
	a.carry = 0;
}

// 숲에서 1분 — 덫을 놓고 기다린다. 솜씨가 좋을수록 잘 잡고, 사나운 짐승도 길들인다
void SimWorld::HuntTick(Agent& a)
{
	if (a.pet >= 0)
	{
		if (a.goal == GOAL_HUNT) a.actTimer = 0.f;
		return;
	}

	a.need[ND_MEANING] -= 0.5f;

	// 서툴면 가끔 물린다
	if (Rnd() < 0.004f * (1.f - a.huntSkill))
	{
		a.hp -= 6.f;
		Say(a, "아얏! 물렸다!");
	}

	if (Rnd() > 0.003f + 0.012f * a.huntSkill) return;

	float pw = 0.1f * a.huntSkill * a.huntSkill, ww = 0.25f * a.huntSkill;
	float r = Rnd();
	int kind = BK_FOX;

	if (r < pw)
		kind = BK_PANTHER;
	else if (r < pw + ww)
		kind = BK_WOLF;
	else if (r < pw + ww + 0.35f)
		kind = BK_DEER;

	a.pet = kind;
	Say(a, "옳지, 착하지. 오늘부터 우리 식구다.");

	char buf[96];
	sprintf_s(buf, "%s%s 붙잡아 길들였다", BeastName(kind), ObjParticle(BeastName(kind)));
	Log(a, buf);

	if (a.goal == GOAL_HUNT) a.actTimer = 0.f;
}

bool SimWorld::FishingAt(int i, float* bx, float* by) const
{
	if (i < 0 || i >= m_Count) return false;

	const Agent& a = m_A[i];
	bool fishing = (a.goal == GOAL_FISH || (a.goal == GOAL_WORK && a.role == ROLE_FISHER));
	if (!fishing || a.carry || a.state != ST_PERFORM || a.fishSpot < 0) return false;

	int v = HereOf(a);
	if (a.fishSpot >= m_SpotN[v]) return false;
	if (Dist(a.x, a.y, m_SpotX[v][a.fishSpot], m_SpotY[v][a.fishSpot]) > 1.6f) return false;

	*bx = m_SpotBX[v][a.fishSpot];
	*by = m_SpotBY[v][a.fishSpot];
	return true;
}

// 맞은 사람은 반쯤 물고기를 떨어뜨리고, 쓰러지면 모두 떨어뜨린다
int SimWorld::RobFish(int i, bool killed, int* out, int max)
{
	if (i < 0 || i >= m_Count) return 0;

	Agent& a = m_A[i];
	if (a.fishN <= 0) return 0;
	if (!killed && Rnd() > 0.5f) return 0;

	int n = 0;
	while (a.fishN > 0 && n < max) out[n++] = a.fishKind[--a.fishN];

	a.carry = 0;

	char buf[96];
	sprintf_s(buf, "플레이어에게 물고기 %d마리를 빼앗겼다", n);
	Log(a, buf);
	return n;
}

int SimWorld::RobMoney(int i, bool killed)
{
	if (i < 0 || i >= m_Count) return 0;

	Agent& a = m_A[i];
	if (a.wealth <= 0) return 0;
	if (!killed && Rnd() > 0.5f) return 0;

	int amt = killed ? a.wealth : (int)(a.wealth * (0.2f + 0.2f * Rnd()));
	if (amt < 1) amt = 1;
	if (amt > a.wealth) amt = a.wealth;

	a.wealth -= amt;
	a.need[ND_MONEY] = Clampf(a.need[ND_MONEY] + 20.f, 0.f, 100.f);

	char buf[96];
	sprintf_s(buf, "플레이어에게 동전 %d닢을 빼앗겼다", amt);
	Log(a, buf);
	return amt;
}

/* ---------- 목표 시작 ---------- */

bool SimWorld::PickNear(int v, float cx, float cy, float r, float* ox, float* oy)
{
	const SimNav& nav = m_Nav[v];

	for (int k = 0; k < 12; ++k)
	{
		float ang = Rnd() * 6.2831853f;
		float rr = sqrtf(Rnd()) * r;
		int tx, ty;

		if (!nav.NearestFree(cx + cosf(ang) * rr, cy + sinf(ang) * rr, &tx, &ty)) continue;
		if (Dist((float)tx, (float)ty, cx, cy) > r + 1.5f) continue;

		*ox = (float)tx;
		*oy = (float)ty;
		return true;
	}

	int tx, ty;
	if (!nav.NearestFree(cx, cy, &tx, &ty)) return false;

	*ox = (float)tx;
	*oy = (float)ty;
	return true;
}

// 울타리 밖 숲. 그 마을 격자의 바깥 고리에서 고른다.
bool SimWorld::PickForest(int v, float* ox, float* oy)
{
	const Village& vi = World_Village(v);

	for (int k = 0; k < 10; ++k)
	{
		float ang = Rnd() * 6.2831853f;
		float r = 31.f + Rnd() * 9.f;
		int tx, ty;

		if (!m_Nav[v].NearestFree(vi.x + cosf(ang) * r, vi.y + sinf(ang) * r, &tx, &ty)) continue;

		*ox = (float)tx;
		*oy = (float)ty;
		return true;
	}

	return false;
}

// 지금 있는 마을의 장소. 그 마을에 없는 장소면 광장으로 간다
void SimWorld::PlaceOf(const Agent& a, int place, float* ox, float* oy)
{
	if (place == PL_HOME)
	{
		*ox = a.homeX;
		*oy = a.homeY;
		return;
	}

	int v = HereOf(a);

	if (place == PL_FOREST)
	{
		if (PickForest(v, ox, oy)) return;

		place = PL_PLAZA;
	}

	Place p;
	if (!World_VillagePlace(v, place, &p)) World_VillagePlace(v, PL_PLAZA, &p);

	if (!PickNear(v, p.x, p.y, p.radius, ox, oy))
	{
		*ox = p.x;
		*oy = p.y;
	}
}

int SimWorld::NearestShelter(const Agent& a, float* ox, float* oy) const
{
	int best = a.home;
	float bestD = Dist(a.x, a.y, a.homeX, a.homeY) * 0.8f;	// 집이면 조금 멀어도 집으로

	// 손님이면 집이 멀다 — 이 마을 건물 중에서 고른다
	if (a.at != a.village) bestD = 1e9f;

	for (int i = 0; i < m_DoorN; ++i)
	{
		if (World_BuildingVillage(i) != a.at) continue;

		float d = Dist(a.x, a.y, m_DoorX[i], m_DoorY[i]);

		if (d < bestD)
		{
			bestD = d;
			best = i;
		}
	}

	*ox = m_DoorX[best];
	*oy = m_DoorY[best];
	return best;
}

int SimWorld::PickPartner(const Agent& a)
{
	int best = -1;
	float bestV = -1e9f;

	for (int j = 0; j < m_Count; ++j)
	{
		const Agent& b = m_A[j];
		if (j == a.id || !Targetable(j) || b.held || b.at != a.at) continue;
		if (b.goal == GOAL_FLEE || b.goal == GOAL_DEFEND || b.goal == GOAL_SEEK_HELP) continue;

		float d = Dist(a.x, a.y, b.x, b.y);
		if (d > 34.f) continue;

		float v = m_Bond[a.id][j] + Rnd() * 20.f - d * 0.8f;

		if (v > bestV)
		{
			bestV = v;
			best = j;
		}
	}

	// 싫은 사람과는 이야기하지 않는다
	if (best >= 0 && m_Bond[a.id][best] < -30.f) return -1;

	return best;
}

// 마을 안 이동. 길 위(at < 0)에서는 격자가 없으므로 실패한다 — 여정이 따로 길을 깐다
bool SimWorld::TravelTo(Agent& a, float x, float y)
{
	if (a.at < 0) return false;

	SimNav& nav = m_Nav[a.at];
	int sx, sy, tx, ty;

	if (!nav.NearestFree(a.x, a.y, &sx, &sy)) return false;
	if (!nav.NearestFree(x, y, &tx, &ty)) return false;
	if (!nav.FindPath(sx, sy, tx, ty, a.path)) return false;

	a.goalX = (float)tx;
	a.goalY = (float)ty;
	a.pathPos = 0;
	a.state = ST_TRAVEL;

	if (a.path.empty()) Arrive(a);

	return true;
}

void SimWorld::BeginGoal(Agent& a, int goal)
{
	const RoleDef& rd = RoleOf(a.role);

	a.goal = goal;
	a.target = -1;
	a.patrol = 0;
	a.carry = 0;	// 들고 있던 물고기는 다음에 집에 들어갈 때 내려놓는다
	a.path.clear();
	a.moving = false;
	a.wantInside = false;

	float gx = a.x, gy = a.y;
	float dur = 30.f, total = 120.f;

	switch (goal)
	{
	case GOAL_EAT:
		if (a.wealth >= 3 && Rnd() < 0.35f + a.need[ND_BELONGING] / 200.f - a.trait[TR_GREED] / 400.f)
		{
			PlaceOf(a, PL_INN, &gx, &gy);
			a.target = -2;	 // 여관에서 사 먹는다
		}
		else
		{
			gx = a.homeX;
			gy = a.homeY;
			a.wantInside = true;
		}
		dur = 30.f;
		break;

	case GOAL_SLEEP:
		gx = a.homeX;
		gy = a.homeY;
		a.wantInside = true;
		dur = 60.f;
		total = 900.f;
		break;

	case GOAL_WORK:
		total = 150.f + Rnd() * 60.f;

		if (a.role == ROLE_GUARD)
		{
			a.patrol = a.id % 5;
			if (a.patrol < 4)
			{
				gx = m_GateX[HereOf(a)][a.patrol];
				gy = m_GateY[HereOf(a)][a.patrol];
			}
			else
				PlaceOf(a, PL_PLAZA, &gx, &gy);
			dur = 8.f;
		}
		else if (a.role == ROLE_CHILD || a.role == ROLE_WANDERER || a.role == ROLE_HUNTER)
		{
			static const int PLAY[4] = { PL_PLAZA, PL_WELL, PL_PASTURE, PL_LAKE };
			int place = (a.role == ROLE_CHILD) ? PLAY[(int)(Rnd() * 4.f) % 4] : PL_FOREST;

			if (a.role == ROLE_WANDERER && Rnd() < 0.5f) place = PL_PLAZA;

			PlaceOf(a, place, &gx, &gy);
			dur = 15.f + Rnd() * 15.f;
		}
		else if (a.role == ROLE_FARMER && (a.plot = PickPlot(a)) >= 0)
		{
			// 농부의 일 — 손볼 밭부터. 다음 밭은 FarmTick 이 고른다
			gx = (float)m_Plots[a.plot].x;
			gy = (float)m_Plots[a.plot].y + 1.f;
			a.farmT = 0.f;
			dur = 100.f + Rnd() * 60.f;
			total = dur + 120.f;
		}
		else if (a.role == ROLE_FISHER && (a.fishSpot = PickFishSpot(a)) >= 0)
		{
			// 어부의 일 — 물가에서 낚시. 잡은 것은 집으로 가져간다
			gx = m_SpotX[HereOf(a)][a.fishSpot];
			gy = m_SpotY[HereOf(a)][a.fishSpot];
			dur = 90.f + Rnd() * 60.f;
			total = dur + 120.f;
		}
		else
		{
			PlaceOf(a, rd.workPlace, &gx, &gy);
			dur = 90.f + Rnd() * 60.f;
			total = dur + 120.f;
		}
		break;

	case GOAL_FISH:
		a.fishSpot = PickFishSpot(a);

		if (a.fishSpot < 0)
		{
			goal = GOAL_IDLE;
			a.goal = GOAL_IDLE;
			PickNear(HereOf(a), a.x, a.y, 4.f, &gx, &gy);
			dur = 10.f;
			break;
		}

		gx = m_SpotX[HereOf(a)][a.fishSpot];
		gy = m_SpotY[HereOf(a)][a.fishSpot];
		dur = 50.f + Rnd() * 70.f;
		total = dur + 90.f;
		break;

	case GOAL_TELL:
		a.target = GuardNear(a);

		if (a.target < 0)
		{
			goal = GOAL_IDLE;
			a.goal = GOAL_IDLE;
			PickNear(HereOf(a), a.x, a.y, 4.f, &gx, &gy);
			dur = 10.f;
			break;
		}

		gx = m_A[a.target].x;
		gy = m_A[a.target].y;
		dur = 3.f;
		total = 120.f;
		a.repath = 1.f;
		break;

	case GOAL_HUNT:
		PlaceOf(a, PL_FOREST, &gx, &gy);
		dur = 60.f + Rnd() * 60.f;
		total = dur + 120.f;
		break;

	case GOAL_SOCIALIZE:
		a.target = FestivalNow() ? -1 : PickPartner(a);

		if (FestivalNow())
		{
			PlaceOf(a, PL_PLAZA, &gx, &gy);
			dur = 40.f + Rnd() * 30.f;
		}
		else if (a.target >= 0)
		{
			gx = m_A[a.target].x;
			gy = m_A[a.target].y;
			dur = 25.f;
		}
		else
		{
			int h = m_Clock.Hour();
			PlaceOf(a, (h >= 17) ? PL_INN : PL_PLAZA, &gx, &gy);
			dur = 30.f;
		}
		break;

	case GOAL_TRADE_GOODS:
		PlaceOf(a, (a.trait[TR_GREED] > 60.f || a.faction == FACTION_GUILD) ? PL_GUILD : PL_PLAZA, &gx, &gy);
		dur = 25.f;
		break;

	case GOAL_SEEK_HELP:
		PlaceOf(a, PL_CHURCH, &gx, &gy);
		dur = 120.f;
		total = 300.f;
		break;

	case GOAL_FLEE:
		NearestShelter(a, &gx, &gy);
		a.wantInside = true;
		dur = 40.f;
		break;

	case GOAL_INVESTIGATE:
	{
		float r = Rnd();

		if (r < 0.5f)
			PlaceOf(a, PL_FOREST, &gx, &gy);
		else if (r < 0.75f)
			PlaceOf(a, PL_LAKE, &gx, &gy);
		else
			PlaceOf(a, PL_MINE, &gx, &gy);

		dur = 20.f;
		break;
	}

	case GOAL_REPORT:
		PlaceOf(a, PL_CHURCH, &gx, &gy);
		dur = 40.f;
		break;

	case GOAL_DEFEND:
		a.target = a.threat;
		dur = 9999.f;
		total = 90.f;
		a.repath = 0.f;
		break;

	case GOAL_STEAL:
		a.target = PickMark(a);

		if (a.target < 0)
		{
			// 노릴 사람이 없다 — 그냥 서성인다
			goal = GOAL_IDLE;
			a.goal = GOAL_IDLE;
			PickNear(HereOf(a), a.x, a.y, 4.f, &gx, &gy);
			dur = 10.f;
			break;
		}

		gx = m_A[a.target].x;
		gy = m_A[a.target].y;
		dur = 4.f;
		a.repath = 1.f;
		break;

	case GOAL_ARREST:
		a.target = PickWanted(a);
		if (a.target < 0 && PlayerCrimeIn(HereOf(a)) >= 0 && !m_PlayerJailed) a.target = PLAYER_TARGET;

		if (a.target == PLAYER_TARGET)
		{
			gx = m_Px;
			gy = m_Py;
		}
		else if (a.target >= 0)
		{
			gx = m_A[a.target].x;
			gy = m_A[a.target].y;
		}
		else
		{
			goal = GOAL_IDLE;
			a.goal = GOAL_IDLE;
			PickNear(HereOf(a), a.x, a.y, 3.f, &gx, &gy);
			dur = 10.f;
			break;
		}

		dur = 9999.f;
		total = 180.f;
		a.repath = 0.7f;
		break;

	case GOAL_CONFRONT:
		dur = 9999.f;
		total = 120.f;
		a.repath = 0.f;
		break;

	case GOAL_JOURNEY:
		// 시작 마을 사람은 바깥 마을 아무 데나, 바깥 마을 사람은 시작 마을로 — 큰길이 거기서 모인다
		BeginJourney(a, (a.village == 0) ? 1 + (int)(Rnd() * (VILLAGE_MAX - 1)) % (VILLAGE_MAX - 1) : 0, 1);
		return;

	default:
	{
		const Village& vi = World_Village(HereOf(a));
		bool social = a.trait[TR_COMPASSION] > 60.f;
		float cx = social ? vi.x : a.homeX;
		float cy = social ? vi.y : a.homeY;
		PickNear(HereOf(a), cx, cy, 5.f, &gx, &gy);
		dur = 15.f + Rnd() * 15.f;
		break;
	}
	}

	a.actTimer = dur;
	a.goalLeft = total;

	// 혼잣말 — 도망과 맞섬은 늘, 나머지는 가끔
	bool loud = (goal == GOAL_FLEE || goal == GOAL_DEFEND || goal == GOAL_CONFRONT);

	if (loud || Rnd() < 0.3f)
	{
		const char* line = (a.age == AGE_CHILD) ? KID_BARK[goal] : BARK[goal][(int)(Rnd() * 2.f) % 2];

		if (goal == GOAL_WORK && a.age != AGE_CHILD) line = WORK_BARK[a.role];
		if (goal == GOAL_FLEE && a.threat < 0 && a.age != AGE_CHILD) line = (Rnd() < 0.5f) ? "사람 살려!" : "저 사람이 미쳤어!";
		if (goal == GOAL_FLEE && a.age == AGE_CHILD) line = "엄마!!";
		if (goal == GOAL_EAT && a.trait[TR_GREED] > 75.f) line = "여관 밥은 비싸. 집에서 먹자.";

		Say(a, line);
	}

	if (goal == GOAL_DEFEND && a.recent[GOAL_DEFEND] < 0.05f) Log(a, "짐승에 맞서 나섰다");

	if (goal == GOAL_FLEE && a.recent[GOAL_FLEE] < 0.05f)
		Log(a, (a.threat >= 0) ? "짐승을 피해 달아났다" : "플레이어를 피해 달아났다");

	if (goal == GOAL_CONFRONT && a.recent[GOAL_CONFRONT] < 0.05f) Log(a, "플레이어에게 맞서 나섰다");

	if (goal == GOAL_ARREST && a.recent[GOAL_ARREST] < 0.05f)
	{
		char lb[96];
		const char* who = (a.target == PLAYER_TARGET) ? "플레이어" : m_A[a.target].name;
		sprintf_s(lb, "%s%s 잡으러 나섰다", who, ObjParticle(who));
		Log(a, lb);
	}

	// 싸움은 FightTick·ConfrontTick 이 끌고 간다
	if (goal == GOAL_DEFEND || goal == GOAL_CONFRONT)
	{
		a.state = ST_PERFORM;
		return;
	}

	if (!TravelTo(a, gx, gy))
	{
		// 못 가면 그 자리에서 한다
		a.state = a.wantInside ? ST_INSIDE : ST_PERFORM;
	}
}

/* ---------- 도착과 수행 ---------- */

void SimWorld::Arrive(Agent& a)
{
	a.moving = false;
	a.path.clear();

	if (a.goal == GOAL_ARREST)
	{
		// 호송을 마쳤으면 끝, 아니면 ArrestTick 이 계속 쫓는다
		if (a.target == -1)
		{
			a.state = ST_IDLE;
			a.goal = GOAL_IDLE;
			a.recent[GOAL_ARREST] = 0.4f;
		}
		else
			a.state = ST_PERFORM;

		return;
	}

	if (a.goal == GOAL_STEAL)
	{
		DoTheft(a);
		a.state = ST_PERFORM;
		a.actTimer = 3.f;
		return;
	}

	if (a.goal == GOAL_DEFEND)
	{
		a.state = ST_PERFORM;
		return;
	}

	if (a.goal == GOAL_TELL)
	{
		a.state = ST_PERFORM;
		a.actTimer = 3.f;

		if (a.target >= 0 && Targetable(a.target) && Dist(a.x, a.y, m_A[a.target].x, m_A[a.target].y) < 2.6f)
			ReportTo(a, m_A[a.target]);
		return;
	}

	if (a.goal == GOAL_JOURNEY)
	{
		// 마을 사이 길을 다 걸었다 — 닿은 마을에 소식을 푼다
		if (a.jStage == 1 || a.jStage == 3) ArriveVillage(a, (a.jStage == 1) ? a.jDest : a.village);

		if (a.jStage == 3)
		{
			a.jStage = 0;
			a.goal = GOAL_IDLE;
			a.state = ST_IDLE;
			a.recent[GOAL_JOURNEY] = 1.f;
			return;
		}

		if (a.jStage == 1)
		{
			a.jStage = 2;
			a.goalLeft = 200.f + Rnd() * 140.f;	// 머무는 시간
		}

		a.state = ST_PERFORM;
		a.actTimer = 30.f + Rnd() * 20.f;
		return;
	}

	a.state = a.wantInside ? ST_INSIDE : ST_PERFORM;

	if (a.goal != GOAL_SOCIALIZE || a.target < 0) return;

	// 상대가 받아 줄 수 있으면 둘이 마주 선다
	Agent& b = m_A[a.target];
	bool free = Targetable(b.id) && !b.held && Dist(a.x, a.y, b.x, b.y) < 2.6f &&
				(b.goal == GOAL_IDLE || b.goal == GOAL_SOCIALIZE || b.goal == GOAL_TRADE_GOODS ||
				 (b.goal == GOAL_WORK && b.trait[TR_DISCIPLINE] < 60.f));

	if (!free)
	{
		a.target = -1;
		return;
	}

	b.goal = GOAL_SOCIALIZE;
	b.target = a.id;
	b.state = ST_PERFORM;
	b.path.clear();
	b.moving = false;
	b.actTimer = a.actTimer;
	b.wantInside = false;

	float dx = b.x - a.x, dy = b.y - a.y;
	float d = sqrtf(dx * dx + dy * dy);

	if (d > 0.01f)
	{
		a.dirX = dx / d;
		a.dirY = dy / d;
		b.dirX = -a.dirX;
		b.dirY = -a.dirY;
	}

	if (Rnd() < 0.5f) Say(a, (m_Bond[a.id][b.id] > 40.f) ? "여어, 잘 지냈나?" : "…날씨가 참 그렇군.");
}

void SimWorld::PerformTick(Agent& a)
{
	const RoleDef& rd = RoleOf(a.role);

	// 집에 들어오면 들고 다니던 물고기를 내려놓는다
	if (a.fishN > 0 && a.state == ST_INSIDE && Dist(a.x, a.y, a.homeX, a.homeY) < 1.6f) DeliverFish(a);

	switch (a.goal)
	{
	case GOAL_EAT:
		a.need[ND_HUNGER] -= 2.4f;
		break;

	case GOAL_SLEEP:
	{
		// 밤이 끝날 때까지, 또는 아직 지쳐 있으면 더 잔다
		int h = m_Clock.Hour();
		bool night = a.nightShift ? (h >= 9 && h < 17) : (h >= 22 || h < 5);

		if (a.actTimer <= 1.f && a.goalLeft > 0.f && (night || a.need[ND_FATIGUE] > 30.f)) a.actTimer += 30.f;
		break;
	}

	case GOAL_WORK:
		a.need[ND_MONEY] -= 0.45f;
		a.need[ND_MEANING] -= 0.05f;
		a.need[ND_FATIGUE] += 1.f / 60.f;
		a.wageAcc += rd.wage / 60.f;

		if (a.wageAcc >= 1.f)
		{
			a.wealth += (int)a.wageAcc;
			a.wageAcc -= (int)a.wageAcc;
		}

		// 어부는 물가에서 낚고, 사냥꾼은 숲에서 가끔 짐승을 길들인다
		if (a.role == ROLE_FISHER) FishTick(a);
		if (a.role == ROLE_HUNTER && a.pet < 0) HuntTick(a);

		// 농부는 맡은 밭을 돌며 심고, 물 주고, 거둔다
		if (a.role == ROLE_FARMER) FarmTick(a);
		break;

	case GOAL_FISH:
		FishTick(a);
		break;

	case GOAL_HUNT:
		HuntTick(a);
		break;

	case GOAL_SOCIALIZE:
		a.need[ND_BELONGING] -= (a.target >= 0) ? 1.6f : 0.8f;

		if (a.target >= 0)
		{
			m_Bond[a.id][a.target] = Clampf(m_Bond[a.id][a.target] + 0.4f, -100.f, 100.f);

			// 상대가 자리를 떴으면 이야기도 끝난다. 마주 서 있으면 소문이 오간다
			Agent& b = m_A[a.target];
			if (!Targetable(b.id) || Dist(a.x, a.y, b.x, b.y) > 3.f)
				a.actTimer = 0.f;
			else
			{
				Share(a, b, 0.25f);
				MaybeBrawl(a);
			}
		}
		break;

	case GOAL_JOURNEY:
		// 머무는 동안 — 여관에서 먹고, 가까운 사람과 소식을 주고받는다
		if (a.jStage != 2) break;

		if (a.need[ND_HUNGER] > 45.f) a.need[ND_HUNGER] -= 2.f;
		a.need[ND_BELONGING] -= 1.f;

		for (int j = 0; j < m_Count; ++j)
		{
			Agent& o = m_A[j];
			if (j == a.id || !o.alive || o.at != a.at || o.state == ST_INSIDE) continue;
			if (Dist(a.x, a.y, o.x, o.y) > 5.f) continue;

			Share(a, o, 0.12f);
			Share(o, a, 0.12f);
		}
		break;

	case GOAL_TRADE_GOODS:
		a.need[ND_MONEY] -= 1.f;
		break;

	case GOAL_SEEK_HELP:
	{
		// 사제가 교회에 있으면 두 배로 낫는다
		bool priest = false;
		for (int j = 0; j < m_Count && !priest; ++j)
		{
			const Agent& p = m_A[j];
			priest = (p.role == ROLE_PRIEST && p.goal == GOAL_WORK && p.state == ST_PERFORM &&
					  Dist(p.x, p.y, a.x, a.y) < 5.f);
		}

		a.hp += (priest ? 1.0f : 0.5f);
		if (a.hp >= a.maxHp * 0.9f) a.actTimer = 0.f;
		break;
	}

	case GOAL_FLEE:
		a.need[ND_SAFETY] -= 3.f;
		break;

	case GOAL_INVESTIGATE:
		a.need[ND_MEANING] -= 1.3f;
		break;

	case GOAL_REPORT:
		a.need[ND_MEANING] -= 1.4f;
		break;

	default:
		break;
	}

	for (int n = 0; n < NEED_COUNT; ++n) a.need[n] = Clampf(a.need[n], 0.f, 100.f);
	if (a.hp > a.maxHp) a.hp = a.maxHp;
}

bool SimWorld::NextStop(Agent& a)
{
	if (a.goal != GOAL_WORK || a.goalLeft <= 0.f) return false;
	if (!InWorkHours(a)) return false;

	float gx, gy;

	if (a.role == ROLE_GUARD)
	{
		// 성문 넷과 광장을 번갈아 돈다
		a.patrol = (a.patrol + 1 + (a.nightShift ? 2 : 0)) % 5;

		if (a.patrol < 4)
		{
			gx = m_GateX[HereOf(a)][a.patrol];
			gy = m_GateY[HereOf(a)][a.patrol];
		}
		else
			PlaceOf(a, PL_PLAZA, &gx, &gy);

		a.actTimer = 8.f;
	}
	else if (a.role == ROLE_CHILD)
	{
		static const int PLAY[4] = { PL_PLAZA, PL_WELL, PL_PASTURE, PL_LAKE };
		PlaceOf(a, PLAY[(int)(Rnd() * 4.f) % 4], &gx, &gy);
		a.actTimer = 15.f + Rnd() * 15.f;
	}
	else if (a.role == ROLE_HUNTER || a.role == ROLE_WANDERER)
	{
		PlaceOf(a, (a.role == ROLE_WANDERER && Rnd() < 0.4f) ? PL_PLAZA : PL_FOREST, &gx, &gy);
		a.actTimer = 15.f + Rnd() * 15.f;
	}
	else
		return false;

	if (!TravelTo(a, gx, gy)) a.state = ST_PERFORM;

	return true;
}

void SimWorld::FinishPerform(Agent& a)
{
	// 낚시를 마쳤다 — 잡은 게 있으면 집으로 가져간다
	if ((a.goal == GOAL_FISH || (a.goal == GOAL_WORK && a.role == ROLE_FISHER)) && !a.carry && a.fishN > 0 &&
		a.state == ST_PERFORM && CarryHome(a))
		return;

	if (a.goal == GOAL_JOURNEY)
	{
		JourneyNext(a);
		return;
	}

	switch (a.goal)
	{
	case GOAL_EAT:
		if (a.target == -2 && a.wealth >= 3)
		{
			a.wealth -= 3;

			for (int j = 0; j < m_Count; ++j)
			{
				if (m_A[j].role != ROLE_INNKEEP || m_A[j].at != a.at) continue;

				m_A[j].wealth += 3;
				break;
			}
		}
		break;

	case GOAL_TRADE_GOODS:
	{
		int spend = 2 + (int)(Rnd() * 4.f);
		if (spend > a.wealth) spend = a.wealth;

		a.wealth -= spend;

		// 파는 쪽 — 근처에서 일하는 행상인이나 환산사
		for (int j = 0; j < m_Count; ++j)
		{
			Agent& s = m_A[j];
			if ((s.role != ROLE_PEDDLER && s.role != ROLE_ASSAYER) || s.goal != GOAL_WORK) continue;
			if (Dist(s.x, s.y, a.x, a.y) > 8.f) continue;

			s.wealth += spend;
			break;
		}

		// 탐욕스러운 사람은 가끔 남는 장사를 한다
		if (Rnd() < a.trait[TR_GREED] / 250.f) a.wealth += spend + 1;
		break;
	}

	default:
		break;
	}

	a.recent[a.goal] = (a.goal == GOAL_IDLE) ? 0.35f : 0.6f;

	if (NextStop(a)) return;

	// 건물에서 나온다
	if (a.state == ST_INSIDE)
	{
		a.x = a.homeX;
		a.y = a.homeY;

		if (a.goal == GOAL_FLEE || (a.goal == GOAL_EAT && a.target != -2))
		{
			// 들어간 문으로 나온다 — 숨은 곳이 집이 아닐 수도 있다
			a.x = a.goalX;
			a.y = a.goalY;
		}
	}

	a.state = ST_IDLE;
	a.target = -1;
	Decide(a, true);
}

/* ---------- 이동 ---------- */

void SimWorld::MoveAgent(Agent& a, float dt)
{
	float speed = 1.9f * (0.75f + a.vigor / 100.f * 0.5f);

	if (a.age == AGE_CHILD) speed *= 0.95f;
	if (a.age == AGE_ELDER) speed *= 0.72f;
	if (a.build == BUILD_HEAVY) speed *= 0.9f;
	if (a.goal == GOAL_FLEE) speed *= 1.7f;
	if (a.goal == GOAL_DEFEND) speed *= 1.45f;

	// 쫓을 때의 순찰병은 빠르다 — 도망쳐도 금방 따라붙는다
	if ((a.role == ROLE_GUARD || a.role == ROLE_JAILER) && (a.goal == GOAL_ARREST || a.goal == GOAL_CONFRONT)) speed *= 1.5f;

	float step = speed * dt;

	while (step > 0.f && a.pathPos < (int)a.path.size())
	{
		float tx = (float)SimNav::UnpackX(a.path[a.pathPos]);
		float ty = (float)SimNav::UnpackY(a.path[a.pathPos]);
		float dx = tx - a.x, dy = ty - a.y;
		float d = sqrtf(dx * dx + dy * dy);

		if (d > 0.001f)
		{
			a.dirX = dx / d;
			a.dirY = dy / d;
		}

		if (d <= step)
		{
			a.x = tx;
			a.y = ty;
			step -= d;
			++a.pathPos;
			continue;
		}

		a.x += dx / d * step;
		a.y += dy / d * step;
		step = 0.f;
	}

	a.moving = true;
	a.walk += dt * (speed / 1.9f) / (float)(m_Speed > 1 ? m_Speed : 1);

	if (a.pathPos >= (int)a.path.size()) Arrive(a);
}

/* ---------- 위협과 싸움 ---------- */

void SimWorld::ScanThreats(const Beasts& beasts)
{
	for (int i = 0; i < m_Count; ++i)
	{
		Agent& a = m_A[i];
		int prev = a.threat;
		a.threat = -1;
		a.threatDist = 999.f;

		if (!Targetable(i)) continue;

		for (int k = 0; k < beasts.Count(); ++k)
		{
			const Beast& b = beasts.At(k);
			if (!b.alive || !b.hostile) continue;

			float d = Dist(a.x, a.y, b.x, b.y);
			if (b.prey == i) d *= 0.6f;   // 나를 노리는 놈이 먼저다

			if (d < 9.f && d < a.threatDist)
			{
				a.threatDist = d;
				a.threat = k;
			}
		}

		if (a.threat < 0) continue;

		a.sawThreat = 0.f;
		float fear = Clampf(100.f - a.threatDist * 10.f, 0.f, 100.f);
		if (beasts.At(a.threat).prey == i) fear = fear > 85.f ? fear : 85.f;
		if (fear > a.need[ND_SAFETY]) a.need[ND_SAFETY] = fear;

		// 새로 보였거나 1초마다 — 달아날지 맞설지 다시 본다
		if (prev < 0 || a.alarmCd <= 0.f)
		{
			a.alarmCd = 1.f;
			ReactToThreat(a);
		}
	}
}

void SimWorld::FightTick(Agent& a, float dt, Beasts& beasts)
{
	(void)dt;

	bool hunting = (a.goal == GOAL_WORK && a.role == ROLE_HUNTER);

	// 사냥꾼은 일하는 동안 가까운 짐승을 찾는다 — 사나운 놈이든 아니든
	if (hunting && (a.target < 0 || !beasts.At(a.target).alive))
	{
		a.target = -1;
		float best = 22.f;

		for (int k = 0; k < beasts.Count(); ++k)
		{
			const Beast& b = beasts.At(k);
			if (!b.alive || World_InSafeZone(b.x, b.y)) continue;

			float d = Dist(a.x, a.y, b.x, b.y);

			if (d < best)
			{
				best = d;
				a.target = k;
			}
		}

		if (a.target < 0) return;	// 사냥감이 없으면 평소처럼 숲을 돈다
	}

	if (a.target < 0 || a.target >= beasts.Count())
	{
		if (!hunting)
		{
			a.state = ST_IDLE;
			a.goal = GOAL_IDLE;
		}
		return;
	}

	Beast* b = beasts.Mutable(a.target);

	if (!b->alive)
	{
		a.target = -1;

		if (!hunting)
		{
			a.recent[GOAL_DEFEND] = 0.3f;
			a.state = ST_IDLE;
			a.goal = GOAL_IDLE;
		}
		else if (!NextStop(a))
			a.state = ST_IDLE;

		return;
	}

	float d = Dist(a.x, a.y, b->x, b->y);
	float range = (a.role == ROLE_HUNTER) ? 5.f : 1.25f;

	// 너무 멀어지면 쫓지 않는다
	if (d > 18.f || (a.goal == GOAL_DEFEND && a.goalLeft <= 0.f))
	{
		a.target = -1;
		a.state = ST_IDLE;
		if (!hunting) a.goal = GOAL_IDLE;
		return;
	}

	if (d > range * 0.9f)
	{
		if (a.state != ST_TRAVEL || a.repath <= 0.f)
		{
			a.repath = 0.6f;

			// 닿을 수 없는 곳 — 울타리 너머나 마을 격자 밖의 짐승을 밤새 노려보고 서 있지 않도록 포기한다.
			// 격자 밖이면 길찾기가 가장 가까운 가장자리로 데려가므로, 도착점이 사거리 밖이어도 포기한다
			if (!TravelTo(a, b->x, b->y) || Dist(a.goalX, a.goalY, b->x, b->y) > range * 0.85f)
			{
				a.target = -1;
				a.recent[GOAL_DEFEND] = 0.8f;
				a.state = ST_IDLE;
				if (!hunting) a.goal = GOAL_IDLE;
			}
		}
		return;
	}

	// 사거리 안 — 멈춰 서서 친다
	a.path.clear();
	a.state = ST_PERFORM;
	a.moving = false;

	if (d > 0.01f)
	{
		a.dirX = (b->x - a.x) / d;
		a.dirY = (b->y - a.y) / d;
	}

	if (a.hitCd > 0.f) return;

	float bonus = 0.f;
	if (a.role == ROLE_GUARD) bonus = 5.f;
	if (a.role == ROLE_HUNTER) bonus = 4.f;
	if (a.role == ROLE_SMITH || a.role == ROLE_WOODSMAN || a.role == ROLE_MINER) bonus = 3.f;

	// 길들인 짐승이 같이 문다
	if (a.pet == BK_WOLF) bonus += 3.f;
	if (a.pet == BK_PANTHER) bonus += 5.f;
	if (a.pet == BK_FOX) bonus += 1.f;

	int dmg = (int)(3.f + a.vigor * 0.07f + bonus + Rnd() * 3.f);

	a.hitCd = (a.role == ROLE_HUNTER) ? 1.4f : 1.05f;
	a.fxT = 0.18f;
	a.fxX = b->x;
	a.fxY = b->y;

	b->hp -= dmg;
	b->hurt = 0.18f;

	if (b->hp > 0) return;

	b->alive = false;
	b->dead = 0.f;

	char buf[96];
	sprintf_s(buf, "%s%s 쓰러뜨렸다", BeastName(b->kind), ObjParticle(BeastName(b->kind)));
	Log(a, buf);

	a.wealth += hunting ? 5 : 2;
	a.need[ND_MEANING] -= 10.f;
	if (a.need[ND_MEANING] < 0.f) a.need[ND_MEANING] = 0.f;
}

void SimWorld::Hurt(int i, float dmg, int beast, const Beasts& beasts)
{
	if (i < 0 || i >= m_Count) return;

	Agent& a = m_A[i];
	if (!Targetable(i)) return;

	a.hp -= dmg;
	a.need[ND_SAFETY] = 100.f;
	a.fxT = 0.12f;
	a.fxX = a.x;
	a.fxY = a.y;

	if (a.hp > 0.f)
	{
		if (Rnd() < 0.3f) Say(a, "아악!");

		a.threat = beast;
		ReactToThreat(a);
		return;
	}

	a.hp = 0.f;
	a.state = ST_DOWNED;
	a.goal = GOAL_IDLE;
	a.actTimer = 120.f;
	a.path.clear();
	a.moving = false;
	a.held = false;

	char buf[120];
	sprintf_s(buf, "%s에게 물려 쓰러졌다", BeastName(beasts.At(beast).kind));
	Log(a, buf);

	sprintf_s(buf, "%s%s %s에게 물려 쓰러졌다", a.name, SubjParticle(a.name), BeastName(beasts.At(beast).kind));
	int f = NewFact(FK_BEAST, HereOf(a), a.id, -1, 0.f, buf);
	Learn(a, f);
	WitnessFact(f, a.x, a.y, 10.f, a.id, -1);
}

/* ---------- 플레이어와 주민 ---------- */

float SimWorld::PlayerDist(const Agent& a) const
{
	return Dist(a.x, a.y, m_Px, m_Py);
}

bool SimWorld::HostileToPlayer(int i) const
{
	if (i < 0 || i >= m_Count || !m_A[i].alive) return false;

	// 갇혀 있는 동안은 아무도 덤비지 않는다 — 간수가 감옥 안의 플레이어를 때리지 않도록
	if (m_PlayerJailed) return false;

	// REPUTATION.md 4절 ATT_HOSTILE 진입 문턱
	return m_A[i].provoked > 0.f || Attitude(i) <= -62.f;
}

float SimWorld::TakePlayerDamage()
{
	float d = m_PendingDmg;
	m_PendingDmg = 0.f;
	return d;
}

int SimWorld::DeadCount() const
{
	int n = 0;
	for (int i = 0; i < m_Count; ++i)
		if (!m_A[i].alive) ++n;

	return n;
}

int SimWorld::DeadCountIn(int village) const
{
	int n = 0;
	for (int i = 0; i < m_Count; ++i)
		if (!m_A[i].alive && m_A[i].village == village) ++n;

	return n;
}

void SimWorld::OnPlayerDown()
{
	for (int i = 0; i < m_Count; ++i)
	{
		Agent& a = m_A[i];
		a.provoked = 0.f;
		a.sawViolence = 0.f;

		if (a.alive && a.goal == GOAL_CONFRONT)
		{
			a.path.clear();
			a.state = ST_IDLE;
			a.goal = GOAL_IDLE;
		}
	}
}

// 달아날지 맞설지 — 짐승 위협과 같은 방식으로 점수를 비교한다
void SimWorld::ReactToPlayer(Agent& a)
{
	if (a.held || a.state == ST_INSIDE || a.state == ST_DOWNED || a.goal == GOAL_JAILED) return;
	if (a.at < 0) return;
	if (a.goal == GOAL_FLEE || a.goal == GOAL_CONFRONT || a.goal == GOAL_DEFEND) return;

	float sc = Score(a, GOAL_CONFRONT);
	float sf = Score(a, GOAL_FLEE);
	float cur = (a.state == ST_IDLE) ? 0.f : Score(a, a.goal);

	if (sc < cur && sf < cur) return;
	if (sc <= 0.f && sf <= 0.f) return;

	a.threat = -1;	 // 짐승이 아니라 사람에게서 달아난다
	BeginGoal(a, (sc > sf) ? GOAL_CONFRONT : GOAL_FLEE);
}

void SimWorld::ConfrontTick(Agent& a)
{
	float d = PlayerDist(a);

	// 화가 풀렸거나 너무 멀어졌다
	if (!HostileToPlayer(a.id) || d > 20.f || a.goalLeft <= 0.f)
	{
		a.path.clear();
		a.state = ST_IDLE;
		a.goal = GOAL_IDLE;
		a.recent[GOAL_CONFRONT] = 0.5f;
		return;
	}

	// 크게 다치면 물러난다
	if (a.hp < a.maxHp * 0.3f)
	{
		a.threat = -1;
		BeginGoal(a, GOAL_FLEE);
		return;
	}

	float range = (a.role == ROLE_HUNTER) ? 5.f : 1.3f;

	// 마을 격자 밖으로 나간 플레이어 — 곧장 쫓는다 (20타일 넘게 벌어지면 위에서 그만둔다)
	bool outside = !m_Nav[HereOf(a)].Inside((int)floorf(m_Px + 0.5f), (int)floorf(m_Py + 0.5f)) || OffGrid(a);

	if (d > range * 0.9f && outside)
	{
		float sp = 1.9f * (0.75f + a.vigor / 200.f);
		if (a.role == ROLE_GUARD || a.role == ROLE_JAILER) sp *= 1.5f;

		ChaseStep(a, m_Px, m_Py, sp);
		return;
	}

	if (d > range * 0.9f)
	{
		if (a.state != ST_TRAVEL || a.repath <= 0.f)
		{
			a.repath = 0.6f;

			// 길이 없으면 쫓지 않는다
			if (!TravelTo(a, m_Px, m_Py) || Dist(a.goalX, a.goalY, m_Px, m_Py) > range + 2.f)
			{
				a.path.clear();
				a.state = ST_IDLE;
				a.goal = GOAL_IDLE;
				a.recent[GOAL_CONFRONT] = 0.5f;
			}
		}
		return;
	}

	// 사거리 안 — 멈춰 서서 친다
	a.path.clear();
	a.state = ST_PERFORM;
	a.moving = false;

	if (d > 0.01f)
	{
		a.dirX = (m_Px - a.x) / d;
		a.dirY = (m_Py - a.y) / d;
	}

	if (a.hitCd > 0.f) return;

	float bonus = 0.f;
	if (a.role == ROLE_GUARD) bonus = 10.f;
	if (a.role == ROLE_JAILER) bonus = 7.f;
	if (a.role == ROLE_HUNTER) bonus = 3.f;
	if (a.role == ROLE_SMITH || a.role == ROLE_WOODSMAN || a.role == ROLE_MINER) bonus = 2.f;

	m_PendingDmg += 3.f + a.vigor * 0.06f + bonus + Rnd() * 2.f;

	a.hitCd = (a.role == ROLE_HUNTER) ? 1.5f : 1.1f;
	if (a.role == ROLE_GUARD || a.role == ROLE_JAILER) a.hitCd = 0.85f;
	a.fxT = 0.18f;
	a.fxX = m_Px;
	a.fxY = m_Py;

	if (Rnd() < 0.25f) Say(a, BARK[GOAL_CONFRONT][(int)(Rnd() * 2.f) % 2]);
}

bool SimWorld::PlayerHit(int i, float dmg)
{
	if (i < 0 || i >= m_Count || !Targetable(i)) return false;

	Agent& v = m_A[i];

	// 먼저 덤빈 사람을 친 것은 정당방위에 가깝다 — 대가가 작다. 수배된 사람을 잡으려 친 것도 같다
	bool selfDefense = (v.goal == GOAL_CONFRONT) || v.crime >= 0;

	// 갑옷 — 순찰병과 간수는 피해를 절반만 받는다
	if (v.role == ROLE_GUARD || v.role == ROLE_JAILER) dmg *= 0.5f;

	v.hp -= dmg;
	v.fxT = 0.12f;
	v.fxX = v.x;
	v.fxY = v.y;
	v.need[ND_SAFETY] = 100.f;
	v.provoked = 90.f;
	m_PlayerBond[i] = Clampf(m_PlayerBond[i] - 25.f, -100.f, 100.f);

	// 목격자 — 밖에 있고 가까운 사람. 아는 사이일수록 크게 돌아선다.
	int witnesses = 0;

	for (int j = 0; j < m_Count; ++j)
	{
		Agent& w = m_A[j];
		if (j == i || !Visible(j) || w.state == ST_DOWNED) continue;
		if (Dist(w.x, w.y, v.x, v.y) > 10.f) continue;

		++witnesses;
		w.sawViolence = 60.f;
		w.need[ND_SAFETY] = 90.f;

		float bond = m_Bond[j][i];
		if (!selfDefense) m_PlayerBond[j] = Clampf(m_PlayerBond[j] - (bond > 30.f ? 15.f : 6.f), -100.f, 100.f);

		// 순찰병과, 친한 사이인 용감한 사람은 함께 덤빈다
		// 친한 사이인 용감한 주민만 함께 덤빈다. 순찰병은 덤비지 않고 잡으러 온다 (수배 → 체포)
		bool joins = (w.role != ROLE_GUARD && w.role != ROLE_JAILER) && bond > 50.f && w.trait[TR_COURAGE] > 60.f;
		if (joins && !selfDefense) w.provoked = 60.f;

		w.alarmCd = 0.f;
	}

	// 악명은 바로 오르지 않는다 — 소문 한 건을 만들고, 아는 사람이 늘어나는 만큼 오른다.
	// 마을 사람 모두가 알게 되면 폭행 8, 살해 30 (REPUTATION.md 5절 · SIMULATION.md 8절)
	int here = (v.at >= 0) ? v.at : World_NearestVillage(v.x, v.y);
	char buf[160];
	int f;

	if (v.hp > 0.f)
	{
		// REPUTATION.md 5절에는 폭행 행이 없다. 절도와 살해 사이로 잡았다.
		m_Player.karma -= selfDefense ? 0.5f : 4.f;
		ApplyFactionDelta(v.faction, selfDefense ? -1.f : -4.f);

		sprintf_s(buf, "이름 모를 길손이 %s%s 때렸다", v.name, ObjParticle(v.name));
		f = NewFact(FK_PLAYER, here, -1, !selfDefense ? CR_ASSAULT : -1, selfDefense ? 2.f : 8.f, buf);

		Say(v, selfDefense ? "크윽…!" : "무슨 짓이오!");
		v.alarmCd = 0.f;
		ReactToPlayer(v);
	}
	else
	{
		v.hp = 0.f;
		v.alive = false;
		v.path.clear();
		v.moving = false;
		v.held = false;

		m_Player.karma -= selfDefense ? 8.f : 25.f;
		ApplyFactionDelta(v.faction, selfDefense ? -8.f : -25.f);

		sprintf_s(buf, "이름 모를 길손이 %s%s 죽였다", v.name, ObjParticle(v.name));
		f = NewFact(FK_PLAYER, here, -1, (!selfDefense && witnesses > 0) ? CR_MURDER : -1, selfDefense ? 10.f : 30.f, buf);

		Log(v, selfDefense ? "플레이어에게 맞서다 죽었다" : "플레이어에게 살해당했다");

		sprintf_s(buf, "목격자 %d명", witnesses);
		if (witnesses > 0) LogText(buf, here);
	}

	// 본 사람과 맞은 사람이 먼저 안다
	if (v.alive) Learn(v, f);
	WitnessFact(f, v.x, v.y, 10.f, v.id, -1);

	// 수배는 순찰병이 알아야 된다 — 직접 봤으면 바로, 아니면 누가 알리러 가거나 소문이 순찰병 귀에 들어가야 한다.
	// 맞은 사람이 가장 잘 알리러 가고, 본 사람은 성격에 따라
	if (m_Facts[f].crime >= 0)
	{
		if (v.alive) WantReport(v, f, 0.35f);

		for (int j = 0; j < m_Count; ++j)
		{
			Agent& w = m_A[j];
			if (j == i || !Visible(j)) continue;
			if (Dist(w.x, w.y, v.x, v.y) > 10.f) continue;

			if (w.role == ROLE_GUARD || w.role == ROLE_JAILER)
				MakeWanted(here, f);
			else
				WantReport(w, f, 0.05f);
		}
	}

	m_Player.karma = Clampf(m_Player.karma, -100.f, 100.f);

	return !v.alive;
}

/* ---------- 법 (docs/LAW.md) ---------- */

static const LawDef LAWS[CR_COUNT] = {
	{ "절도", "남의 것을 훔친 자", 240, 10 },
	{ "폭행", "사람을 친 자", 360, 15 },
	{ "살인", "사람을 죽인 자", 1440, 60 },
	{ "통금 위반", "밤 열한 시부터 새벽 다섯 시까지 까닭 없이 나다닌 자", 120, 4 },
	{ "탈옥", "감옥을 빠져나간 자", 480, 20 },
};

const LawDef& LawOf(int crime)
{
	if (crime < 0 || crime >= CR_COUNT) crime = CR_THEFT;

	return LAWS[crime];
}

void SimWorld::JailDoor(float* x, float* y) const
{
	*x = m_JailX[m_PV];
	*y = m_JailY[m_PV];
}

bool SimWorld::JailerOnDutyIn(int v) const
{
	int ji = (v >= 0 && v < VILLAGE_MAX) ? m_Jailer[v] : -1;
	if (ji < 0 || !m_A[ji].alive) return false;

	const Agent& j = m_A[ji];
	return j.goal == GOAL_WORK && j.state == ST_PERFORM && Dist(j.x, j.y, m_JailX[v], m_JailY[v]) < 4.f;
}

bool SimWorld::JailerOnDuty() const
{
	return JailerOnDutyIn(m_PV);
}

// 뒷돈 — 죄의 무게에 남은 형기를 더한다. 남은 형기 20분마다 동전 한 닢
int SimWorld::BribePrice(int crime, float minutesLeft) const
{
	if (minutesLeft < 0.f) minutesLeft = 0.f;
	return LawOf(crime).fine * 2 + 5 + (int)(minutesLeft / 20.f);
}

void SimWorld::PlayerDeed(const char* text)
{
	int here = World_NearestVillage(m_Px, m_Py);
	int f = NewFact(FK_PLAYER, here, -1, -1, 0.f, text);
	WitnessFact(f, m_Px, m_Py, 12.f, -1, -1);
	LogText(text, here);
}

void SimWorld::GiftFromPlayer(int i, float bond, const char* line)
{
	if (i < 0 || i >= m_Count || !m_A[i].alive) return;

	m_PlayerBond[i] = Clampf(m_PlayerBond[i] + bond, -100.f, 100.f);
	if (line) Say(m_A[i], line);
}

void SimWorld::PayAgent(int i, int coins)
{
	if (i >= 0 && i < m_Count) m_A[i].wealth += coins;
}

int SimWorld::CountPrisoners(int village) const
{
	int n = 0;
	for (int i = 0; i < m_Count; ++i)
	{
		const Agent& a = m_A[i];
		if (village >= 0 && a.at != village) continue;
		if (a.alive && a.goal == GOAL_JAILED && a.state == ST_INSIDE) ++n;
	}

	return n;
}

int SimWorld::CountWanted(int village) const
{
	int n = 0;
	for (int i = 0; i < m_Count; ++i)
	{
		const Agent& a = m_A[i];
		if (village >= 0 && a.at != village) continue;
		if (a.alive && a.crime >= 0 && a.goal != GOAL_JAILED) ++n;
	}

	return n;
}

// 플레이어의 수배는 마을마다 다르다 — 그 마을에 닿은, 아직 죗값을 치르지 않은 소문 중 가장 무거운 죄
int SimWorld::PlayerCrimeIn(int village) const
{
	if (village < 0 || village >= VILLAGE_MAX) return -1;

	int worst = -1;

	for (int f = 0; f < FACT_CAP; ++f)
	{
		const Fact& ft = m_Facts[f];
		if (!ft.used || ft.kind != FK_PLAYER || ft.crime < 0 || ft.resolved) continue;
		if (!(ft.wanted & (1u << village))) continue;

		if (worst < 0 || LawOf(ft.crime).sentence > LawOf(worst).sentence) worst = ft.crime;
	}

	return worst;
}

float SimWorld::PlayerSentence() const
{
	float s = 0.f;

	for (int f = 0; f < FACT_CAP; ++f)
	{
		const Fact& ft = m_Facts[f];
		if (!ft.used || ft.kind != FK_PLAYER || ft.crime < 0 || ft.resolved) continue;
		if (!(ft.wanted & (1u << m_PV))) continue;

		s += (float)LawOf(ft.crime).sentence;
	}

	if (s <= 0.f) return 0.f;

	s += m_SentenceExtra;
	return s > 2880.f ? 2880.f : s;
}

// 게임 쪽에서 생긴 죄 (탈옥). 그 자리에 있던 마을이 바로 안다
void SimWorld::AddPlayerCrime(int crime)
{
	if (crime < 0 || crime >= CR_COUNT) return;

	char buf[120];

	if (crime == CR_ESCAPE)
		sprintf_s(buf, "이름 모를 길손이 %s 감옥을 빠져나갔다", World_Village(m_PV).name);
	else
		sprintf_s(buf, "이름 모를 길손이 %s 혐의를 받았다", LawOf(crime).name);

	int f = NewFact(FK_PLAYER, m_PV, -1, crime, 6.f, buf);
	VillageLearns(m_PV, f);
	MakeWanted(m_PV, f);	// 순찰병·간수가 직접 본 일이다
	WitnessFact(f, m_Px, m_Py, 12.f, -1, -1);
}

// 죗값을 치렀다 — 이 마을이 아는 죄는 모두 끝난 일이 된다. 다른 마을에 이미 퍼진 소문도 같이 끝난다
void SimWorld::ClearPlayerCrime()
{
	for (int f = 0; f < FACT_CAP; ++f)
	{
		Fact& ft = m_Facts[f];
		if (ft.used && ft.kind == FK_PLAYER && ft.crime >= 0 && (ft.wanted & (1u << m_PV))) ft.resolved = true;
	}

	m_SentenceExtra = 0.f;
	m_ArrestReq = -1;
}

void SimWorld::SetPlayerJailed(bool on)
{
	m_PlayerJailed = on;
	m_ArrestReq = -1;

	if (!on) return;

	// 갇힌 사람을 더 쫓지 않는다
	for (int i = 0; i < m_Count; ++i)
	{
		Agent& a = m_A[i];
		a.provoked = 0.f;

		bool chasing = (a.goal == GOAL_ARREST && a.target == PLAYER_TARGET) || a.goal == GOAL_CONFRONT;

		if (a.alive && chasing)
		{
			a.path.clear();
			a.state = ST_IDLE;
			a.goal = GOAL_IDLE;
		}
	}
}

bool SimWorld::TakeArrestRequest(int* guard)
{
	if (m_ArrestReq < 0 || m_PlayerJailed || PlayerCrime() < 0) return false;

	*guard = m_ArrestReq;
	m_ArrestReq = -1;
	return true;
}

void SimWorld::ResolveArrest(int guard, int outcome, int coins)
{
	if (guard < 0 || guard >= m_Count) return;

	Agent& g = m_A[guard];
	int v = HereOf(g);

	switch (outcome)
	{
	case ARREST_COMPLY:
	case ARREST_BRIBE_FAILED:
		if (outcome == ARREST_BRIBE_FAILED)
		{
			m_SentenceExtra += 120.f;
			Say(g, "뇌물까지?");
		}

		// 감옥까지 데려간다
		g.target = -1;
		g.goalLeft = 120.f;
		if (!TravelTo(g, m_JailX[v], m_JailY[v])) g.state = ST_IDLE;
		Log(g, "플레이어를 붙잡아 감옥에 넣었다");
		break;

	case ARREST_BRIBED:
		g.wealth += coins;
		g.path.clear();
		g.state = ST_IDLE;
		g.goal = GOAL_IDLE;
		g.recent[GOAL_ARREST] = 1.f;
		ClearPlayerCrime();
		break;

	default:
		// 저항 — 근처 순찰병이 모두 덤빈다
		for (int i = 0; i < m_Count; ++i)
		{
			Agent& o = m_A[i];
			if (!o.alive || o.role != ROLE_GUARD || Dist(o.x, o.y, g.x, g.y) > 15.f) continue;

			o.provoked = 60.f;
			o.alarmCd = 0.f;
			o.goal = GOAL_IDLE;
			o.state = ST_IDLE;
		}

		Say(g, "저항하는가!");
		break;
	}
}

// 훔칠 상대 — 같은 마을 안에 밖에 있고, 돈이 있고, 순찰병이 아닌 사람
int SimWorld::PickMark(const Agent& a) const
{
	int best = -1;
	float bv = -1e9f;

	for (int j = 0; j < m_Count; ++j)
	{
		const Agent& b = m_A[j];
		if (j == a.id || !Targetable(j) || b.held || (b.wealth < 15 && b.fishN == 0) || b.at != a.at) continue;
		if (b.role == ROLE_GUARD || b.role == ROLE_JAILER || b.goal == GOAL_JAILED) continue;

		float d = Dist(a.x, a.y, b.x, b.y);
		if (d > 25.f) continue;

		float v = b.wealth + b.fishN * 8.f - d * 2.f;

		if (v > bv)
		{
			bv = v;
			best = j;
		}
	}

	return best;
}

// 순찰병이 쫓을 죄인 — 같은 마을 안의 가장 가까운 사람
int SimWorld::PickWanted(const Agent& g) const
{
	int best = -1;
	float bd = 30.f;

	for (int j = 0; j < m_Count; ++j)
	{
		const Agent& c = m_A[j];
		if (j == g.id || !Targetable(j) || c.crime < 0 || c.goal == GOAL_JAILED || c.bound || c.at != g.at) continue;

		float d = Dist(g.x, g.y, c.x, c.y);

		if (d < bd)
		{
			bd = d;
			best = j;
		}
	}

	return best;
}

// 이야기하다 시비가 붙는다. 성질 급하고 규율 없는 사람, 사이 나쁜 상대, 저녁 여관에서 잦다
void SimWorld::MaybeBrawl(Agent& a)
{
	if (a.age == AGE_CHILD || a.crime >= 0) return;
	if (a.role == ROLE_GUARD || a.role == ROLE_JAILER) return;

	Agent& b = m_A[a.target];
	if (b.age == AGE_CHILD) return;

	float disc = a.trait[TR_DISCIPLINE] / 100.f;
	float cour = a.trait[TR_COURAGE] / 100.f;
	float comp = a.trait[TR_COMPASSION] / 100.f;
	float temper = (1.f - disc) * 0.6f + cour * 0.3f + (1.f - comp) * 0.3f;

	float bond = m_Bond[a.id][b.id];
	float grudge = (bond < 0.f) ? -bond / 100.f : 0.f;

	// 저녁 여관 — 술이 들어가면 말이 거칠어진다
	float mul = 1.f;
	int h = m_Clock.Hour();
	if (h >= 18 || h < 1)
	{
		float ix, iy;
		PlaceOf(a, PL_INN, &ix, &iy);
		if (Dist(a.x, a.y, ix, iy) < 4.f) mul = 4.f;
	}

	float p = 0.0008f * temper * (1.f + grudge * 4.f) * mul;
	if (Rnd() >= p) return;

	// 주먹다짐 — 죽이지는 않는다
	b.hp -= 8.f + a.vigor * 0.1f;
	if (b.hp < 1.f) b.hp = 1.f;

	m_Bond[a.id][b.id] = Clampf(m_Bond[a.id][b.id] - 40.f, -100.f, 100.f);
	m_Bond[b.id][a.id] = Clampf(m_Bond[b.id][a.id] - 40.f, -100.f, 100.f);

	Say(a, "뭐라고?!");
	Say(b, "아이고!");

	int seen = 0;
	for (int j = 0; j < m_Count; ++j)
	{
		if (j == a.id || j == b.id || !Visible(j)) continue;
		if (Dist(m_A[j].x, m_A[j].y, a.x, a.y) <= 8.f) ++seen;
	}

	char buf[128];

	// 맞은 사람이 신고할 수도 있다
	if (seen > 0 || Rnd() < 0.6f)
	{
		a.crime = CR_ASSAULT;
		sprintf_s(buf, "%s%s 주먹다짐을 벌였다", b.name, WithParticle(b.name));
		Log(a, buf);

		sprintf_s(buf, "%s%s %s%s 주먹다짐을 벌였다", a.name, SubjParticle(a.name), b.name, WithParticle(b.name));
		int f = NewFact(FK_BRAWL, HereOf(a), a.id, CR_ASSAULT, 0.f, buf);
		Learn(a, f);
		Learn(b, f);
		WitnessFact(f, a.x, a.y, 8.f, a.id, b.id);
	}
	else
	{
		LogText("여관 뒤에서 누군가 맞았다", a.at);
	}

	a.actTimer = 0.f;
	b.actTimer = 0.f;
}

void SimWorld::DoTheft(Agent& a)
{
	if (a.target < 0) return;

	Agent& v = m_A[a.target];
	if (!Targetable(v.id) || Dist(a.x, a.y, v.x, v.y) > 2.2f) return;

	int amt = (int)(v.wealth * 0.3f);
	if (amt < 3) amt = 3;
	if (amt > 20) amt = 20;
	if (amt > v.wealth) amt = v.wealth;
	if (amt <= 0 && v.fishN == 0) return;
	if (amt < 0) amt = 0;

	v.wealth -= amt;
	a.wealth += amt;

	// 들고 가던 물고기도 채 간다
	while (v.fishN > 0 && a.fishN < 6) a.fishKind[a.fishN++] = v.fishKind[--v.fishN];
	a.need[ND_MONEY] = Clampf(a.need[ND_MONEY] - 30.f, 0.f, 100.f);

	// 목격자 — 가까이 밖에 있던 사람
	int seen = 0;

	for (int j = 0; j < m_Count; ++j)
	{
		if (j == a.id || j == v.id || !Visible(j)) continue;
		if (Dist(m_A[j].x, m_A[j].y, a.x, a.y) > 8.f) continue;

		++seen;
		m_Bond[j][a.id] = Clampf(m_Bond[j][a.id] - 10.f, -100.f, 100.f);
	}

	bool noticed = Rnd() < 0.25f + v.trait[TR_SUSPICION] / 200.f;
	char buf[128];

	if (seen > 0 || noticed)
	{
		a.crime = CR_THEFT;
		m_Bond[v.id][a.id] = Clampf(m_Bond[v.id][a.id] - 30.f, -100.f, 100.f);
		sprintf_s(buf, "%s의 돈주머니를 털다 들켰다", v.name);
		Log(a, buf);
		Say(v, (v.age == AGE_CHILD) ? "도둑이야! 엄마!" : "도둑이야!");

		sprintf_s(buf, "%s%s %s의 돈주머니를 털었다", a.name, SubjParticle(a.name), v.name);
		int f = NewFact(FK_THEFT, HereOf(a), a.id, CR_THEFT, 0.f, buf);
		Learn(v, f);
		WitnessFact(f, a.x, a.y, 8.f, a.id, v.id);
	}
	else
	{
		// 아무도 못 봤다 — 누가 했는지는 적지 않는다
		sprintf_s(buf, "%s의 돈주머니가 가벼워졌다", v.name);
		LogText(buf, a.at);
	}
}

void SimWorld::Arrest(Agent& g, Agent& c)
{
	int v = HereOf(g);

	c.goal = GOAL_JAILED;
	c.target = g.id;
	c.held = false;
	c.path.clear();
	c.jailT = (float)LawOf(c.crime).sentence;
	c.wantInside = true;
	c.goalLeft = 1e9f;
	c.actTimer = 1e9f;

	if (!TravelTo(c, m_JailX[v], m_JailY[v]))
	{
		c.x = m_JailX[v];
		c.y = m_JailY[v];
		c.state = ST_INSIDE;
	}

	Say(c, (c.age == AGE_CHILD) ? "잘못했어요…" : ((c.trait[TR_COURAGE] > 60.f) ? "억울하오!" : "알았소, 알았소."));

	char buf[128];
	sprintf_s(buf, "%s%s %s 혐의로 붙잡았다", c.name, ObjParticle(c.name), LawOf(c.crime).name);
	Log(g, buf);

	sprintf_s(buf, "%s%s %s 혐의로 감옥에 갇혔다", c.name, SubjParticle(c.name), LawOf(c.crime).name);
	int f = NewFact(FK_ARREST, v, c.id, -1, 0.f, buf);
	Learn(g, f);
	Learn(c, f);
	WitnessFact(f, c.x, c.y, 8.f, g.id, c.id);

	// 감옥까지 데려간다
	g.target = -1;
	g.goalLeft = 120.f;
	if (!TravelTo(g, m_JailX[v], m_JailY[v])) g.state = ST_IDLE;
}

/* ---------- 현상금 ---------- */

int SimWorld::VillagerBounty(int i) const
{
	if (i < 0 || i >= m_Count || m_A[i].crime < 0) return 0;

	return LawOf(m_A[i].crime).fine * 2 + 5;
}

int SimWorld::PlayerBind(int i)
{
	if (i < 0 || i >= m_Count) return 1;

	Agent& a = m_A[i];
	if (!a.alive || a.crime < 0 || a.goal == GOAL_JAILED || a.bound) return 1;
	if (a.state != ST_DOWNED && a.hp > a.maxHp * 0.6f) return 2;

	a.bound = 1;
	a.goal = GOAL_IDLE;
	a.state = ST_IDLE;
	a.path.clear();
	a.held = false;
	a.target = -1;
	a.provoked = 0.f;
	a.carry = 0;
	if (a.hp < a.maxHp * 0.2f) a.hp = a.maxHp * 0.2f;

	Say(a, (a.age == AGE_CHILD) ? "놔 줘요…" : (a.trait[TR_COURAGE] > 60.f ? "두고 보자…" : "제발 봐주시오…"));

	char buf[128];
	sprintf_s(buf, "현상금을 노린 길손에게 %s 혐의로 묶였다", LawOf(a.crime).name);
	Log(a, buf);
	return 0;
}

int SimWorld::BoundCount() const
{
	int n = 0;
	for (int i = 0; i < m_Count; ++i)
		if (m_A[i].alive && m_A[i].bound) ++n;

	return n;
}

void SimWorld::ReleaseBound()
{
	for (int i = 0; i < m_Count; ++i)
	{
		Agent& a = m_A[i];
		if (!a.bound) continue;

		a.bound = 0;
		a.state = ST_IDLE;
		Say(a, "이때다!");
	}
}

// 순찰병 곁 — 끌고 온 사람을 모두 넘기고 현상금을 받는다. 순찰병이 감옥까지 데려간다
int SimWorld::DeliverBound(int guard)
{
	if (guard < 0 || guard >= m_Count || !m_A[guard].alive) return 0;

	Agent& g = m_A[guard];
	int total = 0, n = 0;

	for (int i = 0; i < m_Count; ++i)
	{
		Agent& c = m_A[i];
		if (!c.alive || !c.bound || Dist(c.x, c.y, m_Px, m_Py) > 5.f) continue;

		total += VillagerBounty(i);
		++n;
		c.bound = 0;
		c.state = ST_IDLE;
		if (c.at < 0) c.at = HereOf(g);
		Arrest(g, c);
	}

	if (n == 0) return 0;

	// 순찰병은 한 사람만 데려갈 수 있다 — 나머지는 감옥으로 곧장 걸어간다 (Arrest 가 길을 낸다)
	m_Player.karma = Clampf(m_Player.karma + 2.f * n, -100.f, 100.f);
	ApplyFactionDelta(FACTION_VILLAGE, 1.5f * n);
	m_PlayerBond[guard] = Clampf(m_PlayerBond[guard] + 6.f, -100.f, 100.f);

	char buf[128];
	sprintf_s(buf, "이름 모를 길손이 수배자 %d명을 붙잡아 순찰병에게 넘겼다", n);
	PlayerDeed(buf);
	Say(g, (n > 1) ? "대단하군. 현상금은 여기 있소." : "수고했소. 현상금이오.");
	return total;
}

int SimWorld::PlayerBounty() const
{
	int total = 0;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		int c = PlayerCrimeIn(v);
		if (c >= 0) total += LawOf(c).fine * 3 + (int)m_InfamyV[v];
	}

	return total;
}

// 현상금이 가장 큰 마을 — 사냥꾼이 플레이어를 끌고 갈 곳
int SimWorld::PlayerBountyVillage() const
{
	int best = -1, bv = 0;

	for (int v = 0; v < VILLAGE_MAX; ++v)
	{
		int c = PlayerCrimeIn(v);
		int b = (c >= 0) ? LawOf(c).fine * 3 + (int)m_InfamyV[v] : 0;
		if (b > bv)
		{
			bv = b;
			best = v;
		}
	}

	return best;
}

void SimWorld::ArrestTick(Agent& g)
{
	if (g.target == -1) return;	  // 호송 중 — 감옥 문 앞에 닿으면 Arrive 가 끝낸다

	float tx, ty;
	bool valid;

	if (g.target == PLAYER_TARGET)
	{
		// 마을에서 너무 멀리 달아나면 (큰길 절반쯤) 그만 쫓는다
		const Village& vi = World_Village(HereOf(g));
		valid = (PlayerCrimeIn(HereOf(g)) >= 0 && !m_PlayerJailed && Dist(m_Px, m_Py, vi.x, vi.y) < 75.f);
		tx = m_Px;
		ty = m_Py;
	}
	else
	{
		const Agent& c = m_A[g.target];
		valid = c.alive && c.crime >= 0 && c.goal != GOAL_JAILED && Targetable(c.id) && c.at == g.at;
		tx = c.x;
		ty = c.y;
	}

	if (!valid || g.goalLeft <= 0.f)
	{
		g.path.clear();
		g.state = ST_IDLE;
		g.goal = GOAL_IDLE;
		g.recent[GOAL_ARREST] = 0.4f;
		return;
	}

	float d = Dist(g.x, g.y, tx, ty);

	// 마을 격자 밖 — 가장자리까지는 길을 찾아 나가고, 그 뒤로는 곧장 쫓는다
	bool outside = !m_Nav[HereOf(g)].Inside((int)floorf(tx + 0.5f), (int)floorf(ty + 0.5f)) || OffGrid(g);

	if (d > 1.3f && outside)
	{
		ChaseStep(g, tx, ty, 1.9f * (0.75f + g.vigor / 200.f) * 1.5f);
		return;
	}

	if (d > 1.3f)
	{
		if (g.state != ST_TRAVEL || g.repath <= 0.f)
		{
			g.repath = 0.7f;

			if (!TravelTo(g, tx, ty) || Dist(g.goalX, g.goalY, tx, ty) > 3.f)
			{
				g.path.clear();
				g.state = ST_IDLE;
				g.goal = GOAL_IDLE;
				g.recent[GOAL_ARREST] = 0.4f;
			}
		}
		return;
	}

	g.path.clear();
	g.state = ST_PERFORM;
	g.moving = false;

	if (d > 0.01f)
	{
		g.dirX = (tx - g.x) / d;
		g.dirY = (ty - g.y) / d;
	}

	if (g.target == PLAYER_TARGET)
	{
		// 게임 쪽이 대화로 받는다
		if (m_ArrestReq < 0)
		{
			m_ArrestReq = g.id;
			Say(g, "거기 서시오!");
		}
		return;
	}

	Arrest(g, m_A[g.target]);
}

void SimWorld::Release(Agent& a)
{
	int v = HereOf(a);

	a.crime = -1;
	a.jailT = 0.f;
	a.goal = GOAL_IDLE;
	a.state = ST_IDLE;
	a.target = -1;
	a.x = m_JailX[v];
	a.y = m_JailY[v];
	a.path.clear();
}

// 감옥 안 — 형기가 줄고, 한 시간에 한 번 간수에게 뒷돈을 내밀어 본다
void SimWorld::JailTick(Agent& a)
{
	int v = HereOf(a);

	a.jailT -= 1.f;
	a.need[ND_HUNGER] = Clampf(a.need[ND_HUNGER] - 4.f / 60.f, 0.f, 100.f);	  // 밥은 나온다
	a.need[ND_FATIGUE] = Clampf(a.need[ND_FATIGUE] - 4.f / 60.f, 0.f, 100.f);

	if (m_Clock.minute % 60 == 0 && JailerOnDutyIn(v))
	{
		Agent& j = m_A[m_Jailer[v]];
		int price = BribePrice(a.crime, a.jailT);

		if (a.wealth >= price)
		{
			float chance = Clampf(j.trait[TR_GREED] / 100.f * 0.9f - j.trait[TR_DISCIPLINE] / 100.f * 0.3f, 0.02f, 0.9f);

			if (Rnd() < chance)
			{
				a.wealth -= price;
				j.wealth += price;
				Log(a, "간수에게 뒷돈을 주고 풀려났다");
				Release(a);
				return;
			}

			if (Rnd() < 0.3f) Log(j, "죄수의 뒷돈을 거절했다");
		}
	}

	if (a.jailT <= 0.f)
	{
		Log(a, "형기를 마치고 풀려났다");
		Release(a);
	}
}

// 밤 열한 시부터 새벽 다섯 시 — 순찰병 눈에 띈 사람은 통금 위반. 열 시부터 한 시간은 집에 갈 여유
void SimWorld::CurfewCheck()
{
	int h = m_Clock.Hour();
	if (!(h >= 23 || h < 5)) return;

	for (int gi = 0; gi < m_Count; ++gi)
	{
		const Agent& g = m_A[gi];
		if (!Targetable(gi) || g.role != ROLE_GUARD || g.provoked > 0.f || g.at < 0) continue;

		for (int i = 0; i < m_Count; ++i)
		{
			Agent& c = m_A[i];
			if (i == gi || !Targetable(i) || c.crime >= 0 || c.at != g.at) continue;
			if (c.role == ROLE_GUARD || c.role == ROLE_JAILER || c.nightShift || c.age == AGE_CHILD) continue;

			// 집으로 가는 중이거나 급한 일이면 봐준다
			bool loitering = (c.goal == GOAL_IDLE || c.goal == GOAL_SOCIALIZE || c.goal == GOAL_STEAL ||
							  c.goal == GOAL_INVESTIGATE || c.goal == GOAL_TRADE_GOODS);
			if (!loitering || Dist(c.x, c.y, g.x, g.y) > 8.f) continue;

			c.crime = CR_CURFEW;
			Log(c, "통금을 어기다 순찰병 눈에 띄었다");
		}
	}
}

/* ---------- 여정 — 마을 사이를 오가는 사람 ---------- */

// 행상인과 떠돌이는 거의 날마다, 호기심 많은 사람은 가끔 떠난다. 마을을 지키는 자리는 떠나지 않는다
float SimWorld::JourneyScore(const Agent& a) const
{
	if (a.at != a.village || a.age != AGE_ADULT || a.crime >= 0 || a.nightShift || a.deficit) return 0.f;

	// 이야기에 나오는 시작 마을 사람은 행상인과 떠돌이만 떠난다 — 단서를 줄 사람이 자리를 비우지 않도록
	if (a.authored >= 0 && a.role != ROLE_PEDDLER && a.role != ROLE_WANDERER) return 0.f;

	// 아침에 떠나야 해 지기 전에 돌아온다
	int h = m_Clock.Hour();
	if (h < 6 || h >= 13) return 0.f;

	float base = 0.f;
	int coolDays = 3;
	float cur = a.trait[TR_CURIOSITY] / 100.f;

	switch (a.role)
	{
	case ROLE_PEDDLER:
		base = 1.f;
		coolDays = 1;
		break;
	case ROLE_WANDERER:
		base = 0.85f;
		coolDays = 1;
		break;
	case ROLE_GUARD:
	case ROLE_JAILER:
	case ROLE_INNKEEP:
	case ROLE_PRIEST:
	case ROLE_ELDER:
		return 0.f;
	default:
		// 호기심 있는 사람은 이틀에 한 번쯤 이웃 마을에 다녀온다
		if (cur < 0.35f) return 0.f;
		base = 0.38f;
		coolDays = 2;
		break;
	}

	// 다시 떠나기까지 — 두 시간 여유를 둬서 같은 시각에 묶이지 않게 한다
	if (NowStamp() - a.lastTrip < coolDays * 1440 - 120) return 0.f;

	return base * (0.6f + cur * 0.6f) * (1.f - a.need[ND_FATIGUE] / 150.f) * (1.f - a.need[ND_HUNGER] / 200.f);
}

// 지금 자리에서 to 마을 광장(돌아가는 길이면 집 앞)까지 — 출발 마을 격자 → 큰길 → 도착 마을 격자
bool SimWorld::BuildJourney(Agent& a, int to)
{
	int from = a.at;
	int corr = (from > 0) ? from : ((to > 0) ? to : a.jCorr);
	if (corr <= 0 || to < 0 || to >= VILLAGE_MAX || from == to) return false;

	// 큰길은 시작 마을에서 corr 쪽 성문으로 나가 corr 의 반대쪽 성문으로 들어간다
	int dir = World_VillageDir(corr);
	float tgx, tgy;
	World_Gate(to, (to == 0) ? dir : (dir ^ 1), &tgx, &tgy);

	std::vector<int> seg;
	a.path.clear();

	float sx = a.x, sy = a.y;

	if (from >= 0)
	{
		float fgx, fgy;
		World_Gate(from, (from == 0) ? dir : (dir ^ 1), &fgx, &fgy);

		SimNav& nav = m_Nav[from];
		int ax, ay, bx, by;

		if (!nav.NearestFree(a.x, a.y, &ax, &ay) || !nav.NearestFree(fgx, fgy, &bx, &by)) return false;
		if (!nav.FindPath(ax, ay, bx, by, seg)) return false;

		a.path.insert(a.path.end(), seg.begin(), seg.end());
		sx = (float)bx;
		sy = (float)by;
	}

	// 큰길 — 한 칸씩 길 위의 점을 잇는다. 길은 물을 둑으로 건너므로 막히지 않는다
	if (dir == 2 || dir == 3)
	{
		int x0 = (int)floorf(sx + 0.5f), x1 = (int)floorf(tgx + 0.5f);
		int step = (x1 > x0) ? 1 : -1;

		for (int x = x0 + step; x != x1 + step; x += step) a.path.push_back(SimNav::Pack(x, World_RoadY(x)));
	}
	else
	{
		int y0 = (int)floorf(sy + 0.5f), y1 = (int)floorf(tgy + 0.5f);
		int step = (y1 > y0) ? 1 : -1;

		for (int y = y0 + step; y != y1 + step; y += step) a.path.push_back(SimNav::Pack(World_RoadX(y), y));
	}

	// 닿은 마을 안 — 성문에서 광장 근처, 또는 집 앞까지
	float dx, dy;
	Place p;

	if (to == a.village)
	{
		dx = a.homeX;
		dy = a.homeY;
	}
	else
	{
		World_VillagePlace(to, PL_PLAZA, &p);
		if (!PickNear(to, p.x, p.y, p.radius + 2.f, &dx, &dy))
		{
			dx = p.x;
			dy = p.y;
		}
	}

	SimNav& nav = m_Nav[to];
	int ax, ay, bx, by;

	if (!nav.NearestFree(tgx, tgy, &ax, &ay) || !nav.NearestFree(dx, dy, &bx, &by)) return false;
	if (!nav.FindPath(ax, ay, bx, by, seg)) return false;

	a.path.insert(a.path.end(), seg.begin(), seg.end());

	a.goalX = (float)bx;
	a.goalY = (float)by;
	a.jCorr = corr;
	a.at = -1;	 // 길 위 — 어느 마을의 격자도 쓰지 않는다
	a.pathPos = 0;
	a.state = ST_TRAVEL;
	return true;
}

// stage 1 떠남, 3 돌아감
void SimWorld::BeginJourney(Agent& a, int to, int stage)
{
	int from = a.at;

	a.goal = GOAL_JOURNEY;
	a.target = -1;
	a.wantInside = false;
	a.moving = false;
	a.jStage = stage;
	a.jDest = to;

	if (stage == 1) a.lastTrip = NowStamp();

	if (!BuildJourney(a, to))
	{
		// 길을 못 찾았다. 돌아가는 길이면 집 앞으로 옮겨 놓는다 — 길 위에 영영 남지 않도록
		if (stage == 3)
		{
			a.x = a.homeX;
			a.y = a.homeY;
			a.at = a.village;
		}

		a.lastTrip = NowStamp();
		a.jStage = 0;
		a.goal = GOAL_IDLE;
		a.state = ST_IDLE;
		a.path.clear();
		return;
	}

	a.actTimer = 9999.f;
	a.goalLeft = 600.f;

	char buf[96];

	if (stage == 1)
	{
		Say(a, BARK[GOAL_JOURNEY][(int)(Rnd() * 2.f) % 2]);
		sprintf_s(buf, "%s 쪽으로 길을 떠났다", World_Village(to).name);

		// 떠나는 순간에는 아직 출발 마을에 있다 — 기록에 그 마을 이름이 붙도록
		a.at = from;
		Log(a, buf);
		a.at = -1;
	}
}

// 머무는 동안 자리를 옮기다가, 시간이 다 되면 돌아간다
void SimWorld::JourneyNext(Agent& a)
{
	if (a.jStage == 2 && a.goalLeft > 0.f)
	{
		static const int SPOTS[4] = { PL_PLAZA, PL_INN, PL_WELL, PL_GUILD };
		float gx, gy;

		PlaceOf(a, SPOTS[(int)(Rnd() * 4.f) % 4], &gx, &gy);
		a.actTimer = 30.f + Rnd() * 20.f;
		if (!TravelTo(a, gx, gy)) a.state = ST_PERFORM;
		return;
	}

	if (a.jStage == 2)
	{
		BeginJourney(a, a.village, 3);
		return;
	}

	a.jStage = 0;
	a.goal = GOAL_IDLE;
	a.state = ST_IDLE;
	Decide(a, true);
}

// 마을에 닿았다 — 들고 온 소문이 그 마을에 풀린다
void SimWorld::ArriveVillage(Agent& a, int v)
{
	a.at = v;

	int news = 0;

	for (int f = 0; f < FACT_CAP; ++f)
	{
		const Fact& ft = m_Facts[f];
		if (!ft.used || !(a.knows & (1ull << f))) continue;

		if (!(ft.known & (1u << v)) && NowStamp() - ft.stamp < RUMOR_LIFE)
		{
			VillageLearns(v, f);
			++news;
		}

		// 집에 돌아왔다 — 밖에서 들은 소문이 이제 이 마을 사람의 입으로 퍼진다
		CountInfamy(a, f);
	}

	char buf[96];

	if (v != a.village)
	{
		if (news > 0)
			sprintf_s(buf, "%s에서 소식 %d건을 들고 왔다", World_Village(a.village).name, news);
		else
			sprintf_s(buf, "%s에서 왔다", World_Village(a.village).name);

		Log(a, buf);
	}
	else if (news > 0)
	{
		sprintf_s(buf, "다른 마을 소식 %d건을 안고 돌아왔다", news);
		Log(a, buf);
	}
}

int SimWorld::TravelerCount() const
{
	int n = 0;
	for (int i = 0; i < m_Count; ++i)
		if (m_A[i].alive && m_A[i].goal == GOAL_JOURNEY) ++n;

	return n;
}

/* ---------- 소문 (SIMULATION.md 8절) ---------- */

// 빈 칸, 없으면 가장 오래된 칸에 적는다. 아직 끝나지 않은 플레이어 수배 사유는 덮어쓰지 않는다
int SimWorld::NewFact(int kind, int village, int subject, int crime, float infamy, const char* text)
{
	int slot = -1, oldest = -1, oldSeq = 0x7fffffff;

	for (int f = 0; f < FACT_CAP; ++f)
	{
		const Fact& ft = m_Facts[f];

		if (!ft.used)
		{
			slot = f;
			break;
		}

		bool keep = (ft.kind == FK_PLAYER && ft.crime >= 0 && !ft.resolved);

		if (!keep && ft.seq < oldSeq)
		{
			oldSeq = ft.seq;
			oldest = f;
		}
	}

	if (slot < 0) slot = (oldest >= 0) ? oldest : 0;

	// 이 칸을 알던 사람의 기억을 비운다 — 같은 비트에 새 소문이 들어간다
	unsigned long long keepMask = ~(1ull << slot);

	for (int i = 0; i < m_Count; ++i)
	{
		m_A[i].knows &= keepMask;
		m_A[i].counted &= keepMask;
	}

	Fact& ft = m_Facts[slot];
	ft.used = true;
	ft.seq = ++m_FactSeq;
	ft.kind = kind;
	ft.village = village;
	ft.subject = subject;
	ft.crime = crime;
	ft.resolved = false;
	ft.infamy = infamy;
	ft.stamp = NowStamp();
	ft.known = 0;
	ft.wanted = 0;
	strcpy_s(ft.text, text);

	return slot;
}

// 이 사람이 소문을 알게 됐다. 마을 안에 있으면 그 마을에 닿은 것이 된다
void SimWorld::Learn(Agent& a, int f)
{
	if (f < 0 || f >= FACT_CAP || !m_Facts[f].used || !a.alive) return;

	unsigned long long bit = 1ull << f;
	if (a.knows & bit) return;

	a.knows |= bit;

	if (a.at >= 0 && !(m_Facts[f].known & (1u << a.at))) VillageLearns(a.at, f);

	// 순찰병·간수가 알게 되면 — 직접 봤든, 신고를 받았든, 소문으로 들었든 — 그 마을에 수배된다
	const Fact& ft = m_Facts[f];
	if (ft.kind == FK_PLAYER && ft.crime >= 0 && !ft.resolved && (a.role == ROLE_GUARD || a.role == ROLE_JAILER))
		MakeWanted(a.at >= 0 ? a.at : a.village, f);

	CountInfamy(a, f);
}

// 플레이어에 대한 소문은 그 마을 사람이 집에서 알게 될 때마다 악명을 조금씩 올린다.
// 마을 사람 모두가 알면 소문 한 건의 무게만큼. 다른 마을에서 건너온 소문은 덜 믿는다
void SimWorld::CountInfamy(Agent& a, int f)
{
	const Fact& ft = m_Facts[f];
	unsigned long long bit = 1ull << f;

	if (ft.infamy <= 0.f || a.at != a.village || (a.counted & bit)) return;

	a.counted |= bit;

	float w = (ft.village == a.village) ? 1.f : 0.6f;
	float& inf = m_InfamyV[a.village];
	inf = Clampf(inf + ft.infamy * w / (float)m_Pop[a.village], 0.f, 100.f);
}

static const char* VPrefix(int v, char* buf, int n)
{
	if (v <= 0)
		buf[0] = 0;
	else
		sprintf_s(buf, n, "[%s] ", World_Village(v).name);

	return buf;
}

void SimWorld::VillageLearns(int v, int f)
{
	Fact& ft = m_Facts[f];
	ft.known |= (unsigned char)(1u << v);

	// 주민끼리의 일은 조용히 퍼진다. 플레이어 일만 기록에 남긴다
	if (ft.kind != FK_PLAYER) return;

	char pre[48], buf[200];
	VPrefix(v, pre, 48);

	// 소문이 닿는 것만으로는 수배되지 않는다 — 순찰병이 알아야 한다 (MakeWanted)
	if (ft.crime >= 0 && !ft.resolved && v != ft.village)
	{
		sprintf_s(buf, "%s%s에서 온 소문 — %s", pre, World_Village(ft.village).name, ft.text);
		LogText(buf, v);
	}
	else if (v != ft.village && ft.infamy >= 8.f)
	{
		sprintf_s(buf, "%s소문이 닿았다 — %s", pre, ft.text);
		LogText(buf, v);
	}
}

// from 이 아는 것을 to 에게 — 하나하나 확률 p 로 건넨다
void SimWorld::Share(Agent& from, Agent& to, float p)
{
	unsigned long long news = from.knows & ~to.knows;
	if (!news) return;

	for (int f = 0; f < FACT_CAP; ++f)
	{
		if (!(news & (1ull << f))) continue;
		if (NowStamp() - m_Facts[f].stamp >= RUMOR_LIFE) continue;

		if (Rnd() < p) Learn(to, f);
	}
}

// 한 시간에 한 번 — 마을에 닿은 소문이 사람들 사이로 번진다. 여관 주인·행상인·빨래꾼·노파가 빠르다
void SimWorld::GossipTick()
{
	int now = NowStamp();

	for (int i = 0; i < m_Count; ++i)
	{
		Agent& a = m_A[i];
		if (!a.alive || a.at < 0 || a.goal == GOAL_JAILED) continue;

		float p = 0.2f;
		if (a.role == ROLE_INNKEEP || a.role == ROLE_PEDDLER || a.role == ROLE_WASHER || a.role == ROLE_CRONE) p = 0.5f;
		if (a.goal == GOAL_SOCIALIZE || (a.goal == GOAL_EAT && a.target == -2)) p += 0.2f;

		// 의심 많은 사람은 소문을 덜 믿는다
		p *= 1.f - a.trait[TR_SUSPICION] / 250.f;

		unsigned int vbit = 1u << a.at;

		for (int f = 0; f < FACT_CAP; ++f)
		{
			const Fact& ft = m_Facts[f];
			if (!ft.used || !(ft.known & vbit) || (a.knows & (1ull << f))) continue;
			if (now - ft.stamp >= RUMOR_LIFE) continue;

			if (Rnd() < p) Learn(a, f);
		}
	}
}

void SimWorld::WitnessFact(int f, float x, float y, float r, int skip0, int skip1)
{
	for (int j = 0; j < m_Count; ++j)
	{
		if (j == skip0 || j == skip1 || !Visible(j)) continue;
		if (Dist(m_A[j].x, m_A[j].y, x, y) > r) continue;

		Learn(m_A[j], f);
	}
}

// 대사에 쓸 가장 최근 소문 — 자기 이야기는 빼고
int SimWorld::LatestRumor(const Agent& a) const
{
	int best = -1, bestSeq = -1;
	int now = NowStamp();

	for (int f = 0; f < FACT_CAP; ++f)
	{
		const Fact& ft = m_Facts[f];
		if (!ft.used || !(a.knows & (1ull << f)) || ft.subject == a.id) continue;
		if (now - ft.stamp >= RUMOR_LIFE) continue;

		if (ft.seq > bestSeq)
		{
			bestSeq = ft.seq;
			best = f;
		}
	}

	return best;
}

/* ---------- 마을 분위기 ---------- */

void SimWorld::Mood(int v, VillageMood* m) const
{
	VillageMood z = {};
	*m = z;

	if (v < 0 || v >= VILLAGE_MAX) return;

	float needSum = 0.f, safety = 0.f;
	int present = 0;
	int now = NowStamp();

	for (int i = 0; i < m_Count; ++i)
	{
		const Agent& a = m_A[i];

		if (a.village == v)
		{
			if (!a.alive)
			{
				++m->dead;
				continue;
			}

			++m->pop;
			if (a.at != v) ++m->away;
		}

		if (!a.alive || a.at != v) continue;

		++present;
		if (a.village != v) ++m->visitors;
		if (a.state == ST_INSIDE) ++m->inside;
		if (a.crime >= 0 && a.goal != GOAL_JAILED) ++m->wanted;
		if (a.goal == GOAL_JAILED && a.state == ST_INSIDE) ++m->prisoners;

		// 행복 — 배고픔·피로·불안·돈·외로움의 가중 평균을 뒤집는다
		needSum += a.need[ND_HUNGER] * 0.25f + a.need[ND_FATIGUE] * 0.15f + a.need[ND_SAFETY] * 0.25f +
				   a.need[ND_MONEY] * 0.15f + a.need[ND_BELONGING] * 0.2f;
		safety += a.need[ND_SAFETY];
	}

	m->present = present;

	for (int f = 0; f < FACT_CAP; ++f)
	{
		const Fact& ft = m_Facts[f];
		if (!ft.used) continue;

		if (ft.known & (1u << v)) ++m->rumors;
		if (ft.village == v && now - ft.stamp < 1440) ++m->incidents;
	}

	float inv = present > 0 ? 1.f / present : 0.f;

	m->happiness = Clampf(100.f - needSum * inv - m->dead * 4.f, 0.f, 100.f);
	m->fear = Clampf(safety * inv + m->incidents * 4.f + m->dead * 6.f, 0.f, 100.f);
	m->order = Clampf(100.f - m->wanted * 12.f - m->incidents * 6.f - m->prisoners * 3.f, 0.f, 100.f);
	m->infamy = m_InfamyV[v];
	m->playerCrime = PlayerCrimeIn(v);

	if (m->fear > 50.f)
		m->label = "공포";
	else if (m->order < 55.f)
		m->label = "뒤숭숭";
	else if (m->happiness > 82.f && m->fear < 15.f)
		m->label = "활기";
	else if (m->happiness < 60.f)
		m->label = "침체";
	else
		m->label = "평온";
}

/* ---------- 이야기 진행 ---------- */

// 이야기의 일은 플레이어가 있는 마을에서 벌어진다 — 그 마을의 악명만 바로 움직인다
void SimWorld::StoryKarma(float karma, float infamy)
{
	m_Player.karma = Clampf(m_Player.karma + karma, -100.f, 100.f);
	m_InfamyV[m_PV] = Clampf(m_InfamyV[m_PV] + infamy, 0.f, 100.f);
	m_Player.infamy = m_InfamyV[m_PV];
}

/* ---------- 장부상인의 거래 ---------- */

int SimWorld::RipenPlayerPlots()
{
	int n = 0;
	for (int i = 0; i < m_PlotN; ++i)
	{
		Plot& p = m_Plots[i];
		if (p.owner != PLOT_PLAYER || p.crop < 0) continue;

		p.grow = 1.f;
		p.withered = false;
		p.dry = 0.f;
		++n;
	}

	return n;
}

// 그 마을 밭의 자라는 작물이 모두 시든다 — 흉작 소문
int SimWorld::BlightVillage(int v)
{
	int n = 0;
	for (int i = 0; i < m_PlotN; ++i)
	{
		Plot& p = m_Plots[i];
		if (p.village != v || p.owner == PLOT_PLAYER || p.crop < 0 || p.withered) continue;

		p.withered = true;
		++n;
	}

	if (n > 0)
	{
		char buf[128];
		sprintf_s(buf, "%s의 밭이 하룻밤 사이에 모두 시들었다", World_Village(v).name);
		int f = NewFact(FK_BEAST, v, -1, -1, 0.f, buf);
		VillageLearns(v, f);
		LogText(buf, v);
	}

	return n;
}

// 모든 마을에서 플레이어의 죄를 지운다
void SimWorld::LedgerAbsolve()
{
	for (int f = 0; f < FACT_CAP; ++f)
	{
		Fact& ft = m_Facts[f];
		if (ft.used && ft.kind == FK_PLAYER && ft.crime >= 0) ft.resolved = true;
	}

	m_SentenceExtra = 0.f;
	m_ArrestReq = -1;
}

// 죄 없는 주민 하나에게 도둑 누명 — 순찰병이 잡으러 간다. 그 사람 번호, 없으면 -1
int SimWorld::FrameInnocent(int village)
{
	int cand[MAX_AGENTS], n = 0;
	for (int i = 0; i < m_Count; ++i)
	{
		const Agent& a = m_A[i];
		if (!a.alive || a.crime >= 0 || a.authored >= 0 || a.role == ROLE_GUARD || a.role == ROLE_JAILER) continue;
		if (village >= 0 && a.village != village) continue;
		cand[n++] = i;
	}

	if (n == 0) return -1;

	Agent& a = m_A[cand[(int)(Rnd() * n) % n]];
	a.crime = CR_THEFT;

	char buf[128];
	sprintf_s(buf, "%s%s 남의 돈을 훔쳤다는 말이 돈다", a.name, SubjParticle(a.name));
	int f = NewFact(FK_THEFT, HereOf(a), a.id, CR_THEFT, 0.f, buf);
	VillageLearns(HereOf(a), f);
	Log(a, "영문도 모른 채 도둑으로 몰렸다");
	Say(a, "내가 뭘 했다고…?");
	return a.id;
}

// 주민들의 돈주머니에서 조금씩 — 가진 사람부터
int SimWorld::DrainWealth(int amount)
{
	int taken = 0;
	for (int pass = 0; pass < 6 && taken < amount; ++pass)
	{
		for (int i = 0; i < m_Count && taken < amount; ++i)
		{
			Agent& a = m_A[i];
			if (!a.alive || a.wealth <= 2) continue;

			int t = a.wealth / 4 + 1;
			if (t > amount - taken) t = amount - taken;
			a.wealth -= t;
			a.need[ND_MONEY] = Clampf(a.need[ND_MONEY] + 15.f, 0.f, 100.f);
			taken += t;
		}
	}

	if (taken > 0) LogText("마을 사람들의 돈주머니가 까닭 없이 가벼워졌다");
	return taken;
}

// 모두가 플레이어를 잊는다 — 악명도, 쌓은 정도
void SimWorld::LedgerForget()
{
	for (int v = 0; v < VILLAGE_MAX; ++v) m_InfamyV[v] = 0.f;
	for (int i = 0; i < m_Count; ++i) m_PlayerBond[i] = 0.f;

	m_Player.infamy = 0.f;
	LogText("사람들이 그 길손의 얼굴을 떠올리지 못한다");
}

void SimWorld::SetDeficit(int i, bool on)
{
	if (i < 0 || i >= m_Count) return;

	Agent& a = m_A[i];

	if (on && !a.deficit)
	{
		a.deficit = 1;
		a.vigor *= 0.5f;
	}
	else if (!on && a.deficit)
	{
		a.deficit = 0;
		a.vigor = Clampf(a.vigor * 2.f, 0.f, 100.f);
	}
}

bool SimWorld::DoorOf(int building, float* x, float* y) const
{
	if (building < 0 || building >= m_DoorN) return false;

	*x = m_DoorX[building];
	*y = m_DoorY[building];
	return true;
}

int SimWorld::StoryDeal(int* target)
{
	*target = -1;

	// 거래자 — 가장 궁한 어른. 촌장과 사제는 빼 둔다 (마을을 지탱하는 자리)
	int dealer = -1;
	float worst = 1e9f;

	for (int i = 0; i < m_Count; ++i)
	{
		const Agent& a = m_A[i];
		if (!a.alive || a.age != AGE_ADULT || a.role == ROLE_ELDER || a.role == ROLE_PRIEST || a.village != 0) continue;

		// 궁한 정도에 운을 섞는다 — 매번 같은 사람이 손을 대지 않도록
		float v = (float)a.wealth - a.need[ND_HUNGER] * 0.3f - a.trait[TR_GREED] * 0.2f + a.trait[TR_PIETY] * 0.3f +
				  Rnd() * 40.f;

		if (v < worst)
		{
			worst = v;
			dealer = i;
		}
	}

	if (dealer < 0) return -1;

	// 대가 — 거래자가 고르지 못한다. 가까운 사이일수록 걸리기 쉽다 (WORLD.md 6절)
	float w[MAX_AGENTS];
	float total = 0.f;

	for (int j = 0; j < m_Count; ++j)
	{
		w[j] = 0.f;
		if (j == dealer || !m_A[j].alive || m_A[j].village != 0) continue;

		float bond = m_Bond[dealer][j];
		w[j] = (bond > -60.f ? bond + 60.f : 0.f) * 0.05f + 1.f;
		total += w[j];
	}

	if (total <= 0.f) return -1;

	float r = Rnd() * total;
	int t = -1;

	for (int j = 0; j < m_Count; ++j)
	{
		if (w[j] <= 0.f) continue;

		t = j;
		r -= w[j];
		if (r <= 0.f) break;
	}

	if (t < 0) return -1;

	SetDeficit(t, true);

	// 둘 사이의 간선이 끊긴다
	m_Bond[dealer][t] = 0.f;
	m_Bond[t][dealer] = 0.f;

	LogText("밤사이 마을 어딘가에서 셈이 있었다");
	Log(m_A[t], "연장 쥐는 법을 잊었다");

	*target = t;
	return dealer;
}

/* ---------- 대사 ---------- */

int SimWorld::BuildLines(int i, bool full, char (*buf)[192], int max) const
{
	if (i < 0 || i >= m_Count || max <= 0) return 0;

	const Agent& a = m_A[i];
	int n = 0;

	if (a.state == ST_DOWNED)
	{
		sprintf_s(buf[n++], "…으으. (쓰러져 있다)");
		return n;
	}

	if (full && n < max) sprintf_s(buf[n++], "%s", ROLE_INTRO[a.role][a.seed % 2]);

	// 아이는 반말을 쓴다. 어른 말투(하오체)와 섞이지 않도록 줄마다 두 벌을 둔다.
	bool kid = (a.age == AGE_CHILD);

	// 가장 두드러진 성격 하나
	if (full && n < max)
	{
		int t = 0;
		float dev = -1.f;

		for (int k = 0; k < TRAIT_COUNT; ++k)
		{
			float v = fabsf(a.trait[k] - 50.f);

			if (v > dev)
			{
				dev = v;
				t = k;
			}
		}

		bool hi = (a.trait[t] >= 50.f);
		const char* line = kid ? (hi ? KID_TRAIT_HI[t] : KID_TRAIT_LO[t]) : (hi ? TRAIT_LINE_HI[t] : TRAIT_LINE_LO[t]);
		sprintf_s(buf[n++], "%s", line);
	}

	// 취미 — 길들인 짐승, 낚시, 사냥 중 하나
	if (full && n < max)
	{
		if (a.pet >= 0)
			sprintf_s(buf[n++], kid ? "이 %s 내가 키워! 착하지?" : "이 %s는 내가 길들였소. 꽤 쓸 만하지.", BeastName(a.pet));
		else if (a.fishLike > 0.5f)
			sprintf_s(buf[n++], "%s", kid ? "나 낚시 좋아해! 물고기 잡는 거 재밌어."
										  : (a.fishSkill > 0.7f ? "낚시라면 마을에서 나만 한 사람이 없소." : "낚시를 즐기오. 솜씨는… 묻지 마시오."));
		else if (a.huntLike > 0.5f)
			sprintf_s(buf[n++], "%s", a.huntSkill > 0.7f ? "짐승 길들이는 데는 자신 있소." : "언젠가 늑대 한 마리 길들여 보고 싶소.");
	}

	// 지금 하는 일
	if (n < max)
	{
		const char* place = "";

		switch (a.goal)
		{
		case GOAL_EAT:
			place = (a.target == -2) ? "여관" : "집";
			if (kid)
				sprintf_s(buf[n++], "배고파. %s에 밥 먹으러 가는 중이야.", place);
			else
				sprintf_s(buf[n++], "배가 고프오. %s 쪽으로 가던 참이오.", place);
			break;
		case GOAL_SLEEP:
			sprintf_s(buf[n++], "%s", kid ? "졸려… 집에 가서 잘 거야." : "졸려 죽겠소. 집에 가서 눈 좀 붙여야겠소.");
			break;
		case GOAL_WORK:
			if (kid)
			{
				sprintf_s(buf[n++], "%s", (a.role == ROLE_SHEPHERD) ? "양 보러 가야 해. 한 마리라도 없어지면 혼나."
																	: "놀러 가는 중이야! 같이 갈래?");
				break;
			}

			place = (a.role == ROLE_GUARD) ? "울타리 둘레" : World_Place(RoleOf(a.role).workPlace).name;
			if (RoleOf(a.role).workPlace == PL_HOME) place = "집 앞";
			sprintf_s(buf[n++], "지금은 %s에서 일할 시간이오.", place);
			break;
		case GOAL_SOCIALIZE:
			if (a.target >= 0)
			{
				if (kid)
					sprintf_s(buf[n++], "%s한테 가는 중이야. 할 얘기가 있어.", m_A[a.target].name);
				else
					sprintf_s(buf[n++], "%s 만나러 가는 길이오. 소식 좀 들으려고.", m_A[a.target].name);
			}
			else
				sprintf_s(buf[n++], "%s", kid ? "같이 놀 사람 찾고 있어. 아저씨는 바빠?" : "말동무를 찾고 있소. 당신은… 말이 통하려나.");
			break;
		case GOAL_TRADE_GOODS:
			sprintf_s(buf[n++], "%s", kid ? "심부름 가는 길이야. 동전 잃어버리면 안 돼." : "볼일이 있소. 돈 쓰는 볼일이지.");
			break;
		case GOAL_SEEK_HELP:
			sprintf_s(buf[n++], "%s", kid ? "다쳤어… 사제님한테 가야 돼." : "다쳤소… 교회에 가 봐야겠소.");
			break;
		case GOAL_FLEE:
			sprintf_s(buf[n++], "%s", kid ? "무서워! 저리 가!" : "지금 말 걸 때가 아니오! 짐승이오!");
			break;
		case GOAL_INVESTIGATE:
			sprintf_s(buf[n++], "%s", kid ? "저기 뭐가 있는지 보러 갈 거야. 엄마한테는 비밀!" : "저 너머에 뭐가 있나 보러 가오. 금방 올 거요. 아마.");
			break;
		case GOAL_REPORT:
			sprintf_s(buf[n++], "%s", kid ? "교회 가야 돼. 기도하래." : "교회에 할 말이 있소. 고해든 고발이든.");
			break;
		case GOAL_DEFEND:
			sprintf_s(buf[n++], "%s", kid ? "늑대 무서워…" : "비키시오! 짐승을 막아야 하오!");
			break;
		case GOAL_CONFRONT:
			sprintf_s(buf[n++], "%s", kid ? "나쁜 사람!" : "말로 할 단계는 지났소!");
			break;
		case GOAL_STEAL:
			sprintf_s(buf[n++], "%s", kid ? "아무것도 안 했어!" : "그냥 지나가는 길이오. 정말이오.");
			break;
		case GOAL_ARREST:
			sprintf_s(buf[n++], "규칙을 어긴 자를 잡으러 가오. 비키시오.");
			break;
		case GOAL_JAILED:
			sprintf_s(buf[n++], "%s", kid ? "잘못했어요…" : "억울하오. 나는 그냥…");
			break;
		case GOAL_FISH:
			if (a.carry || a.fishN > 0)
				sprintf_s(buf[n++], kid ? "물고기 %d마리 잡았어! 엄마 보여줄 거야!" : "%d마리 낚았소. 집에 가져가는 길이오.", a.fishN);
			else
				sprintf_s(buf[n++], "%s", kid ? "물고기 잡는 중이야. 쉿, 도망가!"
											  : (a.fishSkill > 0.7f ? "오늘도 대물을 노리오. 이 물은 내가 잘 알지." : "낚시 중이오. 잘 낚이진 않지만."));
			break;
		case GOAL_TELL:
			sprintf_s(buf[n++], "%s", kid ? "순찰병 아저씨 찾는 중이야. 이를 거야!" : "순찰병을 찾고 있소. 알릴 일이 있어서.");
			break;
		case GOAL_HUNT:
			sprintf_s(buf[n++], "%s", a.huntSkill > 0.7f ? "숲에 덫을 놓으러 가오. 짐승 길들이는 데는 자신 있소."
														: "짐승 한 마리 길들여 볼까 하오. 쉽진 않겠지만.");
			break;
		case GOAL_JOURNEY:
			if (a.at != a.village)
				sprintf_s(buf[n++], "%s에서 왔소. 볼일 보고 곧 돌아가오.", World_Village(a.village).name);
			else
				sprintf_s(buf[n++], "%s에 다녀오려던 참이오. 길이 멀지.", World_Village(a.jDest).name);
			break;
		default:
			sprintf_s(buf[n++], "%s", kid ? "그냥 노는 중이야. 심심해." : "잠깐 쉬는 중이오. 쉬는 것도 일이오.");
			break;
		}
	}

	// 들은 소문 하나 — 다른 마을 일이면 어디서 들었는지도
	if (n < max)
	{
		int f = LatestRumor(a);

		if (f >= 0)
		{
			const Fact& ft = m_Facts[f];

			if (kid)
			{
				// 아이 말투 — "~했다" 를 "~했대" 로
				char t[128];
				strcpy_s(t, ft.text);
				size_t len = strlen(t);

				if (len >= 3 && strcmp(t + len - 3, "다") == 0)
				{
					t[len - 3] = 0;
					strcat_s(t, "대");
				}

				sprintf_s(buf[n++], "있잖아, %s!", t);
			}
			else if (ft.village != HereOf(a))
				sprintf_s(buf[n++], "%s 쪽 소문인데, %s더군.", World_Village(ft.village).name, ft.text);
			else
				sprintf_s(buf[n++], "들었소? %s더군.", ft.text);
		}
	}

	// 쫓기는 사람
	if (n < max && a.crime >= 0 && a.goal != GOAL_JAILED)
		sprintf_s(buf[n++], "%s", kid ? "나 혼날 거야…" : "…순찰병이 나를 찾는다더군. 당신은 못 본 거요.");

	// 결손 — 설명하지 않는다. 결과만 말한다 (WORLD.md 8절)
	if (n < max && a.deficit)
		sprintf_s(buf[n++], "%s", kid ? "손이 이상해. 숟가락 쥐는 법을 까먹었어." : "손이… 연장을 기억하지 못하오. 어제까지 쓰던 건데.");

	// 급한 욕구가 있으면 한마디 더
	if (n < max && a.need[ND_HUNGER] > 80.f)
		sprintf_s(buf[n++], "%s", kid ? "…근데 배가 너무 고파." : "…그나저나 배가 너무 고프오.");
	else if (n < max && a.need[ND_FATIGUE] > 80.f)
		sprintf_s(buf[n++], "%s", kid ? "…하아암, 졸려." : "…하품이 멈추질 않소.");

	// 플레이어를 향한 태도 (REPUTATION.md 7절)
	if (n < max)
	{
		float att = Attitude(i);

		if (att >= 40.f)
			sprintf_s(buf[n++], "%s", kid ? "아저씨 좋아!" : "당신이라면 믿어 보겠소.");
		else if (att >= 20.f)
			sprintf_s(buf[n++], "%s", kid ? "아저씨 착한 사람 같아." : "나쁜 사람 같지는 않구려.");
		else if (att <= -40.f)
			sprintf_s(buf[n++], "%s", kid ? "…엄마가 아저씨랑 말하지 말랬어." : "…용건만 말하시오.");
		else if (att <= -20.f)
			sprintf_s(buf[n++], "%s", kid ? "아저씨 좀 무서워." : "당신을 보면 어쩐지 불편하오.");
	}

	return n;
}
