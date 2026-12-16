#pragma once

#include <vector>

#include "Actors.h"
#include "Char.h"
#include "Cook.h"
#include "Fish.h"
#include "Pet.h"
#include "Level.h"
#include "Mesh.h"
#include "Rpg.h"
#include "Monitor.h"
#include "Renderer.h"
#include "Scene.h"
#include "SimWorld.h"
#include "Story.h"
#include "Text.h"
#include "World.h"

class Renderer;

enum GameState
{
	GS_PLAY = 0,
	GS_DIALOG,
	GS_END
};

// 튜토리얼 마을과 첫 레벨은 지형 소스가 다르다. 접근은 전부 Map* 함수를 거친다.
enum GameMode
{
	MODE_TUTORIAL = 0,
	MODE_LEVEL1
};

struct Light
{
	float sx, sy, r, g, b, str;
};

struct Mote
{
	float x, y, vx, vy, a, s;
};

// 자동 발사되는 탄환
struct Bullet
{
	float x, y;
	float vx, vy;
	float life;
	int dmg;
	bool alive;
	bool atNpc;	// 주민을 겨눠 쏜 탄. 아니면 적대하지 않는 주민은 통과한다
};

struct Puff
{
	float x, y, t, life;
	int type;	// 0 먼지 1 물결
};

// 둥글게 그리는 지면 층 — 아래부터 길, 물가 모래, 물
enum GroundLayer
{
	GLY_PATH = 0,
	GLY_SHORE,
	GLY_WATER
};

// 3D 모델 자리 — Models/models.gpk 의 이름과 Game.cpp 의 MODEL_NAMES 순서가 같다
enum ModelSlot
{
	MD_OAK = 0,
	MD_BIRCH,
	MD_PINE,
	MD_DEAD,
	MD_ROCK1,
	MD_ROCK2,
	MD_ROCK3,
	MD_ROCKS,
	MD_STUMP,
	MD_LOG,
	MD_CRATE,
	MD_BARREL,
	MD_FENCE,
	MD_WELL,
	MD_LAMP,
	MD_RUIN,
	MD_GRASS1,
	MD_GRASS2,
	MD_FERN,
	MD_BUSH,
	MD_BERRY,
	MD_FLOWERS,
	MD_MUSH,
	MD_MUSH_GLOW,
	MD_REEDS,
	MD_HOME_A,
	MD_HOME_B,
	MD_HOME_C,
	MD_INN,
	MD_CHURCH,
	MD_SMITHY,
	MD_JAIL,
	MD_GUILD,
	MD_MILL,
	MD_ELDER,
	MD_BOTTLE,
	MD_CHEST,
	MD_COUNT
};

// 3D 사람 — 파츠 조합과 틴트 (Models/humanoid.gsk)
struct HumanLook
{
	int parts[16];
	int n;
	float tint[10][4];
	float scale, width;
};

// 애니메이션 상태 — 지금 클립과, 막 바뀌었으면 이전 클립을 잠깐 섞는다
struct AnimState
{
	int clip = -1, prev = -1;
	float t = 0.f, prevT = 0.f, blend = 0.f;
	float lastX = 0.f, lastY = 0.f, speed = 0.f;
	float attack = 0.f;	   // 남은 공격 동작 시간
	float attackRate = 1.f;	   // 공격 클립 재생 속도
	int force = -1;			   // 걷기·달리기 대신 이 클립을 튼다 (-1 없음)
	float forceRate = 1.f;
	float lastCd = 0.f;	   // 짐승 — 직전 공격 대기 시간 (늘어나면 방금 물었다)
	float yaw = 0.f;
	bool init = false;
};

// 플레이어 전용 클립 — 리소스에 있으면 쓰고, 없으면 공격(attack)·대기(idle)로 대신한다
enum PlayerClip
{
	PC_SPEAR = 0,	// spear_thrust
	PC_CAST,		// fish_cast
	PC_HOLD,		// fish_hold
	PC_REEL,		// fish_reel
	PC_LIFT,		// fish_lift
	PC_ROPE,		// throw_rope
	PC_HOE,			// farm_hoe — 괭이질 (밭 일구기·심기)
	PC_WATER,		// farm_water — 물 주기
	PC_HARVEST,		// farm_harvest — 몸을 숙여 거두기
	PC_PICK,		// pick_fruit — 팔을 뻗어 따기
	PC_EAT,			// eat
	PC_COOK,		// cook_stir — 쪼그려 앉아 냄비 젓기
	PC_SEAL,		// deal_seal — 장부상인과 셈을 맺는다
	PC_COUNT
};

enum HumanClip
{
	HC_IDLE = 0,
	HC_WALK,
	HC_RUN,
	HC_ATTACK,
	HC_COUNT
};

// 감옥에서 나온 방법
enum JailExit
{
	JAIL_SERVED = 0,
	JAIL_BRIBED,
	JAIL_ESCAPED
};

class Game
{
public:
	void Init(Renderer* renderer, int windowW, int windowH);
	void Shutdown();

	// Esc — 메인 루프가 보고 창을 닫는다
	bool WantsQuit() const { return m_Quit; }
	void Update(float dt);
	void Render();

	void OnKeyDown(unsigned char key);
	void OnKeyUp(unsigned char key);

	// 창 크기가 바뀌었다 — 화면 가운데 기준 좌표라 크기만 바꾸면 된다
	void OnResize(int w, int h);

	// 액터가 게임 데이터를 참조할 수 있도록 현재 인스턴스를 노출한다
	static Game* Current() { return s_Current; }

	/* 액터가 부르는 그리기 원시 함수 — 배치와 순서는 Scene 이 정한다 */
	void DrawTerrainPass();
	void DrawDecalPass();
	void DrawObjectAt(int tx, int ty);
	void DrawItemAt(int index);
	void DrawBulletAt(int index);
	void DrawNpc(int i);
	void DrawEnemy(int i);
	void DrawPlayer();
	void DrawMotes();

	/* 액터가 묻는 상태 */
	float FogAt(float wx, float wy);
	void MeshTintAt(float wx, float wy, float sx, float sy, float* mul, float* addR, float* addG,
					float* addB);
	void PlayerPos(float* x, float* y) const;
	void NpcPos(int i, float* x, float* y) const;
	bool NpcVisible(int i) const;
	void EnemyPos(int i, float* x, float* y) const;
	bool EnemyVisible(int i) const;
	bool ItemPos(int i, float* x, float* y) const;
	bool BulletPos(int i, float* x, float* y) const;
	int BulletMax() const { return BULLET_MAX; }

private:
	/* 지형 접근 — 모드에 따라 World 또는 Level 을 본다 */
	unsigned char MapG(int x, int y);
	unsigned char MapO(int x, int y);
	unsigned char MapV(int x, int y);
	bool MapBlocked(int x, int y);
	static bool LevelBlockedCb(void* ctx, int x, int y);
	static bool VillageBlockedCb(void* ctx, int x, int y);
	static bool PreyCb(void* ctx, float x, float y, float range, float* tx, float* ty, int* id);

	void EnterLevel1();

	/* 진행 */
	void TryInteract();
	void AdvanceDialog();
	void Toast(const char* msg);
	void TintFlash(float r, float g, float b);
	void SpawnPuff(float wx, float wy, int type);

	/* 전투와 성장 */
	void UpdateMovement(float dt);
	void UpdateBullets(float dt);
	void SpearUpdate(float dt);
	void SpearThrust(bool atNpc);
	void SpearHit();
	void HitBeast(int k, int dmg, float fx, float fy);
	void HitNpc(int k, int dmg);
	void SpawnBullet(float dx, float dy, bool atNpc = false);
	int FindHostileNpc(float range, float* dist) const;
	void AttackNpc();
	void PlayerDown();
	int FindTarget(float range) const;
	void Dash();
	bool MoveInput(float* x, float* y) const;
	void UpdateCombat(float dt);
	void UpdateItems(float dt);
	void DropLoot(float x, float y, int xpAmount);
	void AddItem(float x, float y, int kind, bool scatter);
	void AddText(float x, float y, const char* s, float r, float g, float b);
	void SpendPoint(int which);

	/* 그리기 */
	float FogT(float wx, float wy);
	void LightAt(float sx, float sy, float* lr, float* lg, float* lb);
	void Shade(float wx, float wy, float sx, float sy, float* r, float* g, float* b);
	void MeshTint(float wx, float wy, float sx, float sy, float* mul, float* addR, float* addG, float* addB);

	float ToneAt(int i, int j);
	void DrawGround(int tx, int ty, float sx, float sy, float lr, float lg, float lb);

	/* 지면 경계를 둥글게 — 길, 물가 모래, 물을 등고선으로 그린다 */
	void CacheGround();
	unsigned char GridG(int x, int y);
	bool NearWater(int tx, int ty);
	float LayerField(int layer, int hx, int hy);
	void GroundCorners(unsigned char g, int tx, int ty, float lr, float lg, float lb, float* c);
	unsigned char Underlay(int tx, int ty);
	void DrawGroundLayer(int layer, int tx, int ty, float sx, float sy, float lr, float lg, float lb);
	void DrawTerrainShader();
	void DrawGroundDetail(int tx, int ty, float sx, float sy);
	void DrawShadow(int tx, int ty, float sx, float sy);
	void DrawObject(int tx, int ty, float sx, float sy);
	bool DrawObject3D(int tx, int ty, unsigned char o, float sx, float sy);
	void BuildHumanLook(const Agent* a, const CharStyle& st, unsigned int seed, HumanLook* out);
	bool DrawHuman3D(const HumanLook& look, AnimState& an, float x, float y, float dirX, float dirY,
					 Renderer::SkinDraw* outD = 0);
	bool DrawBeast3D(int i);
	void PlaySkin(int set, const int* clips, float scale, AnimState& an, float x, float y, Renderer::SkinDraw* d);
	void DrawBuilding3D(int tx, int ty, float sx, float sy, float mul, float addR, float addG, float addB);
	bool HouseAnchor(int tx, int ty);
	void DrawItem(const Item& it);
	void DrawTexts();
	void DrawPuffs();
	void DrawHud();
	void DrawStatPanel();
	void DrawVitals();
	void DrawVillageInfo();
	void DrawInspector();
	void BuildNpcStyles();

	/* 챕터 (GameStory.cpp) */
	void StoryInit();
	void StartChapter(int ch);
	bool StoryTalk(int agent);
	bool StoryInteractPlace();
	void StoryDialogEnd();
	void StoryChoose(int pick);
	bool ChoiceOption(int id, int i, const char** text) const;
	void StoryUpdate(float dt);
	void StoryDebugSkip();
	void GiveClue(int c);
	int ClueCount(int from, int to) const;
	int AgentByAuthored(int authored) const;
	const char* StoryChapterName() const;
	void OpenStoryDialog(const char* who, int agent, const char* const* lines, int n, int choice);
	void EnterDungeon(int depth);
	void ReturnToVillage();
	void OnDungeonExit();
	void FinishEnding(int ending);
	void DrawStoryPanel();
	void DrawStoryMarkers();
	void DrawStoryOverlay();
	void DrawEnding();

	/* 마을 규칙과 감옥 (GameLaw.cpp) */
	int SimMinutes() const;
	void OpenArrestDialog(int guard);
	bool ArrestOption(int i, const char** text) const;
	void ArrestChoose(int pick, int guard);
	void GoToJail();
	void LeaveJail(int how);
	void JailChoose(int pick);
	void LawUpdate();
	bool LawTalk(int agent);
	bool LawInteractPlace();
	void DrawLawMarkers();
	void DrawLawHud();

	/* 낚시 (GameFish.cpp) */
	bool FishWater(float x, float y);
	bool FishDeepWater(float x, float y);
	int FishHabitatAt(float x, float y);
	int FishTimeBit() const;
	int FishRoll(int habitat);
	bool FishSpawnShadow(float cx, float cy, float rMin, float rMax);
	void FishShadows(float dt);
	void FishAttract();
	void FishCast();
	void FishCancel(const char* why);
	void FishKey();
	void FishHook();
	void FishLand();
	void FishUpdate(float dt);
	void FishRemove(int i);
	int FishNearAgent(float range, const int* roles, int nRoles) const;
	void FishPanelKey(unsigned char key);
	void FishLoadModels();
	bool DrawFish3D(int kind, float x, float y, float z, float yaw, int clip, float t, float cm, float alpha);
	void FishRodTip(float sx, float sy, float* hx, float* hy, float* tx, float* ty);
	void FishHangPos(float* x, float* y, float* z);
	float FishCastK() const;
	bool FishGive(int kind);
	void NpcHoldRod(HumanLook& look) const;
	void DrawNpcFishing(const Renderer::SkinDraw& d, float bx, float by);
	void DrawNpcCarry(int i);
	void DrawNpcPet(int i);
	void DrawFishWater();
	void DrawFishRod(float sx, float sy);
	void DrawFishHud();
	void DrawFishPanel();

	/* 펫·사육장·짐승지기 (GamePet.cpp) */
	void PetInit();
	void PetRestock();
	int PetAdd(int kind, int level, int home, float x, float y);
	void PetSendHome(int i, int v);
	void PetRemove(int i);
	int NearestRanch(float x, float y) const;
	int CaptureCandidate() const;
	void ThrowRope();
	void ResolveRope();
	void PetUpdate(float dt);
	void PetFollow(int i, float dt);
	int KeeperNear(float range) const;
	bool KeeperTalk();
	int KeeperRows() const;
	void KeeperKey(unsigned char key);
	bool DrawCreature3D(int kind, float x, float y, float vx, float vy, AnimState& an, float hurt, int extraPart = -1);
	void DrawPets();
	void DrawPetHud();
	void DrawKeeperPanel();

	/* 펫의 일과 사육장 거름 (GamePetWork.cpp) */
	void PetWorkInit();
	bool PetWork(int i, float dt);
	void PetMoveTo(Pet& p, float gx, float gy, float speed, float dt);
	void RanchTick();
	int PetPoseClip(const Pet& p) const;
	bool DeerActive() const;
	int FishBagCap() const;
	const char* PetSkill(int kind) const;
	bool ManurePos(int v, float* x, float* y) const;
	bool TakeManure();
	void DrawManure();

	/* 농사·허기·비 (GameFarm.cpp) */
	void FarmInitPlayer();
	void FarmLoadModels();
	void FarmUpdate(float dt);
	void HungerTick(float minutes);
	void FarmKey();
	void EatKey();
	bool EatFood(int kind);
	void FarmPanelKey(unsigned char key);
	bool FarmShopTalk(int agent);
	void ShopKey(unsigned char key);
	void FarmAnim(int clip, int tool, float len);
	void FarmPop(float x, float y, int food);
	bool NearWaterSource() const;
	bool Tillable(int x, int y, const char** why);
	int FoodTotal() const;
	bool DrawFruitTree(int tx, int ty, float x, float y, float yaw, float scale, float mul, float addR, float addG,
					   float addB, float swX, float swY);
	void DrawCrop(const Plot& p, float mul, float addR, float addG, float addB);
	void DrawFarm();
	void DrawRain();
	void DrawHunger();

	// 길잡이 — 지금 할 일과 화살표, 장소 카드, F1 조작법 (GameGuide.cpp)
	void GuideUpdate(float dt);
	void GuideSet(const char* title, const char* how, bool target, float tx, float ty);
	bool GuideHasFood() const;
	bool GuideFruitTree(float* tx, float* ty);
	int GuideNearestRole(int role);
	int GuideStoryNpc(bool elder);
	bool GuidePanelOpen() const;
	void DrawGuide();
	void DrawGuideArrow();
	void DrawPlaceCard();
	void DrawKeyHelp();
	void DrawFarmPanel();
	void DrawShopPanel();
	int NpcFarmClip(int act) const;
	void NpcHoldPart(HumanLook& look, int part) const;

	/* 현상금 — 게시판, 수배자 묶기·넘기기, 현상금 사냥꾼 (GameBounty.cpp) */
	void BountyInit();
	void BountyUpdate(float dt);
	bool BoardPos(int v, float* x, float* y) const;
	int BoardNear(float range) const;
	bool BindWanted();
	bool DeliverToGuard();
	int BindCandidate() const;
	void HunterSpawn();
	void HunterUpdate(float dt);
	void HunterHit(int dmg);
	bool HunterInReach(float fx, float fy) const;
	void BoardKey(unsigned char key);
	void DrawBounty();
	void DrawBoardPanel();
	/* 폭풍·안개·웅덩이 (GameWeather.cpp) */
	void WeatherInit();
	void WeatherUpdate(float dt);
	void Lightning();
	void DrawPuddles();
	void DrawSky();
	const char* WeatherName() const;
	/* 요리와 버프 (GameCook.cpp) */
	void CookInit();
	void CookUpdate(float dt);
	bool CookNear() const;
	int FishCount() const;
	bool CanCook(int d) const;
	void CookDish(int d);
	bool EatDish(int d);
	void CookKey();
	void CookPanelKey(unsigned char key);
	int AtkNow() const;
	float SpeedBuffK() const;
	void DrawCook();
	void DrawCookPanel();
	/* 계절과 축제 (GameSeason.cpp) */
	void SeasonInit();
	void SeasonFilter(float dt, float* r, float* g, float* b);
	int SeasonLook(int kind, float* mul, float* addR, float* addG, float* addB) const;
	void DrawSeasonGround();
	bool FestPodium(int v, float* x, float* y) const;
	int FestNear(float range) const;
	int FestFishRecord(int v) const;
	void SeasonUpdate();
	void FestKey(unsigned char key);
	void DrawFestival();
	void DrawFestPanel();
	float FishSeasonK(int kind) const;
	/* 등가의 장부 — 밤의 장부상인 (GameLedger.cpp) */
	void LedgerInit();
	int LedgerNight() const;
	bool MerchantPos(float* x, float* y) const;
	bool MerchantNear(float range) const;
	int DealOffer(int slot) const;
	void LedgerUpdate();
	void DealKey(unsigned char key);
	void DrawMerchant();
	void DrawDealPanel();
	float FishLuckK(float weight) const;

	/* 모니터 메시지 (GameMonitor.cpp) */
	void WriteMonitorHello(JsonWriter& w);
	void WriteMonitorSnapshot(JsonWriter& w);
	static void MonitorHelloCb(void* ctx, JsonWriter& w);
	static void MonitorSnapshotCb(void* ctx, JsonWriter& w);
	void LogDrawCalls();

	void ToScreen(float wx, float wy, float* sx, float* sy);

	void BuildScene();
	void SyncChunkProps();
	void SpawnLevelProps();
	void AddPropActor(Actor* parent, int tx, int ty, unsigned char obj, float ox, float oy);
	Actor* NewPropGroup(float cx, float cy);
	void ComputeVisibleRange();

	static Game* s_Current;

	Renderer* m_R = 0;
	Scene m_Scene;
	Actor* m_PropRoot = 0;
	std::vector<long long> m_ChunkKeys;
	std::vector<Actor*> m_ChunkActors;
	int m_MinX = 0, m_MaxX = 0, m_MinY = 0, m_MaxY = 0;

	World m_World;
	SimWorld m_Sim;
	Monitor m_Monitor;	 // 로컬 HTML 모니터로 상태를 내보낸다 (docs/MONITOR.md)
	Level m_Level;
	Beasts m_Beasts;
	MeshLibrary m_Meshes;

	// 3D 모델 — 파일이 없으면 m_Use3D 가 false 이고 예전 도형으로 그린다
	bool m_Use3D = false;
	int m_Model[MD_COUNT];
	int m_DecoModel[32];
	TextRenderer m_F;
	TextRenderer m_FB;

	int m_W = 0, m_H = 0;
	GameMode m_Mode = MODE_TUTORIAL;

	float m_PX = (float)World::START_X;
	float m_PY = (float)World::START_Y;
	float m_FaceX = 0.f, m_FaceY = 1.f;
	float m_CamWX = 0.f, m_CamWY = 0.f;
	float m_CamSX = 0.f, m_CamSY = 0.f;
	float m_Time = 0.f, m_Elapsed = 0.f, m_Walk = 0.f;
	bool m_Moving = false;
	float m_StepTimer = 0.f;

	CharStyle m_PlayerStyle;
	CharStyle m_NpcStyle[SimWorld::MAX_AGENTS];

	int m_HumanSet = -1;
	int m_HClip[HC_COUNT];
	int m_PClip[PC_COUNT] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
	HumanLook m_PlayerLook;
	HumanLook m_NpcLook[SimWorld::MAX_AGENTS];
	AnimState m_PlayerAnim;
	AnimState m_NpcAnim[SimWorld::MAX_AGENTS];
	float m_FrameDt = 0.016f;
	float m_Zoom = 1.5f;	// 화면 확대. [ ] 로 1.0~2.5

	// 짐승 — 종류마다 (스킨 세트, 종). 레벨의 사슴은 속 빈 사슴으로 그린다
	int m_BeastSet[BK_COUNT];
	int m_BeastSpecies[BK_COUNT];
	int m_HollowSpecies = -1;
	int m_BClip[3][HC_COUNT];	 // 세트별 (개과·사슴과·고양이과)
	int m_FamilySet[3];
	AnimState m_BeastAnim[Beasts::MAX_BEASTS];

	bool m_Keys[256] = { false };
	bool m_Quit = false;

	GameState m_State = GS_PLAY;
	bool m_LedgerOpen = false;
	bool m_StatOpen = false;

	const char* const* m_Lines = 0;
	char m_LineBuf[10][192];		// 상황에 따라 만든 대사
	const char* m_LinePtr[10];
	bool m_Inspect = false;

	/* 챕터 */
	StoryState m_Story;
	bool m_StoryDialog = false;		// 지금 대화가 이야기 대화인가
	int m_ChoiceId = CHOICE_NONE;	// 마지막 줄에서 열 선택지
	int m_PendingClue = -1;			// 대화가 끝나면 줄 단서
	int m_AfterChapter = -1;		// 대화가 끝나면 시작할 챕터
	char m_DialogWho[48] = { 0 };

	/* 감옥 */
	bool m_Jailed = false;
	bool m_JailServe = false;	// 형기를 채우는 중 — 배속 ×20
	float m_JailT = 0.f;		// 남은 형기 (게임 분)
	int m_JailClock = 0;
	float m_EntranceX = 31.f, m_EntranceY = 10.f;	 // 유적 입구 (동쪽 성문 밖)			// N — 가까운 주민의 성향·욕구를 본다
	int m_LineCount = 0, m_LineIdx = 0, m_TalkingTo = -1;

	/* 튜토리얼 퀘스트 */
	bool m_Recorded[3] = { false, false, false };
	int m_RecordCount = 0;
	int m_Fragments = 0;
	bool m_FoundFragment[FIELD_RECORD_COUNT] = { false };
	bool m_Reported = false;

	char m_GuideTitle[96] = { 0 };			// 지금 할 일 — 비어 있으면 숨긴다
	char m_GuideHow[192] = { 0 };			// 하는 법 한 줄
	bool m_GuideHasTarget = false;			// 화살표로 가리킬 곳이 있는가
	float m_GuideTX = 0.f, m_GuideTY = 0.f;
	float m_GuideT = 0.f;					// 다시 고를 때까지
	float m_GuideWalked = 0.f;				// 처음 안내 — 걸은 거리
	float m_GuideLastX = 0.f, m_GuideLastY = 0.f;
	char m_StoryNext[192] = { 0 };			// 이야기 창의 첫 미완료 항목
	float m_StoryPanelBottom = 0.f;			// 이야기 창 아래 끝 — 길잡이가 그 밑에 붙는다
	bool m_ShowKeys = false;				// F1 조작법
	bool m_ShowDebug = false;				// F3 개발 정보 (FPS·인구·분위기·모니터)
	float m_EndTimer = 0.f;

	/* 첫 레벨 */
	Stats m_Stats;
	std::vector<Item> m_Items;
	FloatText m_Texts[48];
	static const int BULLET_MAX = 64;
	Bullet m_Bullets[BULLET_MAX];

	float m_VX = 0.f, m_VY = 0.f;   // 가속·마찰이 붙은 이동 속도
	float m_AimX = 0.f, m_AimY = 1.f;
	int m_AimTarget = -1;
	int m_AimNpc = -1;			// 자동 조준 중인 적대 주민
	float m_FireCd = 0.f;
	float m_DashT = 0.f;
	float m_DashCd = 0.f;
	float m_DashX = 0.f, m_DashY = 1.f;   // 회피를 시작할 때 고정한 방향
	float m_Muzzle = 0.f;           // 총구 섬광 잔여 시간

	/* 창 — J 를 누르고 있는 동안 찌른다 */
	float m_ThrustT = 0.f;			// 남은 찌르기 시간
	float m_ThrustLen = 0.f;
	float m_ThrustHitAt = 0.f;		// m_ThrustT 가 이 값 아래로 내려가는 순간 명중
	bool m_ThrustHit = false;
	bool m_ThrustAtNpc = false;		// F 로 일부러 찌른 것
	float m_ThrustX = 0.f, m_ThrustY = 1.f;
	HumanLook m_PlayerLookBare;		// 창을 내려놓은 모습
	HumanLook m_PlayerLookFish;		// 낚싯대를 든 모습 (weapon_fishing_rod 가 있으면)
	bool m_HasRod = false;
	int m_RodBone = -1;				// socket_weapon_R
	bool m_RodTipOK = false;		// 이번 프레임 낚싯대 끝 (월드, 높이 포함)
	float m_RodTipX = 0.f, m_RodTipY = 0.f, m_RodTipZ = 0.f;

	float m_AtkCd = 0.f;
	float m_AtkAnim = 0.f;
	float m_HurtFlash = 0.f;
	float m_RegenT = 0.f;
	float m_NoCombat = 0.f;
	bool m_Cleared = false;
	float m_ClearTimer = 0.f;

	char m_Toast[256] = { 0 };

	// 장이 넘어갈 때 화면을 잠깐 물들인다 (TINT_LEN 초에 걸쳐 원래 색으로)
	static constexpr float TINT_LEN = 3.f;
	float m_TintT = 0.f;
	float m_TintR = 1.f, m_TintG = 1.f, m_TintB = 1.f;
	float m_ToastTimer = 0.f;

	static const int TC = 136;
	float m_ToneCache[TC * TC];
	int m_ToneStamp[TC * TC];
	int m_Frame = 0;
	int m_TCX0 = 0, m_TCY0 = 0;

	std::vector<unsigned char> m_GridG;	  // 화면 범위 지면 종류 (프레임마다)
	std::vector<float> m_CornerL;		  // 타일 꼭짓점의 빛 rgb·안개 (지면 셰이더용)
	std::vector<unsigned char> m_CornerOk;	// 그 꼭짓점 빛을 이번 프레임에 셈했는가
	int m_GX0 = 0, m_GY0 = 0, m_GW = 0, m_GH = 0;
	float m_CullX = 0.f, m_CullY = 0.f;
	bool m_LogDraw = true;   // P 키로 콘솔 출력을 끈다
	bool m_DumpNext = false;   // I 키. 렌더가 끝난 뒤에 찍어야 렌더 카운터가 채워져 있다

	float m_Fps = 0.f, m_FpsAcc = 0.f;
	int m_FpsFrames = 0;

	/* 낚시 */
	int m_FishState = FS_NONE;
	float m_FishT = 0.f;					// 지금 상태에서 흐른 시간
	float m_BobX = 0.f, m_BobY = 0.f;		// 찌
	float m_CastFromX = 0.f, m_CastFromY = 0.f, m_CastToX = 0.f, m_CastToY = 0.f;
	int m_FishOn = -1;						// 찌로 다가오는 그림자
	int m_NibbleLeft = -1;					// 남은 툭툭. -1 이면 아직 찌에 닿지 않았다
	float m_NextNibble = 0.f, m_NibbleT = 0.f, m_LureT = 0.f, m_BiteWin = 0.f;
	int m_HookKind = 0;
	float m_HookCm = 0.f;
	float m_ReelP = 0.f, m_ReelTen = 0.f;	// 릴 — 거리, 줄 긴장
	float m_ThrashT = 0.f, m_ThrashCd = 0.f;
	float m_ReelFromX = 0.f, m_ReelFromY = 0.f;
	int m_FishHp = 0;						// 맞았는지 보려고
	FishCatch m_Landed = { 0, 0.f };
	bool m_LandedNew = false, m_LandedBest = false;
	FishShadow m_FishSh[FISH_SHADOW_MAX] = {};
	int m_FishSet[FISH_STYLE_COUNT] = { -1, -1, -1 };	// 3D 물고기 스킨 세트. 없으면 예전 그림
	int m_FishSpecies[FISH_KIND_COUNT] = {};
	int m_FishClip[FISH_STYLE_COUNT][FC_COUNT] = {};
	int m_FishShadowModel[5] = { -1, -1, -1, -1, -1 };
	int m_WeaponPart[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };	// 손에 드는 파츠 — 낚싯대로 바꿀 때 뺀다
	int m_RodPart = -1;

	// 주민이 길들인 짐승 — 주인 곁을 따라온다 (그리기 전용)
	float m_NpcPetX[SimWorld::MAX_AGENTS] = {}, m_NpcPetY[SimWorld::MAX_AGENTS] = {};
	bool m_NpcPetOn[SimWorld::MAX_AGENTS] = {};
	AnimState m_NpcPetAnim[SimWorld::MAX_AGENTS];
	float m_FishJumpT = 0.f;	// 릴 감는 중 물 위로 튀어 오른 남은 시간
	float m_FishSpawnT = 0.f;
	FishCatch m_Bag[FISH_BAG_MAX] = {};
	int m_BagN = 0;
	FishRecord m_Dex[FISH_KIND_COUNT] = {};
	bool m_FishOpen = false;				// L — 낚시 수첩
	bool m_CanFish = false;					// 던질 물이 가까이 있다
	float m_CanFishT = 0.f;

	/* 펫 */
	Pet m_Pets[PET_MAX] = {};
	AnimState m_PetAnim[PET_MAX];
	int m_PetN = 0;
	int m_ActivePet = -1;					// 데리고 다니는 펫. -1 없음
	int m_PetSerial[BK_COUNT] = {};			// 이름 뒤 번호
	PetStock m_Stock[VILLAGE_MAX][PET_STOCK] = {};
	int m_StockDay = -1;
	HumanLook m_KeeperLook[VILLAGE_MAX];
	AnimState m_KeeperAnim[VILLAGE_MAX];
	int m_KeeperOpen = -1;					// 열린 짐승지기 창의 마을. -1 닫힘
	int m_KeeperSel = 0;
	float m_RopeT = 0.f, m_RopeCd = 0.f;	// 밧줄 — 날아가는 남은 시간, 놓친 뒤 대기
	int m_RopeTarget = -1;
	int m_CaptureHint = -1;					// 붙잡을 수 있는 짐승 (머리 위 안내)
	int m_PetClip[3][4];					// 과별 (개과·사슴과·고양이과) — dig, sniff, fetch_carry, pounce
	int m_PackPart = -1;					// 사슴 짐 안장
	int m_ManureModel = -1;
	int m_Manure = 0;						// 가진 거름
	int m_RanchManure[VILLAGE_MAX] = {};	// 사육장마다 쌓인 거름
	int m_ManureHour = -1;

	/* 농사 */
	int m_Seeds[CROP_COUNT] = {};
	int m_Food[FOOD_COUNT] = {};
	int m_SeedSel = 0;
	int m_Can = 0;							// 물뿌리개에 남은 물 (번)
	static const int CAN_MAX = 10;
	float m_Hunger = 80.f;					// 100 배부름 · 0 굶주림
	float m_StarveMin = 0.f;				// 굶은 채로 지난 게임 분
	float m_StarveDmg = 0.f;
	int m_HungerWarn = 0;					// 알린 단계 — 1 배고픔, 2 굶주림
	int m_LastMinute = -1;					// 허기 — 지난 프레임의 게임 시각
	bool m_FarmOpen = false;				// B — 농사 수첩
	int m_ShopAgent = -1;					// 열린 농부 가게. -1 닫힘
	int m_ShopSel = 0;
	float m_FarmT = 0.f;					// 남은 농사 동작 시간
	int m_FarmClip = -1, m_FarmFallback = -1;
	int m_FarmTool = 0;						// 0 없음 1 괭이 2 물뿌리개
	int m_HoePart = -1, m_CanPart = -1;		// 손에 드는 파츠
	HumanLook m_PlayerLookHoe, m_PlayerLookCan;
	char m_FarmHint[64] = { 0 };			// 플레이어 머리 위 안내 — G 로 할 수 있는 일
	bool m_WasRaining = false;
	float m_RainK = 0.f;					// 빗줄기 세기 (그리기). 비가 오고 그칠 때 서서히
	int m_CropModel[CROP_COUNT][3];			// crop_<key>_1 · _2 · 시든 것은 따로
	int m_SproutModel = -1, m_WitherModel = -1;
	int m_ItemModel[FOOD_COUNT];
	int m_TreeModel[FRUIT_COUNT], m_FruitModel[FRUIT_COUNT];
	int m_AppleModel = -1, m_LoafModel = -1, m_HayModel = -1, m_SackModel = -1;

	struct FarmPopFx
	{
		float x, y, t;
		int food;
	};
	FarmPopFx m_Pops[8] = {};

	struct RainDrop
	{
		float x, y, len, endY;
	};
	RainDrop m_Drops[320];
	struct Splash
	{
		float x, y, t;
	};
	Splash m_Splash[48] = {};
	int m_SplashHead = 0;

	/* 현상금 */
	int m_BoardOpen = -1;					// 열린 현상금 게시판의 마을. -1 닫힘
	int m_BoardModel = -1, m_PosterModel = -1;
	int m_CrossbowPart = -1, m_HunterHatPart = -1;
	int m_HClipAim = -1, m_HClipFire = -1, m_HClipBound = -1, m_HClipDrag = -1;

	struct Hunter
	{
		bool on;
		float x, y, dirX, dirY;
		int hp, maxHp, level;
		float aimT, shootCd, hurt, lost;	// 겨눈 시간, 다음 발사까지, 맞은 번쩍임, 놓친 시간
		int village;						// 현상금을 건 마을 — 붙잡히면 여기 감옥으로
	};
	Hunter m_Hunter = {};
	int m_HunterN = 0;						// 지금까지 나타난 사냥꾼 수 — 갈수록 세다
	float m_HunterCd = 90.f;				// 다음 사냥꾼까지 (실제 초)
	HumanLook m_HunterLook;
	AnimState m_HunterAnim;

	struct Bolt
	{
		bool on;
		float x, y, vx, vy, life;
		int dmg;
	};
	Bolt m_Bolts[8] = {};
	/* 폭풍·안개 */
	float m_FogK = 0.f;						// 안개 짙기 (그리기·FogT). 서서히 바뀐다
	bool m_FogNight = false;				// 안개 낀 밤 — 짐승이 마을 가까이 온다
	bool m_WasStorm = false, m_WasFog = false;
	float m_BoltT = 8.f;					// 다음 벼락까지 (실제 초)
	float m_FlashT = 0.f;					// 번쩍임 남은 시간
	float m_StrikeX = 0.f, m_StrikeY = 0.f, m_StrikeT = 0.f;	// 벼락 친 자리, 남은 시간
	float m_StrikeOff[8] = {};				// 벼락 줄기의 꺾임
	int m_FlatModel = -1, m_PuddleModel = -1;

	struct Puddle
	{
		float x, y, r, life;
	};
	Puddle m_Puddles[16] = {};
	float m_PuddleT = 0.f;
	/* 요리 */
	int m_Dish[DISH_COUNT] = {};
	int m_DishModel[DISH_COUNT];
	int m_FireModel = -1, m_LogModel = -1;
	float m_FireX = 0.f, m_FireY = 0.f, m_FireT = 0.f;	// 내가 피운 모닥불 — 남은 시간 (실제 초)
	bool m_CookOpen = false;
	int m_CookSel = 0;
	float m_BuffT[BUFF_COUNT] = {};						// 버프마다 남은 시간 (실제 초)
	/* 계절과 축제 */
	int m_SeasonTree[5][SEASON_COUNT];		// [참나무·자작나무·소나무·사과나무·배나무][계절] 모델. 없으면 -1
	int m_SnowModel = -1, m_GrassAutumn = -1, m_FrozenModel = -1;
	int m_StallModel = -1, m_GarlandModel = -1, m_PodiumModel = -1, m_BonfireModel = -1, m_LanternModel = -1,
		m_BannerModel = -1;
	float m_SeasonR = 1.f, m_SeasonG = 1.f, m_SeasonB = 1.f;	// 화면 계절 색 — 서서히 바뀐다
	int m_FestOpen = -1;					// 열린 축제 출품대의 마을. -1 닫힘
	int m_FestFishDay = -1, m_FestCropDay = -1, m_FestToastDay = -1;	// 이미 낸 날, 알린 날
	int m_Ribbons = 0;						// 축제 리본
	/* 장부상인 */
	int m_StallLedger = -1, m_BookModel = -1;
	int m_MClipWrite = -1, m_MClipOffer = -1;
	HumanLook m_MerchantLook;
	AnimState m_MerchantAnim;
	bool m_DealOpen = false;
	int m_DealSel = 0;
	int m_DealNight = -1;					// 지금 밤 번호 — 바뀌면 거래가 새로 열린다
	int m_DealDone = 0;						// 이 밤에 맺은 거래 (비트)
	char m_DealLog[8][200];					// 장부에 남은 셈
	int m_DealLogN = 0;
	int m_LuckUntil = -1;					// 물고기 운이 끝나는 시각 (게임 분)
	int m_MerchantToast = -1;

	Light m_Lights[64];
	int m_LightCount = 0;
	Mote m_Motes[190];
	Puff m_Puffs[32];
};
