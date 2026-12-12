#include "stdafx.h"
#include "Game.h"
#include "Renderer.h"
#include "Iso.h"
#include "Mesh.h"
#include "Profiler.h"
#include "Rpg.h"
#include "SceneActors.h"

#include <windows.h>


#include <cmath>
#include <cstdio>
#include <cstdlib>

Game* Game::s_Current = 0;

static const char* RECORD_KR[3] = {
	"[장부 0001] 어부 — 호수를 볼 수 없다. 눈은 멀쩡하다.",
	"[장부 0002] 나무꾼 — 손이 도구를 기억하지 못한다.",
	"[장부 0003] 우물가 아이 — 그림자를 잃었다.",
};

static const char* RECORD_SHORT[3] = {
	"0001  어부 — 호수를 볼 수 없다",
	"0002  나무꾼 — 손이 도구를 기억하지 못한다",
	"0003  아이 — 그림자를 잃었다",
};

// 안개 색 (황혼)
static const float FOG_R = 0.062f, FOG_G = 0.086f, FOG_B = 0.112f;

static float Lerp(float a, float b, float t)
{
	return a + (b - a) * t;
}

static float Clamp01(float v)
{
	return v < 0.f ? 0.f : (v > 1.f ? 1.f : v);
}

static float Frand()
{
	return (rand() % 10000) / 10000.f;
}

static unsigned int Hsh(int x, int y, int s)
{
	unsigned int h = (unsigned int)(x * 374761393 + y * 668265263 + s * 144269);
	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

void Game::ToScreen(float wx, float wy, float* sx, float* sy)
{
	Iso::WorldToScreen(wx, wy, 0.f, sx, sy);
	*sx -= m_CamSX;
	*sy -= m_CamSY;
}

void Game::Init(Renderer* renderer, int windowW, int windowH)
{
	s_Current = this;
	m_R = renderer;
	m_W = windowW;
	m_H = windowH;
	m_World.Init();
	m_World.EnsureAround(m_PX, m_PY, 3);
	m_Sim.Init(m_World, 20260928u);
	m_Beasts.Init(m_World, m_PX, m_PY);

	m_Meshes.LoadOrBuild("Cache/models.bin");

	// 3D 모델 — Resource 의 glb 를 export_engine.py 로 굳힌 묶음. 없으면 예전 도형으로 그린다
	{
		static const char* const MODEL_NAMES[MD_COUNT] = {
			"tree_oak",		"tree_birch",  "tree_pine",	   "tree_dead",	  "rock_01",	"rock_02",	   "rock_03",
			"rock_cluster", "stump_01",	   "log_01",	   "crate",		  "barrel",		"fence_wood",  "well",
			"lamp_post",	"ruin",		   "grass_01",	   "grass_02",	  "fern",		"bush_01",	   "bush_berry",
			"flowers_01",	"mushrooms_01", "mushrooms_02", "reeds",	  "house_home_a", "house_home_b", "house_home_c",
			"house_inn",	"house_church", "house_smithy", "house_jail", "house_guild", "house_mill",	"house_elder",
			"bottle",		"chest_01",
		};

		m_Use3D = m_R->LoadModels("Models/models.gpk");

		for (int i = 0; i < MD_COUNT; ++i)
		{
			m_Model[i] = m_R->FindModel(MODEL_NAMES[i]);
			if (m_Model[i] < 0 && m_Use3D) printf("모델 없음: %s\n", MODEL_NAMES[i]);
		}

		for (int d = 0; d < 32; ++d) m_DecoModel[d] = (d < World_DecoCount()) ? m_R->FindModel(World_DecoName(d)) : -1;

		// 사람 — 파츠를 골라 입히는 스킨 모델. 없으면 예전 그림
		static const char* const CLIPS[HC_COUNT] = { "idle", "walk", "run", "attack" };
		m_HumanSet = m_R->LoadSkin("Models/humanoid.gsk");

		for (int c = 0; c < HC_COUNT; ++c) m_HClip[c] = m_R->FindClip(m_HumanSet, CLIPS[c]);

		static const char* const PCLIPS[PC_COUNT] = { "spear_thrust", "fish_cast", "fish_hold",
													  "fish_reel",	  "fish_lift", "throw_rope",
													  "farm_hoe",	  "farm_water", "farm_harvest",
													  "pick_fruit",	  "eat",		  "cook_stir",
													  "deal_seal" };
		for (int c = 0; c < PC_COUNT; ++c) m_PClip[c] = (m_HumanSet >= 0) ? m_R->FindClip(m_HumanSet, PCLIPS[c]) : -1;

		// 짐승 — 늑대·여우는 개과, 사슴은 사슴과, 표범은 고양이과 리그
		static const char* const FAMILY[3] = { "Models/canine.gsk", "Models/cervid.gsk", "Models/feline.gsk" };

		for (int f = 0; f < 3; ++f)
		{
			m_FamilySet[f] = m_R->LoadSkin(FAMILY[f]);
			for (int c = 0; c < HC_COUNT; ++c) m_BClip[f][c] = m_R->FindClip(m_FamilySet[f], CLIPS[c]);
		}

		static const int KIND_FAMILY[BK_COUNT] = { 0, 1, 2, 0 };
		static const char* const KIND_SPECIES[BK_COUNT] = { "wolf", "deer", "panther", "fox" };

		for (int k = 0; k < BK_COUNT; ++k)
		{
			m_BeastSet[k] = m_FamilySet[KIND_FAMILY[k]];
			m_BeastSpecies[k] = m_R->FindSpecies(m_BeastSet[k], KIND_SPECIES[k]);
		}

		m_HollowSpecies = m_R->FindSpecies(m_FamilySet[1], "hollow_deer");

		FishLoadModels();
	}

	FarmLoadModels();
	PetWorkInit();
	WeatherInit();
	CookInit();
	SeasonInit();
	LedgerInit();

	m_F.Init(m_R, 17);
	m_FB.Init(m_R, 27);

	StatsInit(&m_Stats);
	for (int i = 0; i < 48; ++i) m_Texts[i].alive = false;

	m_PlayerStyle = MakeStyle(0.26f, 0.24f, 0.30f, 1, 3, false, 7u);
	m_PlayerStyle.cloakOn = true;
	m_PlayerStyle.accent[0] = 0.52f;
	m_PlayerStyle.accent[1] = 0.14f;
	m_PlayerStyle.accent[2] = 0.10f;

	BuildNpcStyles();
	FarmInitPlayer();
	BountyInit();

	m_CamWX = m_PX;
	m_CamWY = m_PY;

	for (int i = 0; i < 190; ++i)
	{
		m_Motes[i].x = (Frand() - 0.5f) * m_W;
		m_Motes[i].y = (Frand() - 0.5f) * m_H;
		m_Motes[i].vx = (Frand() - 0.5f) * 10.f;
		m_Motes[i].vy = 3.f + Frand() * 8.f;
		m_Motes[i].a = 0.06f + Frand() * 0.20f;
		m_Motes[i].s = 1.f + Frand() * 2.4f;
	}

	for (int i = 0; i < 32; ++i) m_Puffs[i].life = 0.f;
	for (int i = 0; i < BULLET_MAX; ++i) m_Bullets[i].alive = false;
	for (int i = 0; i < TC * TC; ++i) m_ToneStamp[i] = -1;

	BuildScene();

	StoryInit();

	m_Monitor.Start(&Game::MonitorHelloCb, &Game::MonitorSnapshotCb, this);

	Toast("촌장에게 말을 걸어라.   [E]");
}

void Game::Shutdown()
{
	m_Monitor.Stop();
	m_F.Shutdown();
	m_FB.Shutdown();
}

/* ---------- 입력 ---------- */

void Game::OnKeyDown(unsigned char key)
{
	if (key >= 'A' && key <= 'Z') key = key - 'A' + 'a';
	bool repeat = m_Keys[key];	// 누르고 있어 반복 들어온 입력
	m_Keys[key] = true;

	// Esc — 열린 창을 닫는다 (프로그램은 끄지 않는다. 끌 때는 창의 X).
	// 가게·짐승지기 같은 창은 저마다 Q 로 닫히므로 Esc 를 Q 로 바꿔 넘긴다. 밧줄(Q)은 던지지 않는다
	bool esc = (key == 27);
	if (esc) key = 'q';

	// 짐승지기 창 — W/S 고르기, E 사기·데려가기·맡기기, X 팔기, Q 닫기
	if (m_KeeperOpen >= 0 && m_State == GS_PLAY)
	{
		KeeperKey(key);
		return;
	}

	// 농부 가게 — W/S 고르기, E 사기·빌리기·팔기, Q 닫기
	if (m_ShopAgent >= 0 && m_State == GS_PLAY)
	{
		ShopKey(key);
		return;
	}

	// 현상금 게시판 — Q·E 닫기
	if (m_BoardOpen >= 0 && m_State == GS_PLAY)
	{
		BoardKey(key);
		return;
	}

	// 요리 수첩 — W/S 고르기, E 만들기, Q·V 닫기
	if (m_CookOpen && m_State == GS_PLAY)
	{
		CookPanelKey(key);
		return;
	}

	// 축제 출품대 — 1 물고기, 2 작물, Q 닫기
	if (m_FestOpen >= 0 && m_State == GS_PLAY && (key == '1' || key == '2' || key == 'q' || key == 9))
	{
		FestKey(key);
		return;
	}

	// 장부상인 — W/S 고르기, E 셈을 맺는다, Q 닫기
	if (m_DealOpen && m_State == GS_PLAY)
	{
		DealKey(key);
		return;
	}

	// 감옥 — 1 형기를 채운다, 2 뒷돈, 3 탈옥
	if (m_Jailed && m_State == GS_PLAY && key >= '1' && key <= '3')
	{
		JailChoose(key - '0');
		return;
	}

	// 이야기 선택지 — 대화 마지막 줄에서 1~3
	if (m_State == GS_DIALOG && m_StoryDialog && m_ChoiceId != CHOICE_NONE && key >= '1' && key <= '3')
	{
		StoryChoose(key - '0');
		return;
	}

	// 낚시 수첩 — 1 먹기, 2 팔기, 3 선물
	if (m_FishOpen && m_State == GS_PLAY && key >= '1' && key <= '3')
	{
		FishPanelKey(key);
		return;
	}

	// 농사 수첩 — 1~6 심을 씨앗 고르기
	if (m_FarmOpen && m_State == GS_PLAY && key >= '1' && key <= '6')
	{
		FarmPanelKey(key);
		return;
	}

	if (key == 'l')
	{
		m_FishOpen = !m_FishOpen;
		if (m_FishOpen) m_FarmOpen = false;
	}
	if (key == 'b' && m_Mode == MODE_TUTORIAL)
	{
		m_FarmOpen = !m_FarmOpen;
		if (m_FarmOpen) m_FishOpen = false;
	}
	if (key == 'g' && !repeat && m_State == GS_PLAY && !m_Jailed && m_FishState == FS_NONE) FarmKey();
	if (key == 'h' && !repeat && m_State == GS_PLAY && !m_Jailed) EatKey();
	// Q 로 닫히지 않는 창 — 수첩·능력·장부·주민 정보
	if (esc)
	{
		m_FishOpen = false;
		m_FarmOpen = false;
		m_StatOpen = false;
		m_LedgerOpen = false;
		m_Inspect = false;
		return;
	}

	if (key == 'v' && !repeat && m_State == GS_PLAY) CookKey();
	if (key == 'q' && !repeat && m_State == GS_PLAY) ThrowRope();
	if (key == 'r' && !repeat && m_State == GS_PLAY && !m_Jailed) FishKey();

	// 낚시 중에는 말을 걸지 않는다
	if (key == 'e' && m_FishState != FS_NONE && m_State == GS_PLAY) return;

	if (key == 'e')
	{
		if (m_State == GS_DIALOG)
			AdvanceDialog();
		else if (m_State == GS_PLAY)
			TryInteract();
	}

	if (key == 9) m_LedgerOpen = !m_LedgerOpen;
	if (key == 'c') m_StatOpen = !m_StatOpen;

	// 키 콜백은 Render 앞에서 불린다. 그 자리에서 찍으면 렌더 카운터가 전부 0 이다.
	if (key == 'i') m_DumpNext = true;
	if (key == 'o') Profiler::Get().ToggleFileLog();

	// 진단용. 오브젝트가 사라지는 자리에서 눌러 본다.
	// 끄고 증상이 사라지면 원인은 서브트리 컬링, 그대로면 렌더 큐 쪽이다.
	if (key == 'k')
	{
		m_Scene.SetSubtreeCulling(!m_Scene.SubtreeCulling());
		printf("\n서브트리 컬링 %s\n", m_Scene.SubtreeCulling() ? "켬" : "끔");
	}

	if (key == 'p')
	{
		m_LogDraw = !m_LogDraw;
		if (!m_LogDraw) printf("\n드로우콜 출력을 껐다. P 로 다시 켠다.\n");
	}

	if (key == 'n') m_Inspect = !m_Inspect;

	// 화면 확대·축소
	if (key == '[' || key == ']')
	{
		m_Zoom += (key == ']') ? 0.25f : -0.25f;
		if (m_Zoom < 1.f) m_Zoom = 1.f;
		if (m_Zoom > 2.5f) m_Zoom = 2.5f;

		char buf[48];
		sprintf_s(buf, "확대 ×%.2f", m_Zoom);
		Toast(buf);
	}
	if (key == 'f' && m_State == GS_PLAY && m_Mode == MODE_TUTORIAL) AttackNpc();
	if (key == 'm') m_Monitor.OpenInBrowser();

	if (key == 't' && m_Mode == MODE_TUTORIAL)
	{
		m_Sim.CycleSpeed();

		char buf[64];
		sprintf_s(buf, "시간 배속 ×%d", m_Sim.Speed());
		Toast(buf);
	}

	if (m_State == GS_PLAY)
	{
		if (key == ' ') Dash();
		if (key == '1') SpendPoint(0);
		if (key == '2') SpendPoint(1);
		if (key == '3') SpendPoint(2);
	}

	// 개발용 — 지금 챕터의 조건을 채우고 다음 챕터로 넘긴다
	if (key == '9') StoryDebugSkip();
}

void Game::OnResize(int w, int h)
{
	if (w <= 0 || h <= 0) return;

	m_W = w;
	m_H = h;

	// 떠다니는 먼지를 새 화면 전체에 다시 흩는다
	for (int i = 0; i < 190; ++i)
	{
		m_Motes[i].x = (Frand() - 0.5f) * m_W;
		m_Motes[i].y = (Frand() - 0.5f) * m_H;
	}
}

void Game::OnKeyUp(unsigned char key)
{
	if (key >= 'A' && key <= 'Z') key = key - 'A' + 'a';
	m_Keys[key] = false;
}

void Game::TintFlash(float r, float g, float b)
{
	m_TintR = r;
	m_TintG = g;
	m_TintB = b;
	m_TintT = TINT_LEN;
	if (m_R) m_R->SetColorFilter(r, g, b);
}

void Game::Toast(const char* msg)
{
	sprintf_s(m_Toast, "%s", msg);
	m_ToastTimer = 5.5f;
}

void Game::TryInteract()
{
	if (m_Jailed) return;

	// 사육장 문 앞의 짐승지기
	if (KeeperTalk()) return;

	// 묶어 온 수배자를 순찰병에게 넘긴다
	if (DeliverToGuard()) return;

	// 광장의 현상금 게시판
	{
		int b = BoardNear(2.2f);
		if (b >= 0)
		{
			m_BoardOpen = b;
			m_VX = m_VY = 0.f;
			return;
		}
	}

	// 축제 날 광장 출품대
	{
		int f = FestNear(2.4f);
		if (f >= 0)
		{
			m_FestOpen = (m_FestOpen == f) ? -1 : f;
			m_VX = m_VY = 0.f;
			return;
		}
	}

	// 밤의 장부상인
	if (MerchantNear(2.4f))
	{
		m_DealOpen = true;
		m_DealSel = 0;
		m_VX = m_VY = 0.f;
		return;
	}

	// 수배 중이면 가까운 순찰병에게 자수한다. 덤벼 오던 순찰병이라도 말은 들어 준다
	if (m_Mode == MODE_TUTORIAL && m_Sim.PlayerCrime() >= 0)
	{
		int guard = -1;
		float gd = 2.4f;

		for (int i = 0; i < m_Sim.Count(); ++i)
		{
			const Agent& a = m_Sim.At(i);
			if (!m_Sim.Targetable(i) || a.role != ROLE_GUARD) continue;

			float d = sqrtf((a.x - m_PX) * (a.x - m_PX) + (a.y - m_PY) * (a.y - m_PY));

			if (d < gd)
			{
				gd = d;
				guard = i;
			}
		}

		if (guard >= 0)
		{
			OpenArrestDialog(guard);
			return;
		}
	}

	// 덤벼 오는 사람과는 말이 통하지 않는다
	for (int i = 0; m_Mode == MODE_TUTORIAL && i < m_Sim.Count(); ++i)
	{
		const Agent& a = m_Sim.At(i);
		if (!m_Sim.Visible(i) || a.goal != GOAL_CONFRONT) continue;

		if (sqrtf((a.x - m_PX) * (a.x - m_PX) + (a.y - m_PY) * (a.y - m_PY)) < 2.f)
		{
			Toast("말을 걸 상황이 아니다.");
			return;
		}
	}

	int best = -1;
	float bestD = 2.0f;

	for (int i = 0; m_Mode == MODE_TUTORIAL && i < m_Sim.Count(); ++i)
	{
		if (!m_Sim.Visible(i)) continue;

		const Agent& a = m_Sim.At(i);
		float dx = a.x - m_PX, dy = a.y - m_PY;
		float d = sqrtf(dx * dx + dy * dy);

		if (d < bestD)
		{
			bestD = d;
			best = i;
		}
	}

	// 챕터가 이 사람에게 할 말이 있으면 그쪽이 먼저
	// 수배 중이면 순찰병에게 자수, 아니면 챕터 대사
	if (best >= 0 && LawTalk(best)) return;
	if (best >= 0 && StoryTalk(best)) return;

	// 농부 — 씨앗과 밭을 판다
	if (best >= 0 && FarmShopTalk(best)) return;

	if (best >= 0)
	{
		const Agent& a = m_Sim.At(best);
		int count = 0;

		// 수작업 대사가 있는 중요 인물은 그 대사만 — 뒤에 지금 상태를 붙이면 이야기의 흐름이 끊긴다
		if (a.authored >= 0)
		{
			const Npc& n = m_World.npcs[a.authored];
			const char* const* src = n.lines;
			int srcN = n.lineCount;

			if (n.isElder) src = (m_RecordCount >= 3) ? World_ElderDone(&srcN) : World_ElderIntro(&srcN);

			for (int k = 0; k < srcN && count < 10; ++k) m_LinePtr[count++] = src[k];
		}
		else
		{
			int made = m_Sim.BuildLines(best, true, m_LineBuf, 10);
			for (int k = 0; k < made; ++k) m_LinePtr[count++] = m_LineBuf[k];
		}

		if (count == 0) return;

		m_TalkingTo = best;
		m_LineIdx = 0;
		m_Lines = m_LinePtr;
		m_LineCount = count;
		m_Sim.Hold(best, true, m_PX, m_PY);
		m_StoryDialog = false;
		m_ChoiceId = CHOICE_NONE;
		m_State = GS_DIALOG;
		return;
	}

	if (LawInteractPlace()) return;
	if (StoryInteractPlace()) return;

	for (int dy = -1; dy <= 1; ++dy)
		for (int dx = -1; dx <= 1; ++dx)
		{
			int tx = (int)floorf(m_PX + 0.5f) + dx, ty = (int)floorf(m_PY + 0.5f) + dy, idx = 0;

			if (m_World.TakeRuin(tx, ty, &idx))
			{
				if (!m_FoundFragment[idx])
				{
					m_FoundFragment[idx] = true;
					++m_Fragments;
				}

				Toast(World_FieldRecord(idx));
				return;
			}
		}
}

void Game::AdvanceDialog()
{
	// 선택지가 걸린 마지막 줄에서는 E 로 넘기지 않는다 — 1~3 으로 고른다
	if (m_StoryDialog && m_ChoiceId != CHOICE_NONE && m_LineIdx >= m_LineCount - 1) return;

	++m_LineIdx;
	if (m_LineIdx < m_LineCount) return;

	if (m_StoryDialog)
	{
		StoryDialogEnd();
		return;
	}

	m_Sim.Hold(m_TalkingTo, false, m_PX, m_PY);

	const Agent& ag = m_Sim.At(m_TalkingTo);

	if (ag.authored < 0)
	{
		m_State = GS_PLAY;
		m_TalkingTo = -1;
		return;
	}

	const Npc& n = m_World.npcs[ag.authored];

	if (n.recordId >= 0 && !m_Recorded[n.recordId])
	{
		m_Recorded[n.recordId] = true;
		++m_RecordCount;
		if (m_RecordCount >= 3)
			Toast("세 건 모두 기입되었다. 촌장에게 돌아가라.");
		else
			Toast(RECORD_KR[n.recordId]);
	}
	else if (n.isElder && m_RecordCount >= 3 && !m_Reported)
	{
		m_Reported = true;
		m_State = GS_PLAY;
		m_TalkingTo = -1;

		TintFlash(0.18f, 0.96f, 1.f);

		// 서장 끝 — 제1장으로
		StartChapter(CH_FOREST);
		return;
	}

	m_State = GS_PLAY;
	m_TalkingTo = -1;
}

void Game::SpawnPuff(float wx, float wy, int type)
{
	for (int i = 0; i < 32; ++i)
		if (m_Puffs[i].life <= 0.f)
		{
			m_Puffs[i].x = wx;
			m_Puffs[i].y = wy;
			m_Puffs[i].t = 0.f;
			m_Puffs[i].life = (type == 0) ? 0.55f : 1.5f;
			m_Puffs[i].type = type;
			return;
		}
}

/* ---------- 갱신 ---------- */

void Game::Update(float dt)
{
	Profiler& P = Profiler::Get();
	P.BeginFrame();
	P.Begin(PROF_SIM);

	m_Time += dt;
	m_FrameDt = dt;
	if (m_R) m_R->SetTime(m_Time);
	m_FpsAcc += dt;
	++m_FpsFrames;

	if (m_FpsAcc >= 0.4f)
	{
		m_Fps = m_FpsFrames / m_FpsAcc;
		m_FpsAcc = 0.f;
		m_FpsFrames = 0;
	}

	if (m_State == GS_END)
		m_EndTimer += dt;
	else
		m_Elapsed += dt;
	if (m_ToastTimer > 0.f) m_ToastTimer -= dt;

	// 계절 색을 바탕에 깔고, 장이 넘어가는 순간의 색을 잠깐 덧입혔다가 천천히 돌아온다
	{
		float br, bg, bb;
		SeasonFilter(dt, &br, &bg, &bb);

		float k = 0.f;
		if (m_TintT > 0.f)
		{
			m_TintT -= dt;
			if (m_TintT < 0.f) m_TintT = 0.f;

			k = m_TintT / TINT_LEN;
			k = k * k * (3.f - 2.f * k);
		}

		if (m_R) m_R->SetColorFilter(br + (m_TintR - br) * k, bg + (m_TintG - bg) * k, bb + (m_TintB - bb) * k);
	}

	m_CamWX = Lerp(m_CamWX, m_PX, Clamp01(dt * 6.5f));
	m_CamWY = Lerp(m_CamWY, m_PY, Clamp01(dt * 6.5f));
	Iso::WorldToScreen(m_CamWX, m_CamWY, 0.f, &m_CamSX, &m_CamSY);

	for (int i = 0; i < 190; ++i)
	{
		m_Motes[i].x += m_Motes[i].vx * dt;
		m_Motes[i].y += m_Motes[i].vy * dt;

		if (m_Motes[i].y > m_H * 0.5f)
		{
			m_Motes[i].y = -m_H * 0.5f;
			m_Motes[i].x = (Frand() - 0.5f) * m_W;
		}

		if (m_Motes[i].x > m_W * 0.5f) m_Motes[i].x = -m_W * 0.5f;
		if (m_Motes[i].x < -m_W * 0.5f) m_Motes[i].x = m_W * 0.5f;
	}

	for (int i = 0; i < 32; ++i)
		if (m_Puffs[i].life > 0.f)
		{
			m_Puffs[i].t += dt;
			if (m_Puffs[i].t >= m_Puffs[i].life) m_Puffs[i].life = 0.f;
		}

	{
		PROFILE_SCOPE(PROF_SIM_BEASTS);

		if (m_Mode == MODE_TUTORIAL)
		{
			// 마을 사이 짐승 100마리 중 플레이어 둘레만 움직인다
			m_Beasts.SetFocus(m_PX, m_PY, 70.f);
			m_Beasts.Update(dt, &Game::VillageBlockedCb, this, &Game::PreyCb, this);
			m_Beasts.Recycle(m_World, m_PX, m_PY, dt);
		}
		else
			m_Beasts.Update(dt, &Game::LevelBlockedCb, this, &Game::PreyCb, this);
	}

	if (m_Mode == MODE_TUTORIAL)
	{
		PROFILE_SCOPE(PROF_SIM_AGENTS);
		m_Sim.Update(dt, m_Beasts, m_PX, m_PY);
	}

	{
		// 게임 시계가 아니라 실제 시간으로 민다 — 배속을 올려도 모니터 주기는 그대로
		PROFILE_SCOPE(PROF_SIM_MONITOR);
		m_Monitor.Poll(dt);
	}

	{
		{
			PROFILE_SCOPE(PROF_SIM_COMBAT);
			UpdateCombat(dt);
			SpearUpdate(dt);
			UpdateBullets(dt);
		}
		{
			PROFILE_SCOPE(PROF_SIM_ITEMS);
			UpdateItems(dt);
		}
	}

	// 유적 출구에 닿았다 — 마을로 돌아간다
	if (m_Mode == MODE_LEVEL1 && m_Cleared) OnDungeonExit();

	StoryUpdate(dt);
	LawUpdate();

	// 씬 갱신은 어떤 조기 반환보다도 앞에 있어야 한다.
	// 여기를 건너뛰면 월드 변환과 서브트리 경계가 멈춰 컬링이 통째로 무력해진다.
	{
		PROFILE_SCOPE(PROF_SIM_CHUNKPROPS);
		SyncChunkProps();
	}
	{
		PROFILE_SCOPE(PROF_SIM_SCENE);
		m_Scene.Update(dt);
	}

	P.SetCount(CNT_CHUNKS_LOADED, m_World.LoadedChunks());
	P.SetCount(CNT_ENEMIES_ALIVE, m_Beasts.AliveCount());
	P.SetCount(CNT_PARTICLES, 190.0);

	int itemsAlive = 0;
	for (size_t i = 0; i < m_Items.size(); ++i)
		if (m_Items[i].alive) ++itemsAlive;

	P.SetCount(CNT_ITEMS_ACTIVE, itemsAlive);

	if (m_State != GS_PLAY)
	{
		m_Moving = false;
		P.End(PROF_SIM);
		return;
	}

	FishUpdate(dt);
	PetUpdate(dt);
	FarmUpdate(dt);
	BountyUpdate(dt);
	WeatherUpdate(dt);
	CookUpdate(dt);
	SeasonUpdate();
	LedgerUpdate();

	// 창(짐승지기·농부 가게·게시판·요리·축제·장부상인)이 열려 있거나 농사 동작 중이면 제자리에 선다 (W/S 는 창에서 쓴다)
	if (!m_Jailed && m_KeeperOpen < 0 && m_ShopAgent < 0 && m_BoardOpen < 0 && !m_CookOpen && m_FestOpen < 0 &&
		!m_DealOpen && m_FarmT <= 0.f)
		UpdateMovement(dt);

	{
		PROFILE_SCOPE(PROF_SIM_STREAM);
		if (m_Mode == MODE_TUTORIAL) m_World.EnsureAround(m_PX, m_PY, 3);
	}

	P.End(PROF_SIM);
}

/* ---------- 음영 ---------- */

float Game::FogT(float wx, float wy)
{
	float dx = wx - m_PX, dy = wy - m_PY;

	// 가까운 곳은 거의 건드리지 않고 먼 곳만 가라앉힌다 — 화면 전체가 뽀얘지지 않도록.
	// 안개가 끼면 가라앉는 거리가 가까워지고 더 짙어진다
	float f = m_FogK;
	float k = Clamp01((sqrtf(dx * dx + dy * dy) - 7.f + 3.f * f) / (27.f - 16.f * f));
	return k * k * (0.58f + 0.32f * f);
}

void Game::LightAt(float sx, float sy, float* lr, float* lg, float* lb)
{
	float r = 0.f, g = 0.f, b = 0.f;

	for (int i = 0; i < m_LightCount; ++i)
	{
		float dx = sx - m_Lights[i].sx, dy = sy - m_Lights[i].sy;
		float d2 = dx * dx + dy * dy;

		// 반경을 좁히고 감쇠를 가파르게 — 넓게 퍼지면 화면이 뿌예진다
		const float R2 = 118.f * 118.f;
		if (d2 > R2) continue;

		float k = 1.f - d2 / R2;
		float f = k * k * k * m_Lights[i].str;
		r += m_Lights[i].r * f;
		g += m_Lights[i].g * f;
		b += m_Lights[i].b * f;
	}

	// 빛이 여럿 겹쳐도 하얗게 타지 않도록 부드럽게 눌러 준다. 하나뿐일 때는 거의 그대로 둔다.
	float m = r > g ? (r > b ? r : b) : (g > b ? g : b);

	if (m > 0.0001f)
	{
		float k = 1.f / (1.f + m * 0.9f);
		r *= k;
		g *= k;
		b *= k;
	}

	*lr = r;
	*lg = g;
	*lb = b;
}

void Game::Shade(float wx, float wy, float sx, float sy, float* r, float* g, float* b)
{
	float lr, lg, lb;
	LightAt(sx, sy, &lr, &lg, &lb);
	float t = FogT(wx, wy);
	*r = Lerp(*r, FOG_R, t) + lr;
	*g = Lerp(*g, FOG_G, t) + lg;
	*b = Lerp(*b, FOG_B, t) + lb;
}

/* ---------- 지면 ---------- */

// 꼭짓점 (i+0.5, j+0.5) 의 지면 톤. 인접 네 타일이 공유하므로 프레임당 한 번만 계산한다.
float Game::ToneAt(int i, int j)
{
	int gi = i - m_TCX0, gj = j - m_TCY0;
	if (gi < 0 || gj < 0 || gi >= TC || gj >= TC) return World_GroundTone(i + 0.5f, j + 0.5f);
	int k = gj * TC + gi;

	if (m_ToneStamp[k] != m_Frame)
	{
		m_ToneStamp[k] = m_Frame;
		m_ToneCache[k] = World_GroundTone(i + 0.5f, j + 0.5f);
	}

	return m_ToneCache[k];
}

// 지면 종류의 기본 색
static void GroundBaseColor(unsigned char g, float* r, float* gg, float* b)
{
	switch (g)
	{
	case G_PATH:
		*r = 0.238f;
		*gg = 0.206f;
		*b = 0.164f;
		break;
	case G_DIRT:
		*r = 0.198f;
		*gg = 0.172f;
		*b = 0.140f;
		break;
	case G_PLAZA:
		*r = 0.252f;
		*gg = 0.240f;
		*b = 0.216f;
		break;
	case G_SHORE:
		*r = 0.214f;
		*gg = 0.202f;
		*b = 0.168f;
		break;
	case G_MARSH:
		*r = 0.106f;
		*gg = 0.138f;
		*b = 0.116f;
		break;
	case G_WATER:
		*r = 0.048f;
		*gg = 0.098f;
		*b = 0.156f;
		break;
	default:
		*r = 0.116f;
		*gg = 0.162f;
		*b = 0.124f;
		break;
	}
}

// 타일 안의 점 (u, v) 의 색. 꼭짓점 색 네 개를 쌍선형 보간한다. u, v 는 타일 중심 기준 -0.5 .. 0.5.
// 꼭짓점 순서는 DrawGround 의 CI/CJ 와 같다 — c0 (+,+)  c1 (-,+)  c2 (-,-)  c3 (+,-)
static void Bilerp(const float* c, float u, float v, float* out)
{
	float a = u + 0.5f, b = v + 0.5f;

	for (int k = 0; k < 4; ++k)
	{
		float hi = c[4 + k] * (1.f - a) + c[0 + k] * a;
		float lo = c[8 + k] * (1.f - a) + c[12 + k] * a;
		out[k] = lo * (1.f - b) + hi * b;
	}
}

// 사각형 하나를 문턱값으로 잘라 안쪽 다각형을 얻는다 (마칭 스퀘어).
// 입력 4점, 출력은 볼록 다각형 최대 8점. 안장점(대각선 두 점만 안)은 한 덩어리로 이어 붙인다.
static int ClipCell(const float* px, const float* py, const float* v, float* ox, float* oy)
{
	const float T = 0.5f;
	int n = 0;

	for (int i = 0; i < 4; ++i)
	{
		int j = (i + 1) & 3;
		bool in = v[i] >= T, jn = v[j] >= T;

		if (in)
		{
			ox[n] = px[i];
			oy[n] = py[i];
			++n;
		}

		if (in != jn)
		{
			float t = (T - v[i]) / (v[j] - v[i]);
			ox[n] = px[i] + (px[j] - px[i]) * t;
			oy[n] = py[i] + (py[j] - py[i]) * t;
			++n;
		}
	}

	return n;
}

// 화면 범위 지면 종류를 한 번에 읽어 둔다. 경계 부드럽게 하기가 한 타일에 9~16번씩 조회한다.
void Game::CacheGround()
{
	m_GX0 = m_MinX - 2;
	m_GY0 = m_MinY - 2;
	m_GW = m_MaxX - m_MinX + 5;
	m_GH = m_MaxY - m_MinY + 5;

	m_GridG.resize((size_t)m_GW * m_GH);

	for (int y = 0; y < m_GH; ++y)
	{
		for (int x = 0; x < m_GW; ++x) m_GridG[(size_t)y * m_GW + x] = MapG(m_GX0 + x, m_GY0 + y);
	}
}

unsigned char Game::GridG(int x, int y)
{
	int gx = x - m_GX0, gy = y - m_GY0;
	if (gx < 0 || gy < 0 || gx >= m_GW || gy >= m_GH) return MapG(x, y);

	return m_GridG[(size_t)gy * m_GW + gx];
}

static bool InLayer(int layer, unsigned char g)
{
	if (layer == GLY_PATH) return g == G_PATH;
	if (layer == GLY_SHORE) return g == G_SHORE || g == G_WATER;

	return g == G_WATER;
}

// 반 타일 격자점 (hx/2, hy/2) 에서 이 층이 차지하는 정도 0..1.
// 반경 1.5 타일의 텐트 커널로 주변 타일을 섞는다 — 계단 모양이 둥근 등고선이 된다.
// 경계에 걸린 값만 해시로 조금 흔들어, 곧은 물가도 자연스럽게 일렁이게 한다.
float Game::LayerField(int layer, int hx, int hy)
{
	float wx = hx * 0.5f, wy = hy * 0.5f;
	int x0 = (int)floorf(wx) - 1, y0 = (int)floorf(wy) - 1;
	float sum = 0.f, wsum = 0.f;

	for (int y = y0; y <= y0 + 3; ++y)
	{
		float ky = 1.f - fabsf(wy - y) / 1.5f;
		if (ky <= 0.f) continue;

		for (int x = x0; x <= x0 + 3; ++x)
		{
			float kx = 1.f - fabsf(wx - x) / 1.5f;
			if (kx <= 0.f) continue;

			float k = kx * ky;
			wsum += k;
			if (InLayer(layer, GridG(x, y))) sum += k;
		}
	}

	float v = (wsum > 0.f) ? sum / wsum : 0.f;

	if (v > 0.2f && v < 0.8f)
	{
		float j = ((Hsh(hx, hy, 31 + layer) & 1023) / 1023.f - 0.5f) * 0.14f;
		v += j;
	}

	return v;
}

// 이 타일 꼭짓점 네 개의 색 — 톤, 안개, 조명 포함
void Game::GroundCorners(unsigned char g, int tx, int ty, float lr, float lg, float lb, float* c)
{
	float r, gg, b;
	GroundBaseColor(g, &r, &gg, &b);

	float t = FogT((float)tx, (float)ty);

	static const int CI[4] = { 0, -1, -1, 0 };
	static const int CJ[4] = { 0, 0, -1, -1 };

	for (int i = 0; i < 4; ++i)
	{
		float k = 0.80f + ToneAt(tx + CI[i], ty + CJ[i]) * 0.42f;

		c[i * 4 + 0] = Lerp(r * k, FOG_R, t) + lr;
		c[i * 4 + 1] = Lerp(gg * k, FOG_G, t) + lg;
		c[i * 4 + 2] = Lerp(b * k, FOG_B, t) + lb;
		c[i * 4 + 3] = 1.f;
	}
}

// 길·물가·물 타일 아래에 깔 땅 — 둘레에서 가장 흔한 땅 종류
unsigned char Game::Underlay(int tx, int ty)
{
	int cnt[8] = { 0 };

	for (int dy = -1; dy <= 1; ++dy)
	{
		for (int dx = -1; dx <= 1; ++dx)
		{
			unsigned char g = GridG(tx + dx, ty + dy);
			if (g == G_GRASS || g == G_DIRT || g == G_MARSH || g == G_PLAZA) ++cnt[g];
		}
	}

	unsigned char best = G_GRASS;
	for (int g = 0; g < 8; ++g)
		if (cnt[g] > cnt[best]) best = (unsigned char)g;

	return best;
}

// 3x3 이웃에 물이 있는가 (DrawGroundLayer(GLY_WATER) 가 그릴 것이 있는가)
bool Game::NearWater(int tx, int ty)
{
	for (int dy = -1; dy <= 1; ++dy)
		for (int dx = -1; dx <= 1; ++dx)
			if (GridG(tx + dx, ty + dy) == G_WATER) return true;

	return false;
}

// 층 하나 — 길, 물가 모래, 물. 타일 경계가 아니라 부드러운 등고선을 따라 그린다.
void Game::DrawGroundLayer(int layer, int tx, int ty, float sx, float sy, float lr, float lg, float lb)
{
	// 3x3 이웃만 보면 된다 — 커널 반경이 1.5 라 타일 안 격자점은 이웃 밖을 보지 않는다
	int in = 0;
	for (int dy = -1; dy <= 1; ++dy)
		for (int dx = -1; dx <= 1; ++dx)
			if (InLayer(layer, GridG(tx + dx, ty + dy))) ++in;

	if (in == 0) return;

	bool water = (layer == GLY_WATER);
	float t = FogT((float)tx, (float)ty);
	float inten = (1.f - t) + lr * 0.5f;

	float c[16];
	if (!water) GroundCorners(layer == GLY_PATH ? G_PATH : G_SHORE, tx, ty, lr, lg, lb, c);

	// 이웃까지 전부 이 층이면 타일 하나를 통째로
	if (in == 9)
	{
		if (water)
			m_R->FxDiamond(1, sx, sy, Iso::TILE_W, Iso::TILE_H, (float)tx - 0.5f, (float)ty - 0.5f,
						   (float)tx + 0.5f, (float)ty + 0.5f, 0.f, inten, 1.f, 1.f, 1.f, 1.f);
		else
			m_R->Diamond4(sx, sy, Iso::TILE_W, Iso::TILE_H, c);
		return;
	}

	// 반 타일 격자 3x3. L[a][b] 는 월드 (tx - 0.5 + a*0.5, ty - 0.5 + b*0.5)
	float L[3][3];
	for (int a = 0; a < 3; ++a)
		for (int b = 0; b < 3; ++b) L[a][b] = LayerField(layer, 2 * tx - 1 + a, 2 * ty - 1 + b);

	// 작은 칸 네 개를 각각 잘라 그린다
	for (int a = 0; a < 2; ++a)
	{
		for (int b = 0; b < 2; ++b)
		{
			float u0 = -0.5f + a * 0.5f, v0 = -0.5f + b * 0.5f;
			float pu[4] = { u0, u0 + 0.5f, u0 + 0.5f, u0 };
			float pv[4] = { v0, v0, v0 + 0.5f, v0 + 0.5f };
			float val[4] = { L[a][b], L[a + 1][b], L[a + 1][b + 1], L[a][b + 1] };

			float ou[8], ov[8];
			int n = ClipCell(pu, pv, val, ou, ov);
			if (n < 3) continue;

			float px[8], py[8];
			for (int i = 0; i < n; ++i)
			{
				ToScreen(tx + ou[i], ty + ov[i], &px[i], &py[i]);
			}

			for (int i = 1; i + 1 < n; ++i)
			{
				int k[3] = { 0, i, i + 1 };

				if (water)
				{
					float xy[6], uv[6];
					for (int m = 0; m < 3; ++m)
					{
						xy[m * 2] = px[k[m]];
						xy[m * 2 + 1] = py[k[m]];
						uv[m * 2] = tx + ou[k[m]];
						uv[m * 2 + 1] = ty + ov[k[m]];
					}

					m_R->FxTri(1, xy, uv, 0.f, inten, 1.f, 1.f, 1.f, 1.f);
				}
				else
				{
					float col[12];
					for (int m = 0; m < 3; ++m) Bilerp(c, ou[k[m]], ov[k[m]], col + m * 4);

					m_R->TriC(px[k[0]], py[k[0]], px[k[1]], py[k[1]], px[k[2]], py[k[2]], col);
				}
			}
		}
	}
}

void Game::DrawGround(int tx, int ty, float sx, float sy, float lr, float lg, float lb)
{
	unsigned char g = GridG(tx, ty);

	// 깊은 물 한가운데 — 아래 땅도 모래도 보이지 않는다
	bool deep = true;
	for (int dy = -1; dy <= 1 && deep; ++dy)
		for (int dx = -1; dx <= 1 && deep; ++dx)
			if (GridG(tx + dx, ty + dy) != G_WATER) deep = false;

	if (!deep)
	{
		// 길·물가·물은 둥근 층으로 덮으므로, 그 아래에는 둘레의 땅을 깐다
		unsigned char base = g;
		if (g == G_PATH || g == G_SHORE || g == G_WATER) base = Underlay(tx, ty);

		float c[16];
		GroundCorners(base, tx, ty, lr, lg, lb, c);
		m_R->Diamond4(sx, sy, Iso::TILE_W, Iso::TILE_H, c);

		DrawGroundLayer(GLY_PATH, tx, ty, sx, sy, lr, lg, lb);
		DrawGroundLayer(GLY_SHORE, tx, ty, sx, sy, lr, lg, lb);
	}

	// 물은 셰이더가 그린다 (FX 큐 — 같은 큐의 도형 위에 얹힌다)
	DrawGroundLayer(GLY_WATER, tx, ty, sx, sy, lr, lg, lb);
}

// 화면 안 타일을 지면 셰이더로 — 꼭짓점마다 빛과 안개를 한 번씩 구해 이웃 타일과 나눠 쓴다
void Game::DrawTerrainShader()
{
	m_R->TerrainTypes(m_GridG.data(), m_GX0, m_GY0, m_GW, m_GH, FOG_R, FOG_G, FOG_B);

	// 꼭짓점 (i, j) 는 월드 (m_MinX + i - 0.5, m_MinY + j - 0.5)
	int cw = m_MaxX - m_MinX + 2, ch = m_MaxY - m_MinY + 2;
	m_CornerL.resize((size_t)cw * ch * 4);

	// 꼭짓점 빛은 화면에 보이는 타일의 꼭짓점만 — 범위 사각형의 2/3 는 화면 밖이다
	m_CornerOk.assign((size_t)cw * ch, 0);

	auto corner = [&](int i, int j) -> const float*
	{
		size_t k = (size_t)j * cw + i;
		float* c = &m_CornerL[k * 4];
		if (m_CornerOk[k]) return c;

		float wx = m_MinX + i - 0.5f, wy = m_MinY + j - 0.5f;
		float sx, sy;
		ToScreen(wx, wy, &sx, &sy);
		LightAt(sx, sy, &c[0], &c[1], &c[2]);
		c[3] = FogT(wx, wy);
		m_CornerOk[k] = 1;
		return c;
	};

	for (int ty = m_MinY; ty <= m_MaxY; ++ty)
	{
		for (int tx = m_MinX; tx <= m_MaxX; ++tx)
		{
			float sx, sy;
			ToScreen((float)tx, (float)ty, &sx, &sy);
			if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

			int i = tx - m_MinX, j = ty - m_MinY;
			const float* a = corner(i, j);
			const float* b = corner(i + 1, j);
			const float* c = corner(i + 1, j + 1);
			const float* d = corner(i, j + 1);

			float x0 = tx - 0.5f, y0 = ty - 0.5f, x1 = tx + 0.5f, y1 = ty + 0.5f;

			// 삼각형 둘 (a b c, a c d) 을 한 번에 넘긴다
			const float q[36] = { x0, y0, a[0], a[1], a[2], a[3], x1, y0, b[0], b[1], b[2], b[3],
								  x1, y1, c[0], c[1], c[2], c[3], x0, y0, a[0], a[1], a[2], a[3],
								  x1, y1, c[0], c[1], c[2], c[3], x0, y1, d[0], d[1], d[2], d[3] };
			m_R->TerrainQuad(q);
		}
	}
}

void Game::DrawGroundDetail(int tx, int ty, float sx, float sy)
{
	// 자갈·바퀴 자국·포석 이음선·물가 조약돌은 지면 셰이더가 그린다 (타일 모양이 드러나지 않게)
	bool shader = m_R->HasTerrain();

	unsigned char g = MapG(tx, ty);
	unsigned int h = Hsh(tx, ty, 17);
	float t = FogT((float)tx, (float)ty);
	if (t > 0.52f) return;	 // 멀리 있는 디테일은 생략
	float fade = 1.f - t;

	float lr = 0.f, lg = 0.f, lb = 0.f;
	if (t < 0.34f) LightAt(sx, sy, &lr, &lg, &lb);
	float sway = sinf(m_Time * 1.1f + tx * 0.6f + ty * 0.35f) * 1.3f;

	if (g == G_GRASS || g == G_MARSH)
	{
		int n = (h % 100 < 46) ? 3 : 1;

		for (int i = 0; i < n; ++i)
		{
			unsigned int hh = Hsh(tx, ty, 31 + i);
			float ox = ((hh % 100) / 100.f - 0.5f) * 40.f;
			float oy = (((hh >> 8) % 100) / 100.f - 0.5f) * 18.f;
			float len = 4.f + ((hh >> 16) % 5);
			float br = (0.126f + ((hh >> 4) % 30) * 0.0016f) * fade;
			m_R->Quad(sx + ox, sy + oy, sx + ox + sway * 0.6f, sy + oy + len, sx + ox + 1.3f + sway * 0.6f,
					  sy + oy + len, sx + ox + 1.3f, sy + oy, br * 1.15f + lr * 0.5f, br * 1.55f + lg * 0.5f,
					  br * 1.05f + lb * 0.5f, 0.95f);
		}
	}
	else if ((g == G_PATH || g == G_DIRT) && !shader)
	{
		// 바퀴 자국
		if (g == G_PATH)
		{
			float d = 0.020f * fade;
			m_R->Quad(sx - 26.f, sy - 5.f, sx - 4.f, sy + 6.f, sx - 2.f, sy + 5.f, sx - 24.f, sy - 6.f, -d,
					  -d, -d, 0.30f);
			m_R->Quad(sx + 4.f, sy - 8.f, sx + 26.f, sy + 3.f, sx + 28.f, sy + 2.f, sx + 6.f, sy - 9.f, -d,
					  -d, -d, 0.30f);
		}
		// 자갈
		int n = 2 + (h % 2);

		for (int i = 0; i < n; ++i)
		{
			unsigned int hh = Hsh(tx, ty, 71 + i);
			float ox = ((hh % 100) / 100.f - 0.5f) * 44.f;
			float oy = (((hh >> 8) % 100) / 100.f - 0.5f) * 20.f;
			float s = 1.4f + ((hh >> 16) % 3) * 0.7f;
			float br = (0.30f + ((hh >> 5) % 20) * 0.004f) * fade;
			m_R->Ellipse(sx + ox, sy + oy, s, s * 0.55f, 6, br + lr * 0.6f, br * 0.94f + lg * 0.6f,
						 br * 0.84f + lb * 0.6f, 0.55f);
		}
	}
	else if (g == G_PLAZA && !shader)
	{
		// 포석 이음선
		float d = 0.016f * fade;
		m_R->Quad(sx - 32.f, sy, sx, sy + 16.f, sx + 1.f, sy + 15.f, sx - 31.f, sy - 1.f, -d, -d, -d, 0.34f);
		m_R->Quad(sx, sy - 16.f, sx + 32.f, sy, sx + 31.f, sy + 1.f, sx - 1.f, sy - 15.f, -d, -d, -d, 0.28f);
	}
	else if (g == G_SHORE)
	{
		int n = shader ? 0 : 2 + (h % 3);

		for (int i = 0; i < n; ++i)
		{
			unsigned int hh = Hsh(tx, ty, 91 + i);
			float ox = ((hh % 100) / 100.f - 0.5f) * 40.f;
			float oy = (((hh >> 8) % 100) / 100.f - 0.5f) * 18.f;
			float s = 1.8f + ((hh >> 16) % 4) * 0.8f;
			m_R->Ellipse(sx + ox, sy + oy, s, s * 0.5f, 7, 0.26f * fade + lr * 0.5f, 0.25f * fade + lg * 0.5f,
						 0.22f * fade + lb * 0.5f, 0.6f);
		}

		if (MapG(tx, ty + 1) == G_WATER)
		{
			float f = 0.5f + sinf(m_Time * 1.7f + tx * 0.8f) * 0.5f;
			m_R->Diamond(sx, sy - 6.f, Iso::TILE_W * 0.78f, Iso::TILE_H * 0.30f, 0.40f, 0.46f, 0.48f,
						 (0.09f + f * 0.13f) * fade);
		}
	}
	else if (g == G_WATER)
	{
		// 물비늘 반짝임
		float ph = ((h % 100) / 100.f) * 6.2831853f;
		float sp = sinf(m_Time * 2.2f + ph);
		if (sp > 0.86f)
			m_R->Ellipse(sx + ((h >> 9) % 30) - 15.f, sy + ((h >> 13) % 12) - 6.f, 2.6f, 1.2f, 6, 1.5f, 1.6f,
						 1.7f, (sp - 0.86f) * 5.f * fade);
		// 옅은 안개 띠
		if ((h % 7) == 0)
		{
			float dr = sinf(m_Time * 0.35f + tx * 0.4f) * 8.f;
			m_R->Ellipse(sx + dr, sy + 4.f, 30.f, 7.f, 10, 0.30f, 0.36f, 0.40f, 0.055f * fade);
		}
	}
}

/* ---------- 그림자 ---------- */

void Game::DrawShadow(int tx, int ty, float sx, float sy)
{
	unsigned char o = MapO(tx, ty);
	if (o == O_NONE) return;
	float t = FogT((float)tx, (float)ty);
	if (t > 0.58f) return;
	float a = (1.f - t) * 0.9f;

	// 2×2 건물은 한가운데 그림자 하나
	if (o == O_HOUSE && m_Use3D)
	{
		if (!HouseAnchor(tx, ty)) return;

		float hx, hy;
		ToScreen(tx + 0.5f, ty + 0.5f, &hx, &hy);
		m_R->SoftShadow(hx + 30.f, hy - 10.f, 62.f, 26.f, a * 0.80f);
		return;
	}

	if (o == O_DECO)
	{
		m_R->SoftShadow(sx + 4.f, sy - 2.f, 8.f, 4.f, a * 0.45f);
		return;
	}

	// 광원은 좌상단에 있다고 가정 — 그림자는 우하단으로 눕는다
	switch (o)
	{
	case O_TREE:
		m_R->SoftShadow(sx + 15.f, sy - 6.f, 21.f, 9.5f, a * 0.72f);
		break;
	case O_PINE:
		m_R->SoftShadow(sx + 12.f, sy - 5.f, 15.f, 7.f, a * 0.72f);
		break;
	case O_HOUSE:
		m_R->SoftShadow(sx + 24.f, sy - 9.f, 34.f, 15.f, a * 0.80f);
		break;
	case O_WELL:
		m_R->SoftShadow(sx + 10.f, sy - 4.f, 16.f, 8.f, a * 0.66f);
		break;
	case O_ROCK:
		m_R->SoftShadow(sx + 7.f, sy - 3.f, 11.f, 5.f, a * 0.60f);
		break;
	case O_STUMP:
	case O_CRATE:
		m_R->SoftShadow(sx + 7.f, sy - 3.f, 11.f, 5.f, a * 0.56f);
		break;
	case O_FENCE:
		m_R->SoftShadow(sx + 8.f, sy - 3.f, 24.f, 5.f, a * 0.40f);
		break;
	case O_LAMP:
		m_R->SoftShadow(sx + 4.f, sy - 2.f, 5.f, 3.f, a * 0.40f);
		break;
	case O_RUIN:
		m_R->SoftShadow(sx + 10.f, sy - 4.f, 18.f, 8.f, a * 0.50f);
		break;
	default:
		break;
	}
}

/* ---------- 오브젝트 ---------- */

void Game::DrawObject(int tx, int ty, float sx, float sy)
{
	unsigned char o = MapO(tx, ty);
	if (o == O_NONE) return;

	// 밭이 된 칸의 풀은 걷혔다
	if ((o == O_TUFT || o == O_FLOWER) && m_Mode == MODE_TUTORIAL && m_Sim.PlotAtTile(tx, ty) >= 0) return;

	if (m_Use3D && DrawObject3D(tx, ty, o, sx, sy)) return;

	float v = MapV(tx, ty) / 255.f;
	float sway = sinf(m_Time * 0.95f + tx * 0.7f + ty * 0.4f) * 1.9f;
	float t = FogT((float)tx, (float)ty);

	float mul, addR, addG, addB;
	MeshTint((float)tx, (float)ty, sx, sy, &mul, &addR, &addG, &addB);

	// 캐싱해 둔 모델이 있으면 그대로 올린다
	const char* meshName = 0;

	switch (o)
	{
	case O_TREE:
		meshName = "tree";
		break;
	case O_PINE:
		meshName = "pine";
		break;
	case O_ROCK:
		meshName = "rock";
		break;
	case O_STUMP:
		meshName = "stump";
		break;
	case O_CRATE:
		meshName = "crate";
		break;
	case O_FENCE:
		meshName = "fence";
		break;
	case O_WELL:
		meshName = "well";
		break;
	case O_HOUSE:
		meshName = "house";
		break;
	case O_LAMP:
		meshName = "lamp";
		break;
	case O_RUIN:
		meshName = "ruin";
		break;
	default:
		break;
	}

	if (meshName)
	{
		const Mesh* m = m_Meshes.Find(meshName);

		if (m)
		{
			float scale = 1.f;
			if (o == O_TREE || o == O_PINE) scale = 0.92f + v * 0.20f;

			m_R->DrawMesh(*m, sx, sy, mul, addR, addG, addB, 1.f, sway, scale);
		}

		// 모델 위에 얹는 셰이더 효과
		if (o == O_LAMP)
		{
			// 불꽃과 빛무리는 이 소품의 자식 EffectActor 가 그린다
		}
		else if (o == O_HOUSE)
		{
			float fl = 0.90f + sinf(m_Time * 2.7f + tx * 1.9f + ty) * 0.10f;
			m_R->Quad(sx - 22.f, sy + 21.f, sx - 11.f, sy + 26.5f, sx - 11.f, sy + 38.f, sx - 22.f,
					  sy + 32.5f, 2.05f * fl, 1.42f * fl, 0.66f * fl);
			m_R->FxQuad(2, sx - 16.f, sy + 29.f, 62.f, 62.f, 0.f, 0.f, 1.f, 1.f, (float)tx, 0.30f, 1.00f,
						0.74f, 0.36f, 0.55f * (1.f - t));

			// 굴뚝 연기
			for (int i = 0; i < 3; ++i)
			{
				float ph = m_Time * 0.42f + i * 0.33f;
				float k = ph - floorf(ph);
				m_R->Ellipse(sx + 16.f + sinf(ph * 3.f + i) * 7.f, sy + 66.f + k * 46.f, 4.f + k * 11.f,
							 2.6f + k * 7.f, 8, 0.30f, 0.31f, 0.33f, (1.f - k) * 0.13f * (1.f - t));
			}
		}
		else if (o == O_RUIN)
		{
			float p = 0.45f + sinf(m_Time * 2.3f + tx) * 0.35f;
			m_R->FxQuad(2, sx, sy + 21.f, 68.f, 68.f, 0.f, 0.f, 1.f, 1.f, (float)(tx * 7 + ty), 0.42f, 1.00f,
						0.28f, 0.20f, 0.85f * (1.f - t));
			m_R->Quad(sx - 4.f, sy + 17.f, sx - 3.f, sy + 26.f, sx + 4.f, sy + 25.f, sx + 4.f, sy + 16.f,
					  1.30f * (0.6f + p * 0.5f), 0.42f, 0.30f);
		}

		return;
	}

	// 풀·꽃·갈대는 바람에 계속 흔들리므로 그때그때 그린다
	switch (o)
	{
	case O_TUFT:
	case O_FLOWER:
	{
		float r = 0.128f, g = 0.176f, b = 0.118f;
		Shade((float)tx, (float)ty, sx, sy, &r, &g, &b);

		for (int i = 0; i < 6; ++i)
		{
			float ox = -10.f + i * 3.6f;
			float hh = 7.f + ((tx * 3 + ty + i) % 5) * 2.2f;
			m_R->Quad(sx + ox, sy, sx + ox + sway * 0.55f, sy + hh, sx + ox + 1.5f + sway * 0.55f, sy + hh,
					  sx + ox + 1.5f, sy, r * (0.85f + i * 0.05f), g * (0.85f + i * 0.05f),
					  b * (0.85f + i * 0.05f));
		}

		if (o == O_FLOWER)
		{
			float fr = 0.52f, fg = 0.44f, fb = 0.24f;
			Shade((float)tx, (float)ty, sx, sy, &fr, &fg, &fb);
			m_R->Ellipse(sx + 1.f, sy + 13.f, 2.4f, 2.4f, 7, fr, fg, fb, 1.f);
			m_R->Ellipse(sx - 6.f, sy + 10.f, 1.8f, 1.8f, 6, fr, fg * 0.9f, fb, 1.f);
		}

		break;
	}

	case O_REED:
	{
		float r = 0.138f, g = 0.150f, b = 0.104f;
		Shade((float)tx, (float)ty, sx, sy, &r, &g, &b);

		for (int i = 0; i < 6; ++i)
		{
			float ox = -12.f + i * 4.6f;
			float hh = 16.f + ((tx + ty * 2 + i) % 6) * 4.f;
			m_R->Quad(sx + ox, sy, sx + ox + sway * 1.8f, sy + hh, sx + ox + 1.4f + sway * 1.8f, sy + hh,
					  sx + ox + 1.4f, sy, r, g, b);

			if (i % 2 == 0)
				m_R->Ellipse(sx + ox + sway * 1.8f, sy + hh + 2.f, 1.6f, 3.2f, 6, r * 1.6f, g * 1.4f,
							 b * 1.2f, 1.f);
		}

		break;
	}

	default:
		break;
	}
}

/* ---------- 3D 소품 ---------- */

// 2×2 건물은 최소 꼭짓점 칸에서 한 번만 그린다
bool Game::HouseAnchor(int tx, int ty)
{
	return MapO(tx - 1, ty) != O_HOUSE && MapO(tx, ty - 1) != O_HOUSE;
}

bool Game::DrawObject3D(int tx, int ty, unsigned char o, float sx, float sy)
{
	unsigned int h = Hsh(tx, ty, 707);
	float r01 = (h % 1000) / 1000.f;
	float yaw = ((h >> 10) % 360) * 0.0174533f;

	float mul, addR, addG, addB;
	MeshTint((float)tx, (float)ty, sx, sy, &mul, &addR, &addG, &addB);

	// 바람 — 꼭대기가 화면 오른쪽 위로 쏠렸다 돌아온다 (타일 단위)
	float wind = sinf(m_Time * 0.95f + tx * 0.7f + ty * 0.4f);
	float swX = wind * 0.07f, swY = -wind * 0.05f;

	// 풀과 나무는 칸 안에서 조금씩 비껴 선다 — 격자가 드러나지 않도록
	float jx = (((h >> 20) % 100) / 100.f - 0.5f) * 0.35f;
	float jy = (((h >> 4) % 100) / 100.f - 0.5f) * 0.35f;
	float x = (float)tx, y = (float)ty;
	int id = -1;

	switch (o)
	{
	case O_TREE:
		// 과일나무 — 사과·배. 열매가 열려 있으면 가지에 매달린다
		if (m_Mode == MODE_TUTORIAL &&
			DrawFruitTree(tx, ty, x + jx, y + jy, yaw, 0.85f + (MapV(tx, ty) / 255.f) * 0.4f, mul, addR, addG, addB, swX, swY))
			return true;

		id = (r01 < 0.3f) ? m_Model[MD_BIRCH] : m_Model[MD_OAK];

		// 계절 — 단풍·겨울 가지 모델이 있으면 바꾸고, 없으면 색만
		{
			int sid = SeasonLook((r01 < 0.3f) ? 1 : 0, &mul, &addR, &addG, &addB);
			if (sid >= 0) id = sid;
		}
		if (r01 > 0.985f && World_VillageAt(x, y) < 0) id = m_Model[MD_DEAD];	// 드물게 — 발광 균류가 핀 고목
		m_R->DrawModel(id, x + jx, y + jy, 0.f, yaw, 0.85f + (MapV(tx, ty) / 255.f) * 0.4f, mul, addR, addG, addB, 1.f,
					   swX, swY);
		return id >= 0;

	case O_PINE:
		id = m_Model[MD_PINE];
		{
			int sid = SeasonLook(2, &mul, &addR, &addG, &addB);
			if (sid >= 0) id = sid;
		}
		m_R->DrawModel(id, x + jx, y + jy, 0.f, yaw, 0.8f + (MapV(tx, ty) / 255.f) * 0.4f, mul, addR, addG, addB, 1.f,
					   swX * 0.7f, swY * 0.7f);
		return id >= 0;

	case O_ROCK:
		id = m_Model[(h % 4 == 0) ? MD_ROCK3 : (h % 4 == 1 ? MD_ROCKS : (h % 4 == 2 ? MD_ROCK2 : MD_ROCK1))];
		m_R->DrawModel(id, x, y, 0.f, yaw, 1.1f + r01 * 0.5f, mul, addR, addG, addB);
		return id >= 0;

	case O_STUMP:
		id = m_Model[(h % 3 == 0) ? MD_LOG : MD_STUMP];
		m_R->DrawModel(id, x, y, 0.f, yaw, 1.f, mul, addR, addG, addB);
		return id >= 0;

	case O_CRATE:
		id = m_Model[(h % 2) ? MD_CRATE : MD_BARREL];
		m_R->DrawModel(id, x, y, 0.f, yaw, 1.f, mul, addR, addG, addB);
		return id >= 0;

	case O_FENCE:
	{
		// 울타리는 마을을 둘러싼 원의 접선 방향으로 선다. 사육장 울타리는 변을 따라
		const Village& v = World_Village(World_NearestVillage(x, y));
		float a = atan2f(y - v.y, x - v.x) + 1.5707963f;
		int rf = (m_Mode == MODE_TUTORIAL) ? m_World.RanchFence(tx, ty) : 0;
		if (rf == 1) a = 3.14159265f;
		if (rf == 2) a = 1.5707963f;
		id = m_Model[MD_FENCE];
		m_R->DrawModel(id, x, y, 0.f, a, 1.f, mul, addR, addG, addB);
		return id >= 0;
	}

	case O_WELL:
		id = m_Model[MD_WELL];
		m_R->DrawModel(id, x, y, 0.f, 0.f, 1.f, mul, addR, addG, addB);
		return id >= 0;

	case O_LAMP:
		// 불꽃과 빛무리는 자식 EffectActor 가 랜턴 자리에 그린다
		id = m_Model[MD_LAMP];
		m_R->DrawModel(id, x, y, 0.f, 0.f, 1.f, mul, addR, addG, addB);
		return id >= 0;

	case O_RUIN:
	{
		id = m_Model[MD_RUIN];
		if (id < 0) return false;

		float t = FogT(x, y);
		m_R->DrawModel(id, x, y, 0.f, yaw, 1.1f, mul, addR, addG, addB);

		// 장부 조각의 붉은 빛 — 무너진 돌 사이에서 새어 나온다
		float p = 0.45f + sinf(m_Time * 2.3f + tx) * 0.35f;
		m_R->FxQuad(2, sx, sy + 14.f, 68.f, 68.f, 0.f, 0.f, 1.f, 1.f, (float)(tx * 7 + ty), 0.42f, 1.00f, 0.28f,
					0.20f, 0.85f * (1.f - t));
		m_R->FxQuad(2, sx, sy + 8.f, 16.f, 16.f, 0.f, 0.f, 1.f, 1.f, (float)tx, 0.6f + p * 0.3f, 1.3f, 0.42f, 0.30f,
					0.9f * (1.f - t));
		return true;
	}

	case O_HOUSE:
		if (HouseAnchor(tx, ty)) DrawBuilding3D(tx, ty, sx, sy, mul, addR, addG, addB);
		return true;

	case O_TUFT:
	{
		int k = (h % 10 < 4) ? MD_GRASS1 : (h % 10 < 7 ? MD_GRASS2 : (h % 10 < 9 ? MD_FERN : MD_BUSH));
		if (MapG(tx, ty) == G_MARSH && h % 3 == 0) k = MD_REEDS;
		id = m_Model[k];
		{
			int sid = SeasonLook(5, &mul, &addR, &addG, &addB);
			if (sid >= 0 && (k == MD_GRASS1 || k == MD_GRASS2)) id = sid;
		}
		m_R->DrawModel(id, x + jx, y + jy, 0.f, yaw, 0.9f + r01 * 0.5f, mul, addR, addG, addB, 1.f, swX * 0.5f,
					   swY * 0.5f);
		return id >= 0;
	}

	case O_FLOWER:
	{
		// 숲 그늘에서는 버섯, 아주 드물게 빛나는 버섯
		bool forest = World_VillageAt(x, y) < 0 && (MapO(tx + 1, ty) == O_TREE || MapO(tx, ty + 1) == O_PINE);
		int k = forest ? ((h % 23 == 0) ? MD_MUSH_GLOW : MD_MUSH) : ((h % 5 == 0) ? MD_BERRY : MD_FLOWERS);
		id = m_Model[k];
		SeasonLook(6, &mul, &addR, &addG, &addB);
		m_R->DrawModel(id, x + jx, y + jy, 0.f, yaw, 0.9f + r01 * 0.4f, mul, addR, addG, addB, 1.f, swX * 0.5f,
					   swY * 0.5f);
		return id >= 0;
	}

	case O_REED:
		id = m_Model[MD_REEDS];
		m_R->DrawModel(id, x + jx, y + jy, 0.f, yaw, 0.9f + r01 * 0.4f, mul, addR, addG, addB, 1.f, swX * 1.4f,
					   swY * 1.4f);
		return id >= 0;

	case O_DECO:
	{
		int d = MapV(tx, ty);
		id = (d >= 0 && d < 32) ? m_DecoModel[d] : -1;

		// 연장은 바닥에 눕힌 채로 둔다 — 모델이 손잡이 기준으로 서 있지 않다
		m_R->DrawModel(id, x, y, 0.f, yaw, 1.f, mul, addR, addG, addB);
		return id >= 0;
	}

	default:
		return false;
	}
}

// 건물 — 2×2 칸 한가운데에 하나. 무엇을 하는 집인지에 따라 모델을 고른다
void Game::DrawBuilding3D(int tx, int ty, float sx, float sy, float mul, float addR, float addG, float addB)
{
	int bi = (m_Mode == MODE_TUTORIAL) ? World_BuildingAt(tx, ty) : -1;
	int place = (bi >= 0) ? World_Building(bi).place : PL_HOME;
	int slot = MD_HOME_A;

	switch (place)
	{
	case PL_INN:
		slot = MD_INN;
		break;
	case PL_CHURCH:
		slot = MD_CHURCH;
		break;
	case PL_SMITHY:
		slot = MD_SMITHY;
		break;
	case PL_JAIL:
		slot = MD_JAIL;
		break;
	case PL_GUILD:
		slot = MD_GUILD;
		break;
	case PL_MILL:
		slot = MD_MILL;
		break;
	case PL_ELDER_HOUSE:
		slot = MD_ELDER;
		break;
	default:
		slot = MD_HOME_A + (int)(Hsh(tx, ty, 313) % 3);
		break;
	}

	int id = m_Model[slot];
	if (id < 0) id = m_Model[MD_HOME_A];

	float cx = tx + 0.5f, cy = ty + 0.5f;
	m_R->DrawModel(id, cx, cy, 0.f, 0.f, 1.f, mul, addR, addG, addB);

	float t = FogT(cx, cy);

	// 모델 좌표 (타일) → 화면. 굴뚝 꼭대기와 창·랜턴 자리.
	// 빛과 연기는 그 자리에 세운 판으로 그린다 — 건물 발밑 깊이로 그리면 벽 뒤로 숨는다
	auto at = [&](float lx, float ly, float lz, float* px, float* py) {
		ToScreen(cx + lx, cy + ly, px, py);
		*py += lz * Iso::TILE_H;
		m_R->SetBillboardAt(cx + lx, cy + ly);
	};

	// 앞 창의 불빛 — 앞(S) 벽 왼쪽 칸이 창인 집만
	bool window = (slot == MD_HOME_A || slot == MD_HOME_C || slot == MD_INN || slot == MD_GUILD || slot == MD_ELDER);

	if (window)
	{
		float px, py;
		at(-0.5f, 1.12f, 0.68f, &px, &py);
		float fl = 0.90f + sinf(m_Time * 2.7f + tx * 1.9f + ty) * 0.10f;
		m_R->FxQuad(2, px, py, 46.f, 46.f, 0.f, 0.f, 1.f, 1.f, (float)tx, 0.30f * fl, 1.00f, 0.74f, 0.36f,
					0.55f * (1.f - t));
	}

	// 문 위 랜턴 — 여관과 감옥
	if (slot == MD_INN || slot == MD_JAIL)
	{
		float px, py;
		at(slot == MD_INN ? 0.f : 1.f, 1.25f, 0.95f, &px, &py);
		m_R->FxQuad(2, px, py, 60.f, 60.f, 0.f, 0.f, 1.f, 1.f, (float)ty, 0.45f, 1.00f, 0.70f, 0.30f, 0.8f * (1.f - t));
	}

	// 굴뚝 연기 — 굴뚝이 있는 집만. 위치는 export_engine.py 의 굴뚝 자리
	float chX = 0.f, chY = 0.f;
	bool chimney = true;

	switch (slot)
	{
	case MD_HOME_B:
		chX = 1.1f;
		chY = -1.0f;
		break;
	case MD_HOME_C:
		chX = -0.2f;
		chY = -1.0f;
		break;
	case MD_INN:
		chX = -0.3f;
		chY = -1.05f;
		break;
	case MD_SMITHY:
		chX = -0.25f;
		chY = -1.0f;
		break;
	case MD_ELDER:
		chX = 1.2f;
		chY = -1.0f;
		break;
	default:
		chimney = false;
		break;
	}

	if (!chimney) return;

	float px, py;
	at(chX, chY, 2.5f, &px, &py);

	for (int i = 0; i < 3; ++i)
	{
		float ph = m_Time * 0.42f + i * 0.33f;
		float k = ph - floorf(ph);
		m_R->Ellipse(px + sinf(ph * 3.f + i) * 7.f, py + k * 46.f, 4.f + k * 11.f, 2.6f + k * 7.f, 8, 0.30f, 0.31f,
					 0.33f, (1.f - k) * 0.13f * (1.f - t));
	}

	(void)sx;
	(void)sy;
}

/* ---------- 캐릭터 ---------- */

void Game::DrawNpc(int i)
{
	if (!m_Sim.Visible(i)) return;

	const Agent& a = m_Sim.At(i);
	float sx, sy;
	ToScreen(a.x, a.y, &sx, &sy);

	float lr, lg, lb;
	LightAt(sx, sy + 20.f, &lr, &lg, &lb);
	float t = FogT(a.x, a.y);
	CharSetFog(t, FOG_R, FOG_G, FOG_B);

	if (a.state == ST_DOWNED)
	{
		// 쓰러진 사람 — 옆으로 누운 몸과 머리
		const CharStyle& st = m_NpcStyle[i];
		float k = 1.f - t;
		m_R->Ellipse(sx - 2.f, sy + 5.f, 15.f * a.height, 5.f, 12, st.cloth[0] * k + lr, st.cloth[1] * k + lg,
					 st.cloth[2] * k + lb, 1.f);
		m_R->Ellipse(sx + 14.f * a.height, sy + 7.f, 5.f, 4.6f, 10, st.skin[0] * k + lr, st.skin[1] * k + lg,
					 st.skin[2] * k + lb, 1.f);
	}
	else
	{
		// 맞섰거나 짐승을 쳤다 — 방금 때린 순간이면 공격 동작
		if (a.fxT > 0.15f && m_NpcAnim[i].attack <= 0.f) m_NpcAnim[i].attack = 0.9f;

		// 물가에서 낚싯대를 드리운 사람 — 손에 든 것을 낚싯대로 바꾸고 기다리는 자세로
		float bx = 0.f, by = 0.f;
		bool fishing = m_Sim.FishingAt(i, &bx, &by) && m_HasRod;
		HumanLook look = m_NpcLook[i];
		m_NpcAnim[i].force = -1;
		if (fishing)
		{
			NpcHoldRod(look);
			m_NpcAnim[i].force = m_PClip[PC_HOLD];
		}

		// 밭일 — 괭이·물뿌리개를 들고 그 동작으로
		// 묶여 끌려가는 수배자 — 손에 든 것을 빼고, 서 있으면 묶인 자세로
		if (a.bound)
		{
			NpcHoldPart(look, -1);
			if (!a.moving) m_NpcAnim[i].force = m_HClipBound;
		}

		int farmAct = fishing ? 0 : m_Sim.FarmingAt(i);
		if (farmAct > 0)
		{
			NpcHoldPart(look, (farmAct == 1) ? m_HoePart : (farmAct == 2 ? m_CanPart : -1));
			m_NpcAnim[i].force = NpcFarmClip(farmAct);
		}

		Renderer::SkinDraw nd;
		if (!DrawHuman3D(look, m_NpcAnim[i], a.x, a.y, a.dirX, a.dirY, &nd))
			DrawHuman(*m_R, sx, sy, a.dirX, a.dirY, a.walk, a.moving, m_NpcStyle[i], lr, lg, lb,
					  m_Time + a.id * 0.7f);
		else if (fishing)
			DrawNpcFishing(nd, bx, by);

		// 잡은 물고기를 들고 간다 — 빼앗을 수 있다
		if (!fishing && a.fishN > 0) DrawNpcCarry(i);

		// 길들인 짐승이 곁을 따라온다
		DrawNpcPet(i);
	}

	CharSetFog(0.f, 0.f, 0.f, 0.f);

	// 타격 — 사냥꾼은 화살이 날아가고, 나머지는 맞은 자리가 번쩍인다
	if (a.fxT > 0.f)
	{
		float fx, fy;
		ToScreen(a.fxX, a.fxY, &fx, &fy);
		float k = a.fxT / 0.18f;

		if (a.role == ROLE_HUNTER && a.state != ST_DOWNED)
		{
			float x0 = sx, y0 = sy + 24.f, x1 = fx, y1 = fy + 12.f;
			float dx = x1 - x0, dy = y1 - y0;
			float d = sqrtf(dx * dx + dy * dy);
			if (d < 0.001f) d = 0.001f;

			float nx = -dy / d * 1.1f, ny = dx / d * 1.1f;
			m_R->Quad(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, 1.4f * k, 1.2f * k,
					  0.8f * k, k);
		}

		m_R->Ellipse(fx, fy + 12.f, 8.f * k + 3.f, 5.f * k + 2.f, 10, 1.6f, 1.2f, 0.8f, 0.55f * k);
	}

	// 체력 — 다쳤을 때만
	if (a.hp < a.maxHp && a.state != ST_DOWNED)
	{
		float w = 26.f, hk = a.hp / a.maxHp;
		m_R->Rect(sx, sy + 66.f, w + 2.f, 4.f, 0.02f, 0.02f, 0.02f, 0.8f * (1.f - t));
		m_R->Rect(sx - w * 0.5f + w * hk * 0.5f, sy + 66.f, w * hk, 2.6f, 0.30f, 0.80f, 0.34f, 1.f - t);
	}

	// 튜토리얼 퀘스트 표식
	if (a.authored >= 0)
	{
		const Npc& n = m_World.npcs[a.authored];

		if (n.recordId >= 0 && !m_Recorded[n.recordId])
		{
			float p = 0.5f + sinf(m_Time * 3.f) * 0.4f;
			m_R->Ellipse(sx, sy + 76.f, 4.5f, 5.5f, 8, 1.6f * p, 0.34f, 0.24f, 1.f);

			for (int k = 3; k >= 1; --k)
				m_R->Ellipse(sx, sy + 76.f, 6.f * k, 6.f * k, 9, 0.9f, 0.24f, 0.18f, 0.045f * p / k);
		}
	}

	float d = sqrtf((a.x - m_PX) * (a.x - m_PX) + (a.y - m_PY) * (a.y - m_PY));
	bool isNear = d < 2.0f;

	// 이름은 가까운 사람만 — 서른여덟 개가 한꺼번에 뜨면 화면이 글자로 덮인다
	if (d < 11.f)
	{
		float al = (1.f - t) * (isNear ? 1.f : 0.6f) * Clamp01((11.f - d) / 3.f);
		float w = m_F.Measure(a.name);
		bool hostile = m_Sim.HostileToPlayer(i);
		m_F.DrawShadowed(sx - w * 0.5f, sy - 4.f, a.name, hostile ? 1.5f : 0.78f, hostile ? 0.36f : 0.75f,
						 hostile ? 0.30f : 0.68f, al);

		if (d < 6.5f)
		{
			const char* doing = (a.state == ST_DOWNED) ? "쓰러짐" : GoalName(a.goal);
			float w2 = m_F.Measure(doing);
			m_F.DrawShadowed(sx - w2 * 0.5f, sy - 24.f, doing, 0.50f, 0.56f, 0.52f, al * 0.85f);
		}
	}

	if (isNear) m_F.DrawShadowed(sx - 5.f, sy + 96.f, "E", 1.f, 0.88f, 0.52f, 1.f);

	// 혼잣말
	if (a.sayT > 0.f && d < 16.f)
	{
		float al = Clamp01(a.sayT / 0.5f) * (1.f - t);
		float w = m_F.Measure(a.say);
		float by = sy + 84.f + a.height * 6.f;
		m_R->Rect(sx, by + 7.f, w + 16.f, 24.f, 0.03f, 0.035f, 0.04f, 0.72f * al);
		m_F.DrawShadowed(sx - w * 0.5f, by + 14.f, a.say, 0.92f, 0.90f, 0.84f, al);
	}
}

void Game::DrawEnemy(int i)
{
	const Beast& b = m_Beasts.At(i);
	float sx, sy;
	ToScreen(b.x, b.y, &sx, &sy);

	float lr, lg, lb;
	LightAt(sx, sy + 12.f, &lr, &lg, &lb);
	float t = FogT(b.x, b.y);
	if (!DrawBeast3D(i))
	{
		CharSetFog(t, FOG_R, FOG_G, FOG_B);
		::DrawBeast(*m_R, sx, sy, b.vx, b.vy, b.walk, b.moving, b.kind, lr, lg, lb, m_Time);
		CharSetFog(0.f, 0.f, 0.f, 0.f);
	}

	if (b.hp < b.maxHp && b.maxHp > 0)
	{
		float w = 24.f, hk = (float)b.hp / (float)b.maxHp;
		if (hk < 0.f) hk = 0.f;

		m_R->Rect(sx, sy + 34.f, w + 2.f, 4.f, 0.02f, 0.02f, 0.02f, 0.8f * (1.f - t));
		m_R->Rect(sx - w * 0.5f + w * hk * 0.5f, sy + 34.f, w * hk, 2.6f, 0.86f, 0.22f, 0.18f, 1.f - t);
	}

	float d = sqrtf((b.x - m_PX) * (b.x - m_PX) + (b.y - m_PY) * (b.y - m_PY));

	if (d < 6.f)
	{
		const char* nm = BeastName(b.kind);
		float w = m_F.Measure(nm);
		m_F.DrawShadowed(sx - w * 0.5f, sy - 4.f, nm, 0.62f, 0.58f, 0.54f, (1.f - t) * 0.8f);
	}
}

void Game::DrawPlayer()
{
	if (m_Jailed) return;

	float sx, sy;
	ToScreen(m_PX, m_PY, &sx, &sy);
	float lr, lg, lb;
	LightAt(sx, sy + 20.f, &lr, &lg, &lb);
	CharSetFog(0.f, 0.f, 0.f, 0.f);

	const HumanLook* lookP = (m_FishState == FS_NONE) ? &m_PlayerLook : (m_HasRod ? &m_PlayerLookFish : &m_PlayerLookBare);

	// 농사 동작 중에는 괭이·물뿌리개를 든다 (파츠가 없으면 창을 든 채로)
	if (m_FarmT > 0.f && m_FarmTool == 1 && m_HoePart >= 0) lookP = &m_PlayerLookHoe;
	if (m_FarmT > 0.f && m_FarmTool == 2 && m_CanPart >= 0) lookP = &m_PlayerLookCan;
	if (m_FarmT > 0.f && m_FarmTool == 3) lookP = &m_PlayerLookBare;

	const HumanLook& look = *lookP;

	// 낚시·밧줄·창 — 전용 클립이 있으면 그것으로
	m_PlayerAnim.force = -1;
	m_PlayerAnim.forceRate = 1.f;

	if (m_FishState == FS_CAST)
		m_PlayerAnim.force = m_PClip[PC_CAST];
	else if (m_FishState == FS_REEL)
	{
		m_PlayerAnim.force = m_PClip[PC_REEL];
		m_PlayerAnim.forceRate = m_Keys['r'] ? 1.4f : 0.5f;
	}
	else if (m_FishState == FS_LIFT || m_FishState == FS_CAUGHT)
		m_PlayerAnim.force = m_PClip[PC_LIFT];	 // 치켜든 마지막 자세를 그대로 둔다
	else if (m_FishState != FS_NONE)
		m_PlayerAnim.force = m_PClip[PC_HOLD];
	else if (m_RopeT > 0.f)
		m_PlayerAnim.force = m_PClip[PC_ROPE];
	else if (m_FarmT > 0.f)
		m_PlayerAnim.force = (m_FarmClip >= 0) ? m_FarmClip : m_FarmFallback;
	else if (m_Moving && m_HClipDrag >= 0 && m_Mode == MODE_TUTORIAL && m_Sim.BoundCount() > 0)
		m_PlayerAnim.force = m_HClipDrag;	// 묶은 사람을 끌고 걷는다
	else if (m_ThrustT > 0.f && m_PClip[PC_SPEAR] >= 0)
	{
		m_PlayerAnim.force = m_PClip[PC_SPEAR];
		m_PlayerAnim.forceRate = m_PlayerAnim.attackRate;
	}

	Renderer::SkinDraw pd;
	m_RodTipOK = false;

	if (!DrawHuman3D(look, m_PlayerAnim, m_PX, m_PY, m_FaceX, m_FaceY, &pd))
		DrawHuman(*m_R, sx, sy, m_FaceX, m_FaceY, m_Walk, m_Moving, m_PlayerStyle, lr, lg, lb, m_Time);
	else if (m_FishState != FS_NONE && m_HasRod)
	{
		// 낚싯대 끝 — weapon_fishing_rod.glb 의 끝 꼭짓점 (바인드 자세, glTF 미터). 길이 1.9m
		static const float ROD_TIP[3] = { -0.2525f, 0.82f, 1.925f };
		float w[3];
		if (m_R->SkinPoint(pd, m_RodBone, ROD_TIP, w))
		{
			m_RodTipOK = true;
			m_RodTipX = w[0];
			m_RodTipY = w[1];
			m_RodTipZ = w[2];
		}
	}

	DrawFishRod(sx, sy);

	// 창끝 궤적 — 명중 순간 앞으로 뻗는 빛줄기
	if (m_ThrustT > 0.f && fabsf(m_ThrustT - m_ThrustHitAt) < 0.09f)
	{
		float k = 1.f - fabsf(m_ThrustT - m_ThrustHitAt) / 0.09f;
		float ux = (m_ThrustX - m_ThrustY) * 32.f, uy = -(m_ThrustX + m_ThrustY) * 16.f;
		float hx = sx + ux * 0.25f, hy = sy + 20.f + uy * 0.25f;
		float tx = sx + ux * 1.9f, ty = sy + 18.f + uy * 1.9f;
		float dx = tx - hx, dy = ty - hy, l = sqrtf(dx * dx + dy * dy) + 0.001f;
		float nx = -dy / l * 1.6f, ny = dx / l * 1.6f;
		m_R->Quad(hx + nx, hy + ny, tx, ty, tx, ty, hx - nx, hy - ny, 1.6f, 1.4f, 1.0f, 0.55f * k);
	}
}

/* ---------- 3D 사람 ---------- */

// 슬롯마다 하나씩 — 직책이 정하는 것(순찰병 투구·창 …)을 먼저, 나머지는 씨앗으로 고른다.
// 파츠 이름은 Resource/Characters/Humanoid/humanoid_parts.json
void Game::BuildHumanLook(const Agent* a, const CharStyle& st, unsigned int seed, HumanLook* out)
{
	HumanLook& L = *out;
	L.n = 0;

	for (int k = 0; k < 10; ++k)
		for (int c = 0; c < 4; ++c) L.tint[k][c] = 0.f;

	if (m_HumanSet < 0) return;

	unsigned int h = seed * 2654435761u + 17u;
	auto pick = [&](int n) {
		h = h * 1664525u + 1013904223u;
		return (int)((h >> 16) % (unsigned int)n);
	};

	const char* HEAD[3] = { "head_01", "head_02", "head_03" };
	const char* FACE[3] = { "face_01", "face_02", "face_03" };
	const char* HAIR[3] = { "hair_01", "hair_02", "hair_03" };
	const char* TORSO[3] = { "torso_01", "torso_02", "torso_03" };
	const char* ARMS[3] = { "arms_01", "arms_02", "arms_03" };
	const char* HANDS[2] = { "hands_01", "hands_02" };
	const char* LEGS[2] = { "legs_01", "legs_02" };
	const char* FEET[3] = { "feet_01", "feet_02", "feet_04" };

	const char* head = HEAD[pick(3)];
	const char* face = FACE[pick(3)];
	const char* hair = HAIR[pick(3)];
	const char* hat = 0;
	const char* torso = TORSO[pick(3)];
	const char* arms = ARMS[pick(3)];
	const char* hands = HANDS[pick(2)];
	const char* legs = LEGS[pick(2)];
	const char* feet = FEET[pick(3)];
	const char* back = 0;
	const char* weapon = 0;
	const char* offhand = 0;

	// 옛 그림의 모자 표시를 그대로 따른다 — 1 두건 2 챙모자 3 후드
	if (st.hat == 1 || st.hat == 3) hat = "hat_01";
	if (st.hat == 2) hat = "hat_02";

	int role = a ? a->role : -1;

	switch (role)
	{
	case ROLE_GUARD:
		hat = "hat_03";
		torso = "torso_04";
		arms = "arms_04";
		hands = "hands_03";
		legs = "legs_03";
		feet = "feet_03";
		weapon = "weapon_spear";
		offhand = "shield_02";
		break;
	case ROLE_JAILER:
		hat = "hat_03";
		torso = "torso_04";
		arms = "arms_04";
		legs = "legs_03";
		feet = "feet_03";
		weapon = "weapon_hammer";
		offhand = "lantern_L";
		break;
	case ROLE_HUNTER:
		back = "back_03";
		weapon = "weapon_spear";
		break;
	case ROLE_SMITH:
	case ROLE_MINER:
		weapon = "weapon_hammer";
		break;
	case ROLE_WOODSMAN:
		weapon = "weapon_axe";
		break;
	case ROLE_PRIEST:
		hat = "hat_01";
		torso = "torso_02";
		weapon = "weapon_staff";
		break;
	case ROLE_ELDER:
		face = "face_03";
		back = "back_02";
		weapon = "weapon_staff";
		break;
	case ROLE_CRONE:
		hat = "hat_01";
		weapon = "weapon_staff";
		break;
	case ROLE_WANDERER:
		hat = "hat_01";
		face = "face_04";	 // 빛나는 눈과 흉터 — 값을 치르지 않은 사람
		back = "back_02";
		weapon = "weapon_torch";
		break;
	case ROLE_PEDDLER:
		back = "back_02";
		break;
	case ROLE_FISHER:
	case ROLE_FARMER:
	case ROLE_SHEPHERD:
		if (!hat) hat = "hat_02";
		break;
	default:
		break;
	}

	if (a && a->age == AGE_ELDER && role != ROLE_GUARD) face = "face_03";
	if (a && a->age == AGE_CHILD)
	{
		weapon = 0;
		offhand = 0;
		back = 0;
		face = "face_01";
	}

	// 플레이어 — 창을 든 길손. 망토를 두른다. 손에 드는 것(창·낚싯대)은 BuildNpcStyles 가 붙인다
	if (!a)
	{
		head = "head_01";
		face = "face_01";
		hair = "hair_01";
		hat = "hat_01";
		torso = "torso_03";
		arms = "arms_03";
		hands = "hands_02";
		legs = "legs_01";
		feet = "feet_02";
		back = "back_01";
		weapon = 0;
	}

	// 후드·투구는 머리카락을 덮는다 (humanoid_parts.json 의 hides)
	if (hat && (strcmp(hat, "hat_01") == 0 || strcmp(hat, "hat_03") == 0)) hair = 0;

	const char* list[12] = { head, face, hair, hat, torso, arms, hands, legs, feet, back, weapon, offhand };

	for (int i = 0; i < 12; ++i)
	{
		if (!list[i]) continue;

		int p = m_R->FindSkinPart(m_HumanSet, list[i]);
		if (p >= 0 && L.n < 16) L.parts[L.n++] = p;
	}

	// 틴트 — 옛 그림과 같은 색. 슬롯 1 피부 2 머리 3 옷 4 단 5 포인트 (export_engine.py TINT_SLOTS)
	auto set = [&](int slot, const float* c) {
		L.tint[slot][0] = c[0];
		L.tint[slot][1] = c[1];
		L.tint[slot][2] = c[2];
		L.tint[slot][3] = 1.f;
	};

	set(1, st.skin);
	set(2, st.hair);
	set(3, st.cloth);
	set(4, st.cloak);
	set(5, st.accent);

	// 키 — 1.75m 모델을 옛 그림 크기(약 37px)에 맞춘다. 체격은 옆으로만 퍼진다
	static const float WIDTH[4] = { 0.88f, 1.f, 1.12f, 1.24f };
	L.scale = 1.3f * st.height;
	L.width = WIDTH[(st.build >= 0 && st.build < 4) ? st.build : 1];
}

// 짐승 — 종(species)의 파츠와 털빛 그대로. 달리기·걷기·대기·물기
bool Game::DrawBeast3D(int i)
{
	if (i < 0 || i >= Beasts::MAX_BEASTS) return false;

	const Beast& b = m_Beasts.At(i);
	int k = (b.kind >= 0 && b.kind < BK_COUNT) ? b.kind : 0;
	int set = m_BeastSet[k];
	int spi = m_BeastSpecies[k];

	// 깊은 유적의 사슴은 빛나는 눈의 속 빈 사슴이다
	if (m_Mode != MODE_TUTORIAL && k == BK_DEER && m_HollowSpecies >= 0) spi = m_HollowSpecies;

	const Renderer::SkinSpecies* sp = m_R->Species(set, spi);
	if (!sp) return false;

	int fam = (k == BK_DEER) ? 1 : (k == BK_PANTHER ? 2 : 0);
	AnimState& an = m_BeastAnim[i];

	// 방금 물었다 — 공격 대기 시간이 다시 늘어난 순간
	if (b.atkCd > an.lastCd + 0.2f) an.attack = 0.8f;
	an.lastCd = b.atkCd;

	if (b.moving && (fabsf(b.vx) + fabsf(b.vy)) > 0.01f) an.yaw = atan2f(-b.vx, b.vy);

	Renderer::SkinDraw d;
	float scale = 1.3f * sp->scale;
	PlaySkin(set, m_BClip[fam], scale, an, b.x, b.y, &d);

	d.partN = sp->partN;
	for (int p = 0; p < sp->partN; ++p) d.parts[p] = sp->parts[p];
	for (int t = 0; t < 10; ++t)
		for (int c = 0; c < 4; ++c) d.tint[t][c] = sp->tint[t][c];

	d.yaw = an.yaw;
	d.scale = scale;
	d.width = 1.f;

	// 맞은 순간 하얗게 번쩍인다
	if (b.hurt > 0.f)
	{
		d.addR += 0.5f;
		d.addG += 0.45f;
		d.addB += 0.4f;
	}

	m_R->DrawSkinned(d);
	return true;
}

// 실제 이동 속도로 클립을 고르고 재생한다. 사람과 짐승이 같이 쓴다
void Game::PlaySkin(int set, const int* clips, float scale, AnimState& an, float x, float y, Renderer::SkinDraw* d)
{
	float dt = m_FrameDt;

	if (!an.init)
	{
		an.lastX = x;
		an.lastY = y;
		an.init = true;
	}

	float mv = sqrtf((x - an.lastX) * (x - an.lastX) + (y - an.lastY) * (y - an.lastY));
	an.lastX = x;
	an.lastY = y;

	float sp = (dt > 0.0001f) ? mv / dt : 0.f;
	if (mv > 3.f) sp = 0.f;	  // 순간이동 (감옥, 집에서 나옴, 다시 태어남)
	an.speed += (sp - an.speed) * 0.25f;

	// 걷기 클립은 1.3~1.4m/s, 달리기는 4.5~9m/s 기준이다. 1타일 = 2m, 모델 배율만큼 보폭이 크다
	float metres = an.speed * 2.f;
	int want = HC_IDLE;
	float rate = 1.f;

	if (an.attack > 0.f) an.attack -= dt;

	// 공격 동작은 서 있을 때만 — 달리면서 쏘거나 물면 다리는 계속 달린다
	if (an.attack > 0.f && metres < 3.f)
	{
		want = HC_ATTACK;
		rate = an.attackRate;
	}
	else if (metres > 5.5f)
	{
		want = HC_RUN;
		rate = metres / (4.5f * scale);
	}
	else if (metres > 0.3f)
	{
		want = HC_WALK;
		rate = metres / (1.4f * scale) * 0.55f;	  // 마을 사람·짐승 걸음이 빨라 보폭을 조금 크게
	}

	if (rate < 0.6f) rate = 0.6f;
	if (rate > 2.2f) rate = 2.2f;

	int clip = clips[want] >= 0 ? clips[want] : clips[HC_IDLE];

	if (an.force >= 0)
	{
		clip = an.force;
		rate = an.forceRate;
	}

	if (clip != an.clip)
	{
		an.prev = an.clip;
		an.prevT = an.t;
		an.blend = (an.prev >= 0) ? 1.f : 0.f;
		an.clip = clip;
		an.t = 0.f;
	}

	an.t += dt * rate;
	an.prevT += dt;
	an.blend -= dt / 0.18f;
	if (an.blend < 0.f) an.blend = 0.f;

	d->set = set;
	d->clipA = an.clip;
	d->tA = an.t;
	d->clipB = an.prev;
	d->tB = an.prevT;
	d->blend = an.blend;
	d->x = x;
	d->y = y;
	d->z = 0.f;

	float sx, sy;
	ToScreen(x, y, &sx, &sy);
	MeshTint(x, y, sx, sy, &d->mul, &d->addR, &d->addG, &d->addB);
	d->alpha = 1.f;
}

bool Game::DrawHuman3D(const HumanLook& look, AnimState& an, float x, float y, float dirX, float dirY,
					   Renderer::SkinDraw* outD)
{
	if (m_HumanSet < 0 || look.n == 0 || m_HClip[HC_IDLE] < 0) return false;

	Renderer::SkinDraw d;
	PlaySkin(m_HumanSet, m_HClip, look.scale, an, x, y, &d);

	d.partN = look.n;
	for (int i = 0; i < look.n; ++i) d.parts[i] = look.parts[i];

	// 모델의 앞은 엔진 +y — (dirX, dirY) 를 보도록 돌린다
	float l = sqrtf(dirX * dirX + dirY * dirY);
	d.yaw = (l > 0.001f) ? atan2f(-dirX / l, dirY / l) : 0.f;

	d.scale = look.scale;
	d.width = look.width;

	for (int k = 0; k < 10; ++k)
		for (int c = 0; c < 4; ++c) d.tint[k][c] = look.tint[k][c];

	m_R->DrawSkinned(d);
	if (outD) *outD = d;
	return true;
}

/* ---------- 이펙트 ---------- */

void Game::DrawPuffs()
{
	for (int i = 0; i < 32; ++i)
	{
		if (m_Puffs[i].life <= 0.f) continue;
		float k = m_Puffs[i].t / m_Puffs[i].life;
		float sx, sy;
		ToScreen(m_Puffs[i].x, m_Puffs[i].y, &sx, &sy);
		if (m_Puffs[i].type == 0)
			m_R->Ellipse(sx, sy + 2.f + k * 5.f, 4.f + k * 9.f, 2.f + k * 4.5f, 9, 0.34f, 0.31f, 0.26f,
						 (1.f - k) * 0.22f);
		else
		{
			float rr = 4.f + k * 26.f;
			m_R->Ellipse(sx, sy, rr, rr * 0.5f, 14, 0.42f, 0.52f, 0.58f, (1.f - k) * 0.16f);
			m_R->Ellipse(sx, sy, rr * 0.72f, rr * 0.36f, 12, 0.05f, 0.09f, 0.13f, (1.f - k) * 0.10f);
		}
	}
}

void Game::DrawMotes()
{
	// 먼지는 화면 좌표로 떠다닌다 — 확대해도 화면 전체에 퍼지도록 되돌린다
	float iz = 1.f / m_Zoom;

	for (int i = 0; i < 190; ++i)
		m_R->Rect(m_Motes[i].x * iz, m_Motes[i].y * iz, m_Motes[i].s * 1.6f * iz, m_Motes[i].s * 1.6f * iz, 0.66f,
				  0.72f, 0.70f, m_Motes[i].a);

	DrawRain();
	DrawSky();
}

/* ---------- HUD ---------- */

void Game::DrawHud()
{
	m_R->SetQueue(RQ_UI);

	float hw = m_W * 0.5f, hh = m_H * 0.5f;
	char buf[256];

	if (m_Mode == MODE_LEVEL1)
	{
		DrawVitals();

		sprintf_s(buf, "남은 적 %d     처치 %d     %.0f FPS     드로우콜 %d",
				  m_Beasts.AliveCount(), m_Stats.kills, m_Fps, m_R->DrawCalls());
		m_F.DrawShadowed(-hw + 22.f, hh - 22.f, buf, 0.78f, 0.74f, 0.66f);

		m_F.DrawShadowed(-hw + 22.f, -hh + 30.f,
						 "WASD 이동   Shift 달리기   Space 회피   J 창(누르고 있기)   E 상호작용   C 능력   R 낚시   L 수첩   [ ] 확대", 0.44f,
						 0.48f, 0.46f);

		DrawStoryPanel();

		DrawFishHud();
		if (m_StatOpen) DrawStatPanel();
		if (m_FishOpen) DrawFishPanel();

		if (m_Cleared)
		{
			m_R->Rect(0.f, 0.f, (float)m_W, (float)m_H, 0.f, 0.f, 0.f, 0.62f);
			m_FB.DrawShadowed(-92.f, 92.f, "레벨 1 완료", 2.4f, 2.2f, 1.8f);

			sprintf_s(buf, "레벨 %d        경험치 %d / %d", m_Stats.level, m_Stats.xp, m_Stats.xpNext);
			m_F.DrawShadowed(-220.f, 40.f, buf, 1.3f, 1.25f, 1.15f);

			sprintf_s(buf, "처치 %d        동전 %d        장부 조각 %d", m_Stats.kills, m_Stats.coins,
					  m_Stats.shards);
			m_F.DrawShadowed(-220.f, 10.f, buf, 1.1f, 1.05f, 0.98f);

			sprintf_s(buf, "힘 %d   민첩 %d   체력 %d   (남은 포인트 %d)", m_Stats.str, m_Stats.agi,
					  m_Stats.vit, m_Stats.points);
			m_F.DrawShadowed(-220.f, -20.f, buf, 1.0f, 0.98f, 0.92f);

			m_F.DrawShadowed(-220.f, -64.f, "C 로 남은 포인트를 쓰고, 창의 X 로 종료한다.", 0.7f, 0.72f, 0.70f);
		}

		if (m_ToastTimer > 0.f)
		{
			float a = m_ToastTimer > 1.f ? 1.f : m_ToastTimer;
			float w = m_F.Measure(m_Toast);
			m_R->Rect(0.f, hh - 98.f, w + 44.f, 40.f, 0.026f, 0.034f, 0.038f, 0.82f * a);
			m_F.DrawShadowed(-w * 0.5f, hh - 88.f, m_Toast, 0.86f, 0.80f, 0.70f, a);
		}

		return;
	}

	m_R->Rect(-hw + 176.f, hh - 58.f, 340.f, 92.f, 0.026f, 0.034f, 0.038f, 0.60f);
	m_R->Rect(-hw + 176.f, hh - 104.f, 340.f, 1.4f, 0.44f, 0.16f, 0.12f, 0.85f);
	sprintf_s(buf, "%s", StoryChapterName());
	m_F.DrawShadowed(-hw + 22.f, hh - 20.f, buf, 0.88f, 0.82f, 0.72f);
	sprintf_s(buf, "장부 조각 %d        %02d:%02d        %.0f FPS", m_Fragments, (int)m_Elapsed / 60,
			  (int)m_Elapsed % 60, m_Fps);
	m_F.DrawShadowed(-hw + 22.f, hh - 46.f, buf, 0.56f, 0.58f, 0.55f);
	DrawVillageInfo();
	DrawLawHud();

	// 글자는 도형보다 나중에 한꺼번에 그려진다. 대화창 뒤에 숨길 수 없으니 대화 중에는 아예 그리지 않는다.
	if (m_State != GS_DIALOG) DrawVitals();

	if (m_State != GS_DIALOG) DrawFishHud();
	if (m_State != GS_DIALOG) DrawPetHud();
	if (m_StatOpen) DrawStatPanel();
	if (m_FishOpen) DrawFishPanel();
	if (m_FarmOpen) DrawFarmPanel();
	if (m_ShopAgent >= 0) DrawShopPanel();
	if (m_BoardOpen >= 0) DrawBoardPanel();
	if (m_CookOpen) DrawCookPanel();
	if (m_FestOpen >= 0) DrawFestPanel();
	if (m_DealOpen) DrawDealPanel();
	if (m_Inspect) DrawInspector();

	DrawStoryPanel();

	m_F.DrawShadowed(-hw + 22.f, -hh + 36.f,
					 "WASD 이동  Shift 달리기  Space 회피  J 창(누르고 있기)  Q 밧줄  F 주민 공격  E 대화  R 낚시  L 수첩  N 주민 정보  T 배속  M 모니터  Tab 장부  C 능력",
					 0.44f, 0.48f, 0.46f);
	m_F.DrawShadowed(-hw + 22.f, -hh + 16.f, "G 농사(일구기·심기·물 주기·거두기·열매 따기·물 긷기)  H 먹기  B 농사 수첩  V 요리(모닥불·여관)", 0.44f, 0.48f,
					 0.46f);

	if (m_ToastTimer > 0.f && m_State != GS_DIALOG)
	{
		float a = m_ToastTimer > 1.f ? 1.f : m_ToastTimer;
		float w = m_F.Measure(m_Toast);
		m_R->Rect(0.f, hh - 98.f, w + 44.f, 40.f, 0.026f, 0.034f, 0.038f, 0.82f * a);
		m_R->Rect(0.f, hh - 118.f, w + 44.f, 1.4f, 0.46f, 0.16f, 0.12f, a);
		m_F.DrawShadowed(-w * 0.5f, hh - 88.f, m_Toast, 0.86f, 0.80f, 0.70f, a);
	}

	if (m_State == GS_DIALOG)
	{
		float bw = (float)m_W - 160.f, bh = 120.f, cy = -hh + 98.f;
		m_R->Rect(0.f, cy, bw, bh, 0.022f, 0.030f, 0.034f, 0.95f);
		m_R->Rect(0.f, cy + bh * 0.5f, bw, 2.f, 0.50f, 0.17f, 0.12f, 1.f);
		m_R->Rect(0.f, cy - bh * 0.5f, bw, 1.f, 0.20f, 0.22f, 0.22f, 1.f);
		const char* who = m_StoryDialog ? m_DialogWho : m_Sim.At(m_TalkingTo).name;
		m_FB.DrawShadowed(-bw * 0.5f + 26.f, cy + bh * 0.5f - 14.f, who, 0.86f, 0.46f, 0.34f);
		m_F.DrawShadowed(-bw * 0.5f + 26.f, cy + 16.f, m_Lines[m_LineIdx], 0.90f, 0.88f, 0.82f);
		if (m_StoryDialog && m_ChoiceId != CHOICE_NONE && m_LineIdx >= m_LineCount - 1)
			sprintf_s(buf, "%d / %d      [1~3] 고르기", m_LineIdx + 1, m_LineCount);
		else
			sprintf_s(buf, "%d / %d      [E] 계속", m_LineIdx + 1, m_LineCount);
		float w = m_F.Measure(buf);
		m_F.DrawShadowed(bw * 0.5f - 26.f - w, cy - bh * 0.5f + 28.f, buf, 0.48f, 0.50f, 0.48f);
	}

	if (m_LedgerOpen)
	{
		m_R->Rect(0.f, 0.f, 640.f, 286.f, 0.024f, 0.032f, 0.036f, 0.96f);
		m_R->Rect(0.f, 106.f, 640.f, 2.f, 0.50f, 0.17f, 0.12f, 1.f);
		m_FB.DrawShadowed(-296.f, 132.f, "장부  ·  미납 항목", 0.86f, 0.48f, 0.36f);
		for (int i = 0; i < 3; ++i)
			m_F.DrawShadowed(
				-296.f, 72.f - i * 30.f, m_Recorded[i] ? RECORD_SHORT[i] : "----  아직 기입되지 않음",
				m_Recorded[i] ? 0.84f : 0.34f, m_Recorded[i] ? 0.80f : 0.36f, m_Recorded[i] ? 0.72f : 0.35f);
		sprintf_s(buf, "들에서 주운 장부 조각 : %d / %d", m_Fragments, FIELD_RECORD_COUNT);
		m_F.DrawShadowed(-296.f, -38.f, buf, 0.62f, 0.64f, 0.60f);
		m_F.DrawShadowed(-296.f, -74.f,
						 m_RecordCount >= 3 ? "광장의 촌장에게 보고하라." : "무엇이 빠졌는지 찾아라.", 0.58f,
						 0.60f, 0.58f);
	sprintf_s(buf, "%.0f FPS   청크 %d   드로우콜 %d   액터 %d/%d   정점 %d", m_Fps,
			  m_World.LoadedChunks(), m_R->DrawCalls(), m_Scene.DrawnCount(), m_Scene.ActorCount(),
			  m_R->LastVertexCount());
		m_F.DrawShadowed(-296.f, -112.f, buf, 0.30f, 0.33f, 0.32f);
	}
}

/* ---------- 렌더 ---------- */

void Game::Render()
{
	Profiler& P = Profiler::Get();
	P.Begin(PROF_RENDER);

	m_R->BeginFrame(0.028f, 0.042f, 0.056f);
	m_R->SetCamera(m_CamSX, m_CamSY, m_CamWX + m_CamWY);
	m_R->SetZoom(m_Zoom);
	++m_Frame;

	{
		PROFILE_SCOPE(PROF_R_VISRANGE);
		ComputeVisibleRange();
	}

	P.SetCount(CNT_TILES_IN_RANGE, (double)((m_MaxX - m_MinX + 1) * (m_MaxY - m_MinY + 1)));
	P.SetCount(CNT_LIGHTS_ACTIVE, m_LightCount);
	P.SetCount(CNT_PROP_ACTORS, (double)m_ChunkActors.size());

	DrawContext ctx;
	ctx.r = m_R;
	ctx.game = this;
	ctx.meshes = &m_Meshes;
	ctx.camSX = m_CamSX;
	ctx.camSY = m_CamSY;
	ctx.cullX = m_CullX;
	ctx.cullY = m_CullY;
	ctx.time = m_Time;

	// 배치된 모든 것은 씬 그래프가 훑으며 그린다
	m_Scene.Draw(ctx);

	{
		PROFILE_SCOPE(PROF_R_HUD);
		DrawTexts();
		if (m_State != GS_END) DrawHud();

		DrawStoryOverlay();
	}

	m_R->EndFrame();

	P.End(PROF_RENDER);
	P.EndFrame();

	LogDrawCalls();

	if (m_DumpNext)
	{
		m_DumpNext = false;
		P.DumpReport();
	}
}

/* ---------- 가시 범위와 광원 ---------- */

void Game::ComputeVisibleRange()
{
	// 확대한 만큼 월드가 덜 보인다
	float vw = m_W * 0.5f / m_Zoom, vh = m_H * 0.5f / m_Zoom;

	m_CullX = vw + Iso::TILE_W;
	m_CullY = vh + Iso::TILE_H * 4.f;

	float hw = vw + Iso::TILE_W * 2.f;
	float hh = vh + Iso::TILE_H * 6.f;
	float ccx[4] = { -hw, hw, -hw, hw };
	float ccy[4] = { -hh, -hh, hh, hh };

	m_MinX = 1 << 29;
	m_MaxX = -(1 << 29);
	m_MinY = 1 << 29;
	m_MaxY = -(1 << 29);

	for (int i = 0; i < 4; ++i)
	{
		float wx, wy;
		Iso::ScreenToWorld(ccx[i] + m_CamSX, ccy[i] + m_CamSY, &wx, &wy);

		int ix = (int)floorf(wx);
		int iy = (int)floorf(wy);
		if (ix - 1 < m_MinX) m_MinX = ix - 1;
		if (ix + 2 > m_MaxX) m_MaxX = ix + 2;
		if (iy - 1 < m_MinY) m_MinY = iy - 1;
		if (iy + 2 > m_MaxY) m_MaxY = iy + 2;
	}

	m_TCX0 = m_MinX - 1;
	m_TCY0 = m_MinY - 1;

	// 화면 안의 등불·창문만 광원으로 삼는다
	m_LightCount = 0;

	for (int ty = m_MinY; ty <= m_MaxY && m_LightCount < 64; ++ty)
	{
		for (int tx = m_MinX; tx <= m_MaxX && m_LightCount < 64; ++tx)
		{
			float sx, sy;
			ToScreen((float)tx, (float)ty, &sx, &sy);
			if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

			unsigned char o = MapO(tx, ty);
			if (o != O_LAMP && o != O_HOUSE && o != O_RUIN) continue;

			// 집은 2x2 타일이다. 타일마다 빛을 두면 한 집에 빛이 넷 겹치고, 64개 한도도 집이 다 먹는다.
			// 최소 꼭짓점 타일에서만 하나를 둔다.
			if (o == O_HOUSE && (MapO(tx - 1, ty) == O_HOUSE || MapO(tx, ty - 1) == O_HOUSE)) continue;

			Light& L = m_Lights[m_LightCount++];
			L.sx = sx + (o == O_LAMP ? 8.f : 0.f);
			L.sy = sy + (o == O_LAMP ? 50.f : 16.f);

			// 창문 빛은 집 몸통이 아니라 집 앞마당에 떨어뜨린다 — 집 자신이 하얗게 뜨지 않도록
			if (o == O_HOUSE)
			{
				ToScreen(tx + 1.8f, ty + 1.8f, &L.sx, &L.sy);
				L.sy += 4.f;
			}

			if (o == O_RUIN)
			{
				L.r = 0.20f;
				L.g = 0.055f;
				L.b = 0.045f;
				L.str = 0.55f;
			}
			else
			{
				L.r = 0.40f;
				L.g = 0.25f;
				L.b = 0.095f;
				L.str = (o == O_LAMP) ? 1.20f : 0.38f;
			}
		}
	}
}

/* ---------- 액터가 부르는 그리기 ---------- */

void Game::DrawTerrainPass()
{
	m_R->SetQueue(RQ_GROUND);

	CacheGround();

	// 지면 셰이더가 있으면 땅은 한 번에 — 물만 예전처럼 등고선으로 덮는다
	bool shader = m_R->HasTerrain();
	if (shader) DrawTerrainShader();

	int drawn = 0;

	for (int ty = m_MinY; ty <= m_MaxY; ++ty)
	{
		for (int tx = m_MinX; tx <= m_MaxX; ++tx)
		{
			float sx, sy;
			ToScreen((float)tx, (float)ty, &sx, &sy);
			if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

			// 셰이더 땅에서는 물 둘레만 따로 그린다 — 물이 없는 칸은 빛 계산도 건너뛴다
			if (shader && !NearWater(tx, ty)) continue;

			float lr, lg, lb;
			LightAt(sx, sy, &lr, &lg, &lb);

			if (shader)
				DrawGroundLayer(GLY_WATER, tx, ty, sx, sy, lr, lg, lb);
			else
				DrawGround(tx, ty, sx, sy, lr, lg, lb);
			++drawn;
		}
	}

	for (int ty = m_MinY; ty <= m_MaxY; ++ty)
	{
		for (int tx = m_MinX; tx <= m_MaxX; ++tx)
		{
			float sx, sy;
			ToScreen((float)tx, (float)ty, &sx, &sy);
			if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

			DrawGroundDetail(tx, ty, sx, sy);
		}
	}

	Profiler::Get().SetCount(CNT_TILES_DRAWN, drawn);

	// 이후 제출은 전부 본 큐로
	m_R->SetQueue(RQ_MAIN);
}

void Game::DrawDecalPass()
{
	for (int ty = m_MinY; ty <= m_MaxY; ++ty)
	{
		for (int tx = m_MinX; tx <= m_MaxX; ++tx)
		{
			float sx, sy;
			ToScreen((float)tx, (float)ty, &sx, &sy);
			if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

			DrawShadow(tx, ty, sx, sy);
		}
	}

	for (int i = 0; m_Mode == MODE_TUTORIAL && i < m_Sim.Count(); ++i)
	{
		if (!m_Sim.Visible(i)) continue;

		const Agent& a = m_Sim.At(i);
		float sx, sy;
		ToScreen(a.x, a.y, &sx, &sy);
		if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

		m_R->SoftShadow(sx + 5.f, sy - 1.f, 8.5f * a.height, 4.2f, (1.f - FogT(a.x, a.y)));
	}

	for (int i = 0; i < m_Beasts.Count(); ++i)
	{
		const Beast& b = m_Beasts.At(i);
		if (!b.alive) continue;

		float sx, sy;
		ToScreen(b.x, b.y, &sx, &sy);
		if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) continue;

		m_R->SoftShadow(sx + 5.f, sy - 1.f, 11.f, 4.6f, (1.f - FogT(b.x, b.y)) * 0.9f);
	}

	float px, py;
	ToScreen(m_PX, m_PY, &px, &py);
	if (!m_Jailed) m_R->SoftShadow(px + 5.f, py - 1.f, 9.f, 4.4f, 1.f);

	DrawPuffs();
	DrawFishWater();
	DrawPuddles();
	DrawSeasonGround();
	DrawFarm();
	DrawFestival();
	DrawBounty();
	DrawCook();
	DrawMerchant();
	DrawPets();
	DrawStoryMarkers();
	DrawLawMarkers();
}

void Game::DrawObjectAt(int tx, int ty)
{
	float sx, sy;
	ToScreen((float)tx, (float)ty, &sx, &sy);
	DrawObject(tx, ty, sx, sy);
}

void Game::DrawItemAt(int index)
{
	if (index < 0 || index >= (int)m_Items.size()) return;

	DrawItem(m_Items[index]);
}

/* ---------- 액터가 묻는 상태 ---------- */

float Game::FogAt(float wx, float wy)
{
	return FogT(wx, wy);
}

void Game::PlayerPos(float* x, float* y) const
{
	*x = m_PX;
	*y = m_PY;
}

void Game::NpcPos(int i, float* x, float* y) const
{
	const Agent& a = m_Sim.At(i);
	*x = a.x;
	*y = a.y;
}

bool Game::NpcVisible(int i) const
{
	return m_Mode == MODE_TUTORIAL && m_Sim.Visible(i);
}

void Game::EnemyPos(int i, float* x, float* y) const
{
	const Beast& b = m_Beasts.At(i);
	*x = b.x;
	*y = b.y;
}

bool Game::EnemyVisible(int i) const
{
	return m_Beasts.At(i).alive;
}

bool Game::ItemPos(int i, float* x, float* y) const
{
	if (i < 0 || i >= (int)m_Items.size() || !m_Items[i].alive) return false;

	*x = m_Items[i].x;
	*y = m_Items[i].y;
	return true;
}

/* ---------- 지형 접근 ---------- */

unsigned char Game::MapG(int x, int y)
{
	return (m_Mode == MODE_TUTORIAL) ? m_World.G(x, y) : m_Level.G(x, y);
}

unsigned char Game::MapO(int x, int y)
{
	return (m_Mode == MODE_TUTORIAL) ? m_World.O(x, y) : m_Level.O(x, y);
}

unsigned char Game::MapV(int x, int y)
{
	return (m_Mode == MODE_TUTORIAL) ? m_World.V(x, y) : m_Level.V(x, y);
}

bool Game::MapBlocked(int x, int y)
{
	return (m_Mode == MODE_TUTORIAL) ? m_World.Blocked(x, y) : m_Level.Blocked(x, y);
}

bool Game::LevelBlockedCb(void* ctx, int x, int y)
{
	return ((Game*)ctx)->m_Level.Blocked(x, y);
}

/* ---------- 레벨 진입 ---------- */

void Game::EnterLevel1()
{
	m_Mode = MODE_LEVEL1;
	m_Monitor.PushHello();

	unsigned int seed = (unsigned int)(m_Time * 1000.f) ^ 0x9E3779B9u;
	m_Level.Generate(seed);

	m_PX = m_Level.SpawnX() + 0.5f;
	m_PY = m_Level.SpawnY() + 0.5f;
	m_CamWX = m_PX;
	m_CamWY = m_PY;

	m_Beasts.InitLevel(m_Level.Spawns(), seed + 17u);

	m_Items.clear();
	const std::vector<SpawnPoint>& sp = m_Level.Spawns();

	for (size_t i = 0; i < sp.size(); ++i)
	{
		if (sp[i].tag == 1)
		{
			int kind = (i % 3 == 0) ? IT_POTION : ((i % 3 == 1) ? IT_COIN : IT_SHARD);
			AddItem(sp[i].x + 0.5f, sp[i].y + 0.5f, kind, false);
		}
		else if (sp[i].tag == 2)
		{
			AddItem(sp[i].x + 0.5f, sp[i].y + 0.5f, IT_CHEST, false);
		}
	}

	m_Cleared = false;
	m_ClearTimer = 0.f;
	m_State = GS_PLAY;
	m_LedgerOpen = false;

	BuildScene();

	if (m_R) m_R->SetFade(0.f);

	char buf[160];
	sprintf_s(buf, "첫 레벨 — 적을 처치해 경험치를 모으고 출구로 가라.  (적 %d)", m_Beasts.AliveCount());
	Toast(buf);
}

/* ---------- 전투 ---------- */

void Game::AddText(float x, float y, const char* s, float r, float g, float b)
{
	for (int i = 0; i < 48; ++i)
	{
		if (m_Texts[i].alive) continue;

		m_Texts[i].alive = true;
		m_Texts[i].x = x;
		m_Texts[i].y = y;
		m_Texts[i].t = 0.f;
		m_Texts[i].r = r;
		m_Texts[i].g = g;
		m_Texts[i].b = b;
		sprintf_s(m_Texts[i].s, "%s", s);
		return;
	}
}

void Game::AddItem(float x, float y, int kind, bool scatter)
{
	Item it;
	it.x = x;
	it.y = y;
	it.kind = kind;
	it.t = 0.f;
	it.alive = true;
	it.vx = 0.f;
	it.vy = 0.f;

	if (scatter)
	{
		float a = (rand() % 628) * 0.01f;
		float sp = 1.4f + (rand() % 100) * 0.012f;
		it.vx = cosf(a) * sp;
		it.vy = sinf(a) * sp;
	}

	m_Items.push_back(it);
	m_Scene.Add(new ItemActor((int)m_Items.size() - 1));
}

void Game::DropLoot(float x, float y, int xpAmount)
{
	int orbs = 2 + rand() % 3;
	for (int i = 0; i < orbs; ++i) AddItem(x, y, IT_ORB, true);

	if (rand() % 100 < 22) AddItem(x, y, IT_POTION, true);
	if (rand() % 100 < 34) AddItem(x, y, IT_COIN, true);

	// 구슬 하나가 주는 경험치를 미리 나눠 둔다
	m_NoCombat = 0.f;
	char buf[32];
	sprintf_s(buf, "+%d 경험치", xpAmount);
	AddText(x, y, buf, 0.5f, 1.3f, 1.4f);

	if (StatsGainXp(&m_Stats, xpAmount))
	{
		sprintf_s(buf, "레벨 %d !", m_Stats.level);
		AddText(m_PX, m_PY, buf, 1.6f, 1.5f, 0.6f);
		Toast("레벨이 올랐다. C 를 눌러 스탯을 올려라.");
	}
}

void Game::SpendPoint(int which)
{
	if (!StatsSpend(&m_Stats, which)) return;

	const char* name = (which == 0) ? "힘" : ((which == 1) ? "민첩" : "체력");
	char buf[48];
	sprintf_s(buf, "%s 상승", name);
	AddText(m_PX, m_PY, buf, 1.4f, 1.3f, 0.7f);
}

void Game::UpdateCombat(float dt)
{
	if (m_AtkCd > 0.f) m_AtkCd -= dt;
	if (m_AtkAnim > 0.f) m_AtkAnim -= dt;
	if (m_HurtFlash > 0.f) m_HurtFlash -= dt;

	m_NoCombat += dt;

	for (int i = 0; i < 48; ++i)
	{
		if (!m_Texts[i].alive) continue;

		m_Texts[i].t += dt;
		if (m_Texts[i].t > 1.25f) m_Texts[i].alive = false;
	}

	// 맞서는 주민이 준 피해
	float npcDmg = (m_Mode == MODE_TUTORIAL) ? m_Sim.TakePlayerDamage() : 0.f;
	if (m_Jailed || m_State == GS_DIALOG) npcDmg = 0.f;

	if (npcDmg > 0.f)
	{
		int dmg = (int)npcDmg - m_Stats.def;
		if (dmg < 1) dmg = 1;

		m_Stats.hp -= dmg;
		m_HurtFlash = 0.25f;
		m_NoCombat = 0.f;

		char buf[24];
		sprintf_s(buf, "-%d", dmg);
		AddText(m_PX, m_PY, buf, 1.7f, 0.4f, 0.35f);

		if (m_Stats.hp <= 0) PlayerDown();
	}

	// 적의 반격
	for (int i = 0; i < m_Beasts.Count(); ++i)
	{
		Beast* b = m_Beasts.Mutable(i);
		if (!b->alive || !b->hostile) continue;

		// 주민을 노리는 짐승
		if (b->prey >= 0)
		{
			const Agent& ag = m_Sim.At(b->prey);
			float ax = ag.x - b->x, ay = ag.y - b->y;
			if (ax * ax + ay * ay > 1.15f * 1.15f || b->atkCd > 0.f) continue;

			b->atkCd = 1.35f;
			float bite = ((b->kind == BK_PANTHER) ? 9.f : 6.f) + (float)(rand() % 3);
			m_Sim.Hurt(b->prey, bite, i, m_Beasts);
			continue;
		}

		if (b->prey != -1) continue;

		float dx = m_PX - b->x;
		float dy = m_PY - b->y;
		float d = sqrtf(dx * dx + dy * dy);
		if (d > 1.15f || b->atkCd > 0.f) continue;

		b->atkCd = 1.35f;

		int raw = (b->kind == BK_PANTHER) ? 11 : 8;
		int dmg = raw + (rand() % 4) - m_Stats.def;
		if (dmg < 1) dmg = 1;

		m_Stats.hp -= dmg;
		m_HurtFlash = 0.25f;
		m_NoCombat = 0.f;

		char buf[24];
		sprintf_s(buf, "-%d", dmg);
		AddText(m_PX, m_PY, buf, 1.7f, 0.4f, 0.35f);

		if (m_Stats.hp <= 0) PlayerDown();
	}

	// 전투가 없으면 천천히 회복한다
	// 굶주리면 회복하지 않는다
	if (m_NoCombat > 4.f && m_Stats.hp < m_Stats.maxHp && m_Hunger > 0.f)
	{
		m_RegenT += dt;

		if (m_RegenT >= (m_BuffT[BUFF_REGEN] > 0.f ? 0.6f : 1.2f))	// 회복 요리를 먹었으면 두 배
		{
			m_RegenT = 0.f;
			m_Stats.hp += 2;
			if (m_Stats.hp > m_Stats.maxHp) m_Stats.hp = m_Stats.maxHp;
		}
	}

	// 출구 도달 — 첫 레벨에만 있다
	if (m_Mode != MODE_LEVEL1) return;

	if (!m_Cleared)
	{
		float dx = m_PX - (m_Level.ExitX() + 0.5f);
		float dy = m_PY - (m_Level.ExitY() + 0.5f);

		if (sqrtf(dx * dx + dy * dy) < 1.6f)
		{
			m_Cleared = true;
			m_ClearTimer = 0.f;
		}
	}
	else
	{
		m_ClearTimer += dt;
	}
}

void Game::UpdateItems(float dt)
{
	const float PICK = 1.05f;
	const float MAGNET = 2.6f;

	for (size_t i = 0; i < m_Items.size(); ++i)
	{
		Item& it = m_Items[i];
		if (!it.alive) continue;

		it.t += dt;

		// 떨어질 때의 관성
		if (it.vx != 0.f || it.vy != 0.f)
		{
			it.x += it.vx * dt;
			it.y += it.vy * dt;
			it.vx *= 0.88f;
			it.vy *= 0.88f;

			if (fabsf(it.vx) + fabsf(it.vy) < 0.05f)
			{
				it.vx = 0.f;
				it.vy = 0.f;
			}
		}

		float dx = m_PX - it.x;
		float dy = m_PY - it.y;
		float d = sqrtf(dx * dx + dy * dy);

		// 경험치 구슬은 가까이 가면 끌려온다
		if (it.kind == IT_ORB && d < MAGNET && d > 0.01f)
		{
			it.x += (dx / d) * 4.2f * dt;
			it.y += (dy / d) * 4.2f * dt;
		}

		if (it.kind == IT_CHEST) continue;	 // 상자는 E 로 연다
		if (d > PICK) continue;

		it.alive = false;
		char buf[48];

		switch (it.kind)
		{
		case IT_ORB:
		{
			int gain = 4 + m_Stats.level;

			if (StatsGainXp(&m_Stats, gain))
			{
				sprintf_s(buf, "레벨 %d !", m_Stats.level);
				AddText(m_PX, m_PY, buf, 1.6f, 1.5f, 0.6f);
				Toast("레벨이 올랐다. C 를 눌러 스탯을 올려라.");
			}

			break;
		}

		case IT_POTION:
		{
			int heal = 24 + m_Stats.level * 3;
			m_Stats.hp += heal;
			if (m_Stats.hp > m_Stats.maxHp) m_Stats.hp = m_Stats.maxHp;

			sprintf_s(buf, "+%d 회복", heal);
			AddText(m_PX, m_PY, buf, 0.6f, 1.5f, 0.7f);
			break;
		}

		case IT_COIN:
			++m_Stats.coins;
			break;

		default:
			++m_Stats.shards;
			AddText(m_PX, m_PY, "장부 조각", 1.4f, 0.8f, 0.7f);
			break;
		}
	}
}

/* ---------- 메시 색조 ---------- */

// 캐싱된 메시는 색이 굳어 있으므로 안개는 곱으로, 조명은 합으로 얹는다.
void Game::MeshTint(float wx, float wy, float sx, float sy, float* mul, float* addR, float* addG, float* addB)
{
	float lr, lg, lb;
	LightAt(sx, sy + 20.f, &lr, &lg, &lb);

	float t = FogT(wx, wy);

	// 빛을 더하기만 하면 모델 전체가 같은 양만큼 밝아져 명암이 사라진다 (집이 노랗게 뜨던 원인).
	// 대부분은 곱해서 밝히고, 따뜻한 색만 조금 더한다 — 밝은 면과 어두운 면의 차이가 남는다.
	float lum = (lr + lg + lb) * (1.f / 3.f);
	*mul = (1.f - t) * (1.f + lum * 1.1f);
	*addR = FOG_R * t + lr * 0.30f;
	*addG = FOG_G * t + lg * 0.30f;
	*addB = FOG_B * t + lb * 0.30f;
}

/* ---------- 아이템과 떠오르는 글자 ---------- */

void Game::DrawItem(const Item& it)
{
	float sx, sy;
	ToScreen(it.x, it.y, &sx, &sy);

	float bob = sinf(m_Time * 2.6f + it.x * 1.7f + it.y) * 2.6f;
	float mul, addR, addG, addB;
	MeshTint(it.x, it.y, sx, sy, &mul, &addR, &addG, &addB);

	m_R->SoftShadow(sx + 3.f, sy - 1.f, 7.f, 3.4f, (1.f - FogT(it.x, it.y)) * 0.8f);

	// 물약은 병, 상자는 3D 상자. 동전·장부 조각·구슬은 빛으로 보이는 작은 것이라 예전 도형 그대로
	int mid = -1;
	if (m_Use3D && it.kind == IT_POTION) mid = m_Model[MD_BOTTLE];
	if (m_Use3D && it.kind == IT_CHEST) mid = m_Model[MD_CHEST];

	if (mid >= 0)
	{
		float sc = (it.kind == IT_POTION) ? 2.4f : 1.4f;
		m_R->DrawModel(mid, it.x, it.y, (it.kind == IT_POTION) ? bob / Iso::TILE_H : 0.f, 0.6f, sc, mul, addR, addG,
					   addB);
	}
	else
	{
		const Mesh* m = m_Meshes.Find(MeshNameForItem(it.kind));
		if (m) m_R->DrawMesh(*m, sx, sy + bob, mul, addR, addG, addB);
	}

	if (it.kind == IT_ORB)
		m_R->FxQuad(2, sx, sy + 8.f + bob, 40.f, 40.f, 0.f, 0.f, 1.f, 1.f, it.x + it.y, 0.95f, 0.40f, 0.90f,
					1.00f, 0.95f);
	else if (it.kind == IT_CHEST)
		m_R->FxQuad(2, sx, sy + 10.f, 52.f, 52.f, 0.f, 0.f, 1.f, 1.f, it.x, 0.40f, 1.00f, 0.80f, 0.35f, 0.8f);
	else
		m_R->FxQuad(2, sx, sy + 8.f + bob, 30.f, 30.f, 0.f, 0.f, 1.f, 1.f, it.x * 3.f, 0.34f, 0.90f, 0.86f,
					0.70f, 0.7f);
}

void Game::DrawTexts()
{
	m_R->SetQueue(RQ_UI);

	for (int i = 0; i < 48; ++i)
	{
		if (!m_Texts[i].alive) continue;

		float sx, sy;
		ToScreen(m_Texts[i].x, m_Texts[i].y, &sx, &sy);

		// HUD 큐는 확대하지 않는다 — 월드 위치만 확대한 화면으로 옮긴다
		sx *= m_Zoom;
		sy *= m_Zoom;

		float k = m_Texts[i].t / 1.25f;
		float a = 1.f - k;
		float w = m_F.Measure(m_Texts[i].s);

		m_F.DrawShadowed(sx - w * 0.5f, sy + 44.f * m_Zoom + k * 34.f, m_Texts[i].s, m_Texts[i].r, m_Texts[i].g,
						 m_Texts[i].b, a);
	}
}

/* ---------- 스탯 창 ---------- */

void Game::DrawStatPanel()
{
	char buf[160];

	m_R->Rect(0.f, 0.f, 560.f, 330.f, 0.024f, 0.032f, 0.036f, 0.96f);
	m_R->Rect(0.f, 128.f, 560.f, 2.f, 0.50f, 0.17f, 0.12f, 1.f);

	m_FB.DrawShadowed(-256.f, 154.f, "능력", 0.86f, 0.48f, 0.36f);

	sprintf_s(buf, "레벨 %d        경험치 %d / %d", m_Stats.level, m_Stats.xp, m_Stats.xpNext);
	m_F.DrawShadowed(-256.f, 104.f, buf, 0.86f, 0.82f, 0.74f);

	sprintf_s(buf, "남은 포인트 %d", m_Stats.points);
	m_F.DrawShadowed(-256.f, 76.f, buf, m_Stats.points > 0 ? 1.4f : 0.44f, m_Stats.points > 0 ? 1.2f : 0.46f,
					 m_Stats.points > 0 ? 0.6f : 0.44f);

	sprintf_s(buf, "[1]  힘   %-3d      공격력 %d", m_Stats.str, m_Stats.atk);
	m_F.DrawShadowed(-256.f, 36.f, buf, 0.84f, 0.78f, 0.70f);

	sprintf_s(buf, "[2]  민첩 %-3d      이동 %.1f   공격속도 %.2f", m_Stats.agi, m_Stats.speed,
			  m_Stats.atkSpeed);
	m_F.DrawShadowed(-256.f, 8.f, buf, 0.84f, 0.78f, 0.70f);

	sprintf_s(buf, "[3]  체력 %-3d      최대 체력 %d   방어 %d", m_Stats.vit, m_Stats.maxHp, m_Stats.def);
	m_F.DrawShadowed(-256.f, -20.f, buf, 0.84f, 0.78f, 0.70f);

	sprintf_s(buf, "처치 %d      동전 %d      장부 조각 %d", m_Stats.kills, m_Stats.coins, m_Stats.shards);
	m_F.DrawShadowed(-256.f, -66.f, buf, 0.58f, 0.60f, 0.57f);

	m_F.DrawShadowed(-256.f, -104.f, "숫자 키로 포인트를 나눠 쓴다.  C 로 닫기", 0.48f, 0.50f, 0.48f);

	sprintf_s(buf, "모델 캐시 %s   맵 조각 %d   보정 %d   드로우콜 %d   액터 %d/%d",
			  m_Meshes.LoadedFromCache() ? "로드" : "생성", m_Level.RegionCount(),
			  m_Level.RepairedCells(), m_R->DrawCalls(), m_Scene.DrawnCount(), m_Scene.ActorCount());
	m_F.DrawShadowed(-256.f, -136.f, buf, 0.30f, 0.33f, 0.32f);
}

/* ---------- 씬 구성 ---------- */

void Game::MeshTintAt(float wx, float wy, float sx, float sy, float* mul, float* addR, float* addG,
					  float* addB)
{
	MeshTint(wx, wy, sx, sy, mul, addR, addG, addB);
}

// 소품 하나를 세운다. 등불처럼 효과가 붙는 것은 자식 액터를 매단다.
Actor* Game::NewPropGroup(float cx, float cy)
{
	Actor* g = new Actor("group", AT_GROUP);
	g->layer = -1;
	g->SetLocalPos(cx, cy);
	m_Scene.Add(g, m_PropRoot);
	return g;
}

void Game::AddPropActor(Actor* parent, int tx, int ty, unsigned char obj, float ox, float oy)
{
	// 3D 건물은 2×2 칸에 하나 — 최소 꼭짓점 칸에만 세우고, 앞뒤 정렬은 건물 한가운데 기준으로
	if (obj == O_HOUSE && m_Use3D)
	{
		if (!HouseAnchor(tx, ty)) return;

		PropActor* p = new PropActor(tx, ty, obj);
		p->SetLocalPos(tx - ox, ty - oy);
		p->depthBias = 0.9f;
		p->cullRadius = 170.f;
		m_Scene.Add(p, parent);
		return;
	}

	PropActor* p = new PropActor(tx, ty, obj);
	p->SetLocalPos(tx - ox, ty - oy);
	m_Scene.Add(p, parent);

	if (obj != O_LAMP) return;

	// 불꽃과 빛무리는 등불의 자식이다 — 등불이 움직이면 함께 따라온다.
	// 3D 등불은 팔 끝(+x 0.26타일)에 매단 랜턴 높이(1타일)에 맞춘다
	float lx = m_Use3D ? 0.26f : 0.f;

	EffectActor* glow = new EffectActor(2, 104.f, 104.f, 0.62f, 1.00f, 0.70f, 0.30f, 0.90f);
	glow->pixelOffsetY = m_Use3D ? 31.f : 50.f;
	glow->seed = (float)(tx * 3 + ty);
	glow->depthBias = -0.01f;
	glow->SetLocalPos(lx, 0.f);
	m_Scene.Add(glow, p);

	EffectActor* flame = m_Use3D ? new EffectActor(0, 9.f, 13.f, 1.25f, 1.f, 1.f, 1.f, 1.f)
								 : new EffectActor(0, 16.f, 26.f, 1.25f, 1.f, 1.f, 1.f, 1.f);
	flame->pixelOffsetY = m_Use3D ? 30.f : 54.f;
	flame->seed = (float)(tx + ty * 5);
	flame->depthBias = 0.01f;
	flame->SetLocalPos(lx, 0.f);
	m_Scene.Add(flame, p);
}

void Game::BuildScene()
{
	m_Scene.Clear();
	m_ChunkKeys.clear();
	m_ChunkActors.clear();

	// 층 액터 — 지면, 그림자, 화면 효과
	m_Scene.Add(new TerrainActor());
	m_Scene.Add(new DecalActor());
	m_Scene.Add(new OverlayActor());

	m_PropRoot = new Actor("props", AT_GROUP);
	m_PropRoot->layer = -1;
	m_PropRoot->cullExempt = true;
	m_Scene.Add(m_PropRoot);

	if (m_Mode == MODE_TUTORIAL)
	{
		for (int i = 0; i < m_Sim.Count(); ++i) m_Scene.Add(new CharacterActor(CK_NPC, i));

		SyncChunkProps();
	}
	else
	{
		SpawnLevelProps();
	}

	for (int i = 0; i < m_Beasts.Count(); ++i) m_Scene.Add(new CharacterActor(CK_ENEMY, i));

	for (size_t i = 0; i < m_Items.size(); ++i)
	{
		if (m_Items[i].alive) m_Scene.Add(new ItemActor((int)i));
	}

	m_Scene.Add(new CharacterActor(CK_PLAYER, 0));
}

// 첫 레벨은 유한하므로 소품을 한 번에 다 세운다.
void Game::SpawnLevelProps()
{
	// 16칸 블록마다 그룹을 둔다. 화면 밖 블록은 그룹 한 번의 검사로 통째로 걸러진다.
	const int B = 16;

	for (int by = 0; by < LEVEL_H; by += B)
	{
		for (int bx = 0; bx < LEVEL_W; bx += B)
		{
			Actor* group = 0;
			float gx = bx + B * 0.5f;
			float gy = by + B * 0.5f;

			for (int y = by; y < by + B && y < LEVEL_H; ++y)
			{
				for (int x = bx; x < bx + B && x < LEVEL_W; ++x)
				{
					unsigned char o = m_Level.O(x, y);
					if (o == O_NONE) continue;

					if (!group) group = NewPropGroup(gx, gy);

					AddPropActor(group, x, y, o, gx, gy);
				}
			}
		}
	}

	// 시작 지점의 모닥불 — 받침 메시에 불꽃과 빛무리를 자식으로 단다
	Actor* fire = new MeshActor("rock", 0.55f);
	fire->SetLocalPos((float)m_Level.SpawnX(), (float)m_Level.SpawnY());
	m_Scene.Add(fire, m_PropRoot);

	EffectActor* glow = new EffectActor(2, 150.f, 150.f, 0.70f, 1.00f, 0.64f, 0.26f, 0.95f);
	glow->pixelOffsetY = 16.f;
	glow->seed = 1.3f;
	glow->depthBias = -0.01f;
	m_Scene.Add(glow, fire);

	EffectActor* flame = new EffectActor(0, 40.f, 58.f, 1.35f, 1.f, 1.f, 1.f, 1.f);
	flame->pixelOffsetY = 20.f;
	flame->seed = 3.7f;
	flame->depthBias = 0.01f;
	m_Scene.Add(flame, fire);

	// 출구 문
	Actor* gate = new MeshActor("gate");
	gate->SetLocalPos((float)m_Level.ExitX(), (float)m_Level.ExitY());
	m_Scene.Add(gate, m_PropRoot);

	EffectActor* gg = new EffectActor(2, 108.f, 108.f, 0.58f, 0.42f, 0.84f, 1.00f, 0.9f);
	gg->pixelOffsetY = 30.f;
	gg->seed = 9.1f;
	gg->depthBias = 0.01f;
	m_Scene.Add(gg, gate);
}

// 튜토리얼 월드는 끝이 없다. 청크 단위로 소품 무리를 세우고, 멀어지면 통째로 걷어낸다.
void Game::SyncChunkProps()
{
	if (m_Mode != MODE_TUTORIAL || !m_PropRoot) return;

	const int R = 2;
	int pcx = (int)floorf(m_PX / CHUNK);
	int pcy = (int)floorf(m_PY / CHUNK);

	for (size_t i = m_ChunkKeys.size(); i-- > 0;)
	{
		int cx = (int)(m_ChunkKeys[i] >> 32);
		int cy = (int)(m_ChunkKeys[i] & 0xFFFFFFFF);

		if (abs(cx - pcx) <= R + 1 && abs(cy - pcy) <= R + 1) continue;

		m_ChunkActors[i]->Kill();
		m_ChunkKeys.erase(m_ChunkKeys.begin() + i);
		m_ChunkActors.erase(m_ChunkActors.begin() + i);
	}

	for (int cy = pcy - R; cy <= pcy + R; ++cy)
	{
		for (int cx = pcx - R; cx <= pcx + R; ++cx)
		{
			long long key = ((long long)cx << 32) | (unsigned int)cy;

			bool have = false;
			for (size_t i = 0; i < m_ChunkKeys.size(); ++i)
			{
				if (m_ChunkKeys[i] != key) continue;

				have = true;
				break;
			}

			if (have) continue;

			float gx = cx * (float)CHUNK + CHUNK * 0.5f;
			float gy = cy * (float)CHUNK + CHUNK * 0.5f;
			Actor* group = NewPropGroup(gx, gy);

			for (int ly = 0; ly < CHUNK; ++ly)
			{
				for (int lx = 0; lx < CHUNK; ++lx)
				{
					int tx = cx * CHUNK + lx;
					int ty = cy * CHUNK + ly;

					unsigned char o = m_World.O(tx, ty);
					if (o == O_NONE) continue;

					AddPropActor(group, tx, ty, o, gx, gy);
				}
			}

			m_ChunkKeys.push_back(key);
			m_ChunkActors.push_back(group);
		}
	}
}


/* ---------- 드로우콜 기록 ---------- */

// 배칭 렌더러라 제출한 도형 수와 실제 드로우콜 수는 다르다.
// 삼각형이 몇 번의 glDrawArrays 로 묶여 나갔는지 함께 본다.
void Game::LogDrawCalls()
{
	if (!m_LogDraw) return;

	// 한 줄을 덮어쓴다 — 매 프레임 줄을 바꾸면 콘솔이 스크롤을 못 따라간다
	Profiler& P = Profiler::Get();

	printf("\rCPU %5.2fms | GPU %5.2fms | 드로우콜 %3d | 액터 %4d/%5d | 컷 %4d | 삼각형 %6d | "
		   "%5.1f FPS | I=보고서 O=CSV  ",
		   P.FrameMs(), P.GpuMs(), m_R->DrawCalls(), m_Scene.DrawnCount(), m_Scene.ActorCount(),
		   m_Scene.CulledCount(), m_R->TriangleCount(), m_Fps);
	fflush(stdout);
}

/* ---------- 이동 ---------- */

// 즉시 최고 속도가 되지 않도록 가속과 마찰을 둔다.
// 키를 떼면 미끄러지듯 멎어서 방향을 바꿀 때 덜 튄다.
// WASD 를 쿼터뷰 월드 방향으로 바꾼다. 누른 키가 없으면 false.
bool Game::MoveInput(float* x, float* y) const
{
	float ix = 0.f, iy = 0.f;

	if (m_Keys['w'])
	{
		ix -= 1.f;
		iy -= 1.f;
	}

	if (m_Keys['s'])
	{
		ix += 1.f;
		iy += 1.f;
	}

	if (m_Keys['a'])
	{
		ix -= 1.f;
		iy += 1.f;
	}

	if (m_Keys['d'])
	{
		ix += 1.f;
		iy -= 1.f;
	}

	float len = sqrtf(ix * ix + iy * iy);

	if (len < 0.001f)
	{
		*x = 0.f;
		*y = 0.f;
		return false;
	}

	*x = ix / len;
	*y = iy / len;
	return true;
}

void Game::UpdateMovement(float dt)
{
	float ix, iy;
	float len = MoveInput(&ix, &iy) ? 1.f : 0.f;

	if (m_DashCd > 0.f) m_DashCd -= dt;

	bool run = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
	// 짐을 진 사슴이 곁에 있으면 조금 가볍고, 채소 스튜를 먹었으면 더 빠르다
	float maxSpeed = m_Stats.speed * (run ? 1.7f : 1.f) * (DeerActive() ? 1.08f : 1.f) * SpeedBuffK();

	const float ACCEL = 42.f;
	const float FRICTION = 18.f;

	if (m_DashT > 0.f)
	{
		// 회피 중에는 가속을 거치지 않고 시작할 때 고정한 방향 그대로 쏘아진다.
		// 가속으로 처리하면 직전 속도와 섞여 방향이 휘고, 0.2초 안에 최고 속도에 닿지도 못한다.
		m_DashT -= dt;
		maxSpeed = m_Stats.speed * 3.6f;
		m_VX = m_DashX * maxSpeed;
		m_VY = m_DashY * maxSpeed;
	}
	else if (len > 0.001f)
	{
		m_VX += ix * ACCEL * dt;
		m_VY += iy * ACCEL * dt;
	}
	else
	{
		float d = FRICTION * dt;
		float sp = sqrtf(m_VX * m_VX + m_VY * m_VY);

		if (sp <= d)
		{
			m_VX = 0.f;
			m_VY = 0.f;
		}
		else
		{
			m_VX -= m_VX / sp * d;
			m_VY -= m_VY / sp * d;
		}
	}

	float sp = sqrtf(m_VX * m_VX + m_VY * m_VY);
	if (sp > maxSpeed)
	{
		m_VX = m_VX / sp * maxSpeed;
		m_VY = m_VY / sp * maxSpeed;
		sp = maxSpeed;
	}

	// 축을 나눠 판정해야 벽에 붙어도 미끄러진다
	float nx = m_PX + m_VX * dt;
	float ny = m_PY + m_VY * dt;

	if (!MapBlocked((int)floorf(nx + 0.5f), (int)floorf(m_PY + 0.5f)))
		m_PX = nx;
	else
		m_VX *= -0.15f;

	if (!MapBlocked((int)floorf(m_PX + 0.5f), (int)floorf(ny + 0.5f)))
		m_PY = ny;
	else
		m_VY *= -0.15f;

	m_Moving = (sp > 0.35f);

	if (m_Moving)
	{
		m_Walk += dt * (sp / (m_Stats.speed > 0.1f ? m_Stats.speed : 1.f));

		// 겨눌 적이 없을 때만 이동 방향을 본다
		if (m_AimTarget < 0 && m_AimNpc < 0)
		{
			m_AimX = m_VX / sp;
			m_AimY = m_VY / sp;
		}
	}

	m_FaceX = m_AimX;
	m_FaceY = m_AimY;

	if (!m_Moving) return;

	m_StepTimer -= dt;
	if (m_StepTimer > 0.f) return;

	m_StepTimer = run ? 0.16f : 0.26f;

	int tx = (int)floorf(m_PX + 0.5f);
	int ty = (int)floorf(m_PY + 0.5f);
	unsigned char g = MapG(tx, ty);
	bool nearWater = (MapG(tx + 1, ty) == G_WATER || MapG(tx, ty + 1) == G_WATER ||
					  MapG(tx - 1, ty) == G_WATER || MapG(tx, ty - 1) == G_WATER);

	if (g == G_SHORE && nearWater)
		SpawnPuff(m_PX, m_PY, 1);
	else if (g == G_PATH || g == G_DIRT || g == G_PLAZA)
		SpawnPuff(m_PX, m_PY, 0);
}

void Game::Dash()
{
	if (m_Jailed) return;

	if (m_DashCd > 0.f || m_DashT > 0.f) return;

	// 방향은 누르고 있는 키가 우선이다. 자동 조준이 적을 보고 있어도 따라가지 않는다.
	float dx, dy;

	if (!MoveInput(&dx, &dy))
	{
		float sp = sqrtf(m_VX * m_VX + m_VY * m_VY);

		if (sp > 0.35f)
		{
			dx = m_VX / sp;
			dy = m_VY / sp;
		}
		else
		{
			dx = m_FaceX;
			dy = m_FaceY;
		}
	}

	m_DashX = dx;
	m_DashY = dy;
	m_DashT = 0.20f;
	m_DashCd = 1.10f;
	SpawnPuff(m_PX, m_PY, 0);
}

/* ---------- 자동 사격 ---------- */

// 사거리 안에서 가장 가까운 적. 없으면 -1.
int Game::FindTarget(float range) const
{
	int best = -1;
	float bestD = range;

	for (int i = 0; i < m_Beasts.Count(); ++i)
	{
		const Beast& b = m_Beasts.At(i);
		if (!b.alive) continue;

		float dx = b.x - m_PX;
		float dy = b.y - m_PY;
		float d = sqrtf(dx * dx + dy * dy);

		if (d < bestD)
		{
			bestD = d;
			best = i;
		}
	}

	return best;
}

void Game::SpawnBullet(float dx, float dy, bool atNpc)
{
	for (int i = 0; i < BULLET_MAX; ++i)
	{
		if (m_Bullets[i].alive) continue;

		const float SPEED = 15.5f;
		Bullet& b = m_Bullets[i];
		b.x = m_PX;
		b.y = m_PY;
		b.vx = dx * SPEED;
		b.vy = dy * SPEED;
		b.life = 1.1f;
		b.dmg = AtkNow() + (rand() % 4) - 1;
		if (b.dmg < 1) b.dmg = 1;
		b.alive = true;
		b.atNpc = atNpc;

		// 쏘는 순간 지팡이를 휘두른다
		if (m_PlayerAnim.attack <= 0.f) m_PlayerAnim.attack = 0.5f;

		m_Scene.Add(new BulletActor(i));
		return;
	}
}

// 적이 사거리에 들어오면 알아서 쏜다. 조준도 자동이라 이동에만 집중하면 된다.
/* ---------- 창 ---------- */

// J 를 누르고 있는 동안 가까운 적을 향해 돌아서서 창을 찌른다.
// 찌르는 동작의 명중 프레임에 창끝 앞 부채꼴을 맞힌다 (짐승은 둘까지 꿰뚫는다)
static const float SPEAR_REACH = 2.1f;	 // 타일
static const float SPEAR_AIM = 3.4f;	 // 이 안의 적을 향해 돌아선다

void Game::SpearUpdate(float dt)
{
	if (m_FireCd > 0.f) m_FireCd -= dt;
	if (m_Muzzle > 0.f) m_Muzzle -= dt;

	if (m_ThrustT > 0.f)
	{
		m_ThrustT -= dt;

		if (!m_ThrustHit && m_ThrustT <= m_ThrustHitAt)
		{
			m_ThrustHit = true;
			SpearHit();
		}
	}

	bool hold = m_Keys['j'] && !m_Jailed && m_FishState == FS_NONE;

	if (!hold && m_ThrustT <= 0.f)
	{
		m_AimTarget = -1;
		m_AimNpc = -1;
		return;
	}

	// 찌르는 중에는 방향을 바꾸지 않는다
	if (m_ThrustT > 0.f) return;

	m_AimTarget = FindTarget(SPEAR_AIM);

	// 덤벼 오는 주민이 짐승보다 가까우면 그쪽을 먼저
	float npcD = 0.f;
	m_AimNpc = (m_Mode == MODE_TUTORIAL) ? FindHostileNpc(SPEAR_AIM, &npcD) : -1;

	if (m_AimNpc >= 0 && m_AimTarget >= 0)
	{
		const Beast& bt = m_Beasts.At(m_AimTarget);
		float bd = sqrtf((bt.x - m_PX) * (bt.x - m_PX) + (bt.y - m_PY) * (bt.y - m_PY));

		if (bd < npcD)
			m_AimNpc = -1;
		else
			m_AimTarget = -1;
	}

	if (m_AimTarget >= 0 || m_AimNpc >= 0)
	{
		float tx = (m_AimNpc >= 0) ? m_Sim.At(m_AimNpc).x : m_Beasts.At(m_AimTarget).x;
		float ty = (m_AimNpc >= 0) ? m_Sim.At(m_AimNpc).y : m_Beasts.At(m_AimTarget).y;
		float dx = tx - m_PX, dy = ty - m_PY, d = sqrtf(dx * dx + dy * dy);

		if (d > 0.001f)
		{
			m_AimX = dx / d;
			m_AimY = dy / d;
		}
	}

	if (hold && m_FireCd <= 0.f) SpearThrust(false);
}

// 찌르기 시작 — 공격 클립을 공격 속도에 맞춰 빠르게 돌린다
void Game::SpearThrust(bool atNpc)
{
	// 전용 찌르기 클립(spear_thrust, 명중 8 / 20 프레임)이 있으면 그것, 없으면 공격 클립(13 / 28)
	int tc = (m_PClip[PC_SPEAR] >= 0) ? m_PClip[PC_SPEAR] : m_HClip[HC_ATTACK];
	float hitFrac = (m_PClip[PC_SPEAR] >= 0) ? 8.f / 20.f : 13.f / 28.f;

	float len = 0.93f;
	if (m_HumanSet >= 0 && tc >= 0) len = m_R->ClipLength(m_HumanSet, tc);

	float rate = 1.35f * m_Stats.atkSpeed;
	if (rate < 0.8f) rate = 0.8f;
	if (rate > 3.f) rate = 3.f;

	m_ThrustLen = len / rate;
	m_ThrustT = m_ThrustLen;
	m_ThrustHitAt = m_ThrustLen * (1.f - hitFrac);
	m_ThrustHit = false;
	m_ThrustAtNpc = atNpc;
	m_ThrustX = m_AimX;
	m_ThrustY = m_AimY;
	m_FireCd = m_ThrustLen * 0.92f;
	m_NoCombat = 0.f;

	if (m_PlayerAnim.clip == tc) m_PlayerAnim.t = 0.f;
	m_PlayerAnim.attack = m_ThrustLen;
	m_PlayerAnim.attackRate = rate;
}

void Game::SpearHit()
{
	float fx = m_ThrustX, fy = m_ThrustY;
	int hits = 0;

	for (int k = 0; k < m_Beasts.Count() && hits < 2; ++k)
	{
		const Beast& e = m_Beasts.At(k);
		if (!e.alive) continue;

		float dx = e.x - m_PX, dy = e.y - m_PY, d = sqrtf(dx * dx + dy * dy);
		if (d > SPEAR_REACH) continue;
		if (d > 0.3f && (dx * fx + dy * fy) / d < 0.45f) continue;

		int dmg = AtkNow() + (rand() % 4) - 1;
		HitBeast(k, dmg < 1 ? 1 : dmg, fx, fy);
		++hits;
	}

	if (m_Mode != MODE_TUTORIAL) return;

	// 현상금 사냥꾼
	if (HunterInReach(fx, fy))
	{
		int dmg = m_Stats.atk + (rand() % 4) - 1;
		HunterHit(dmg < 1 ? 1 : dmg);
	}

	// 주민 — 일부러 찌른 것(F)이거나, 덤벼 오는 사람일 때만
	for (int k = 0; k < m_Sim.Count(); ++k)
	{
		if (!m_Sim.Targetable(k)) continue;
		if (!m_ThrustAtNpc && !m_Sim.HostileToPlayer(k)) continue;

		int role = m_Sim.At(k).role;
		if (!m_ThrustAtNpc && (role == ROLE_GUARD || role == ROLE_JAILER)) continue;

		const Agent& a = m_Sim.At(k);
		float dx = a.x - m_PX, dy = a.y - m_PY, d = sqrtf(dx * dx + dy * dy);
		if (d > SPEAR_REACH) continue;
		if (d > 0.3f && (dx * fx + dy * fy) / d < 0.45f) continue;

		int dmg = AtkNow() + (rand() % 4) - 1;
		HitNpc(k, dmg < 1 ? 1 : dmg);
		break;
	}
}

// 짐승이 맞았다 — 살짝 밀려나고, 쓰러지면 전리품
void Game::HitBeast(int k, int dmg, float fx, float fy)
{
	Beast* e = m_Beasts.Mutable(k);
	if (!e->alive) return;

	e->hp -= dmg;
	e->hurt = 0.18f;
	m_NoCombat = 0.f;

	float nx = e->x + fx * 0.25f, ny = e->y + fy * 0.25f;
	if (!MapBlocked((int)floorf(nx + 0.5f), (int)floorf(ny + 0.5f)))
	{
		e->x = nx;
		e->y = ny;
	}

	char buf[24];
	sprintf_s(buf, "%d", dmg);
	AddText(e->x, e->y, buf, 1.6f, 1.2f, 0.9f);
	SpawnPuff(e->x, e->y, 0);

	if (e->hp <= 0)
	{
		e->alive = false;
		e->dead = 0.f;
		++m_Stats.kills;
		DropLoot(e->x, e->y, e->xp);

		if (m_Mode == MODE_TUTORIAL) m_Sim.OnBeastKilledByPlayer(k, e->x, e->y);
	}
}

void Game::HitNpc(int k, int dmg)
{
	const Agent& a = m_Sim.At(k);
	float ax = a.x, ay = a.y;
	m_NoCombat = 0.f;

	char buf[24];
	sprintf_s(buf, "%d", dmg);
	AddText(ax, ay, buf, 1.6f, 0.9f, 0.7f);
	SpawnPuff(ax, ay, 0);

	bool killed = m_Sim.PlayerHit(k, (float)dmg);

	if (killed) AddText(ax, ay, "살해", 1.8f, 0.3f, 0.3f);

	// 돈주머니 — 맞으면 반쯤은 일부를 떨어뜨리고, 쓰러지면 모두
	int coins = m_Sim.RobMoney(k, killed);
	if (coins > 0)
	{
		char buf[64];
		m_Stats.coins += coins;
		sprintf_s(buf, "동전 +%d", coins);
		AddText(ax, ay + 0.3f, buf, 1.6f, 1.4f, 0.5f);
	}

	// 물고기를 들고 가던 사람 — 맞으면 반쯤 떨어뜨리고, 쓰러지면 모두
	int got[6];
	int n = m_Sim.RobFish(k, killed, got, 6);
	int kept = 0;
	for (int f = 0; f < n; ++f)
		if (FishGive(got[f])) ++kept;

	if (n > 0)
	{
		char buf[128];
		sprintf_s(buf, "%s에게서 물고기 %d마리를 빼앗았다.%s", m_Sim.At(k).name, n, kept < n ? " (가방이 가득 차 일부는 버렸다)" : "");
		Toast(buf);
		sprintf_s(buf, "물고기 +%d", kept);
		AddText(ax, ay, buf, 0.6f, 1.3f, 1.5f);
	}
}

void Game::UpdateBullets(float dt)
{
	for (int i = 0; i < BULLET_MAX; ++i)
	{
		Bullet& b = m_Bullets[i];
		if (!b.alive) continue;

		b.life -= dt;
		if (b.life <= 0.f)
		{
			b.alive = false;
			continue;
		}

		b.x += b.vx * dt;
		b.y += b.vy * dt;

		// 벽에 박히면 사라진다
		if (MapBlocked((int)floorf(b.x + 0.5f), (int)floorf(b.y + 0.5f)))
		{
			b.alive = false;
			SpawnPuff(b.x, b.y, 0);
			continue;
		}

		for (int k = 0; k < m_Beasts.Count(); ++k)
		{
			Beast* e = m_Beasts.Mutable(k);
			if (!e->alive) continue;

			float dx = e->x - b.x;
			float dy = e->y - b.y;
			if (dx * dx + dy * dy > 0.42f * 0.42f) continue;

			e->hp -= b.dmg;
			e->hurt = 0.18f;
			b.alive = false;
			m_NoCombat = 0.f;

			char buf[24];
			sprintf_s(buf, "%d", b.dmg);
			AddText(e->x, e->y, buf, 1.6f, 1.2f, 0.9f);
			SpawnPuff(b.x, b.y, 0);

			if (e->hp <= 0)
			{
				e->alive = false;
				e->dead = 0.f;
				++m_Stats.kills;
				DropLoot(e->x, e->y, e->xp);

				if (m_Mode == MODE_TUTORIAL) m_Sim.OnBeastKilledByPlayer(k, e->x, e->y);
			}

			break;
		}

		if (!b.alive || m_Mode != MODE_TUTORIAL) continue;

		// 주민 — 겨눠 쏜 탄이거나, 덤벼 오는 사람일 때만 맞는다
		for (int k = 0; k < m_Sim.Count(); ++k)
		{
			if (!m_Sim.Targetable(k)) continue;
			if (!b.atNpc && !m_Sim.HostileToPlayer(k)) continue;

			// 자동 사격 탄은 순찰병·간수를 지나친다 — 자수하러 가다 쏴 죽이지 않도록
			int role = m_Sim.At(k).role;
			if (!b.atNpc && (role == ROLE_GUARD || role == ROLE_JAILER)) continue;

			const Agent& a = m_Sim.At(k);
			float dx = a.x - b.x;
			float dy = a.y - b.y;
			if (dx * dx + dy * dy > 0.42f * 0.42f) continue;

			float ax = a.x, ay = a.y;
			b.alive = false;
			m_NoCombat = 0.f;

			char buf[24];
			sprintf_s(buf, "%d", b.dmg);
			AddText(ax, ay, buf, 1.6f, 0.9f, 0.7f);
			SpawnPuff(b.x, b.y, 0);

			if (m_Sim.PlayerHit(k, (float)b.dmg))
			{
				AddText(ax, ay, "살해", 1.8f, 0.3f, 0.3f);

				// 가진 것 일부가 떨어진다
				int coins = 1 + rand() % 3;
				for (int c = 0; c < coins; ++c) AddItem(ax, ay, IT_COIN, true);
			}

			break;
		}
	}
}

bool Game::BulletPos(int i, float* x, float* y) const
{
	if (i < 0 || i >= BULLET_MAX || !m_Bullets[i].alive) return false;

	*x = m_Bullets[i].x;
	*y = m_Bullets[i].y;
	return true;
}

void Game::DrawBulletAt(int index)
{
	if (index < 0 || index >= BULLET_MAX || !m_Bullets[index].alive) return;

	const Bullet& b = m_Bullets[index];

	float sx, sy;
	ToScreen(b.x, b.y, &sx, &sy);
	sy += 18.f;   // 허리 높이에서 날아간다

	// 지나온 자리에 잔상
	for (int i = 1; i <= 3; ++i)
	{
		float t = i * 0.022f;
		float tx, ty;
		ToScreen(b.x - b.vx * t, b.y - b.vy * t, &tx, &ty);
		m_R->Ellipse(tx, ty + 18.f, 3.2f - i * 0.6f, 2.0f - i * 0.4f, 6, 1.20f, 0.85f, 0.40f,
					 0.45f - i * 0.12f);
	}

	m_R->Ellipse(sx, sy, 3.4f, 2.4f, 7, 2.60f, 1.90f, 0.90f, 1.f);
	m_R->FxQuad(2, sx, sy, 34.f, 34.f, 0.f, 0.f, 1.f, 1.f, b.x + b.y, 0.75f, 1.00f, 0.78f, 0.36f,
				0.9f);
}

/* ---------- 마을 시뮬레이션 연결 ---------- */

void Game::DrawVitals()
{
	float hw = m_W * 0.5f, hh = m_H * 0.5f;
	char buf[64];

	// 체력과 경험치 막대
	float bw = 300.f;
	float hpk = m_Stats.hp / (float)m_Stats.maxHp;
	if (hpk < 0.f) hpk = 0.f;

	m_R->Rect(-hw + 24.f + bw * 0.5f, -hh + 74.f, bw + 4.f, 20.f, 0.02f, 0.03f, 0.03f, 0.80f);
	m_R->Rect(-hw + 24.f + bw * hpk * 0.5f, -hh + 74.f, bw * hpk, 16.f, 0.62f, 0.16f, 0.14f, 0.98f);

	float xpk = m_Stats.xp / (float)m_Stats.xpNext;
	if (xpk > 1.f) xpk = 1.f;

	m_R->Rect(-hw + 24.f + bw * 0.5f, -hh + 54.f, bw + 4.f, 10.f, 0.02f, 0.03f, 0.03f, 0.80f);
	m_R->Rect(-hw + 24.f + bw * xpk * 0.5f, -hh + 54.f, bw * xpk, 7.f, 0.18f, 0.56f, 0.62f, 0.98f);

	sprintf_s(buf, "%d / %d", m_Stats.hp, m_Stats.maxHp);
	m_F.DrawShadowed(-hw + 32.f, -hh + 84.f, buf, 0.92f, 0.86f, 0.80f);

	sprintf_s(buf, "Lv %d", m_Stats.level);
	m_FB.DrawShadowed(-hw + 24.f + bw + 18.f, -hh + 86.f, buf, 0.90f, 0.80f, 0.60f);

	if (m_Stats.points > 0)
		m_F.DrawShadowed(-hw + 24.f + bw + 18.f, -hh + 54.f, "[C] 스탯 분배 가능", 1.3f, 1.15f, 0.55f);

	DrawHunger();

	// 피격 시 화면을 붉게 물들인다
	if (m_HurtFlash > 0.f)
		m_R->Rect(0.f, 0.f, (float)m_W, (float)m_H, 0.55f, 0.06f, 0.05f, m_HurtFlash * 0.35f);
}

// 주민 몸과 옷에서 그림 스타일을 만든다
void Game::BuildNpcStyles()
{
	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		const Agent& a = m_Sim.At(i);
		CharStyle& s = m_NpcStyle[i];

		s = MakeStyle(a.cloth[0], a.cloth[1], a.cloth[2], a.build, a.hat, a.age == AGE_CHILD, a.seed);
		s.height = a.height;
		s.elder = (a.age == AGE_ELDER);

		// 노인은 머리가 세었다
		if (s.elder)
		{
			float g = 0.48f + (a.seed % 7) * 0.03f;
			s.hair[0] = g;
			s.hair[1] = g;
			s.hair[2] = g * 1.02f;
		}

		BuildHumanLook(&a, s, a.seed, &m_NpcLook[i]);
		m_NpcAnim[i] = AnimState();
	}

	BuildHumanLook(0, m_PlayerStyle, 7u, &m_PlayerLook);

	PetInit();

	// 플레이어는 창을 든다. 낚시할 때는 창 대신 낚싯대를
	m_PlayerLookBare = m_PlayerLook;
	m_PlayerLookFish = m_PlayerLook;
	{
		int spear = m_R ? m_R->FindSkinPart(m_HumanSet, "weapon_spear") : -1;
		if (spear >= 0 && m_PlayerLook.n < 16) m_PlayerLook.parts[m_PlayerLook.n++] = spear;

		int rod = m_R ? m_R->FindSkinPart(m_HumanSet, "weapon_fishing_rod") : -1;
		m_RodBone = m_R ? m_R->FindBone(m_HumanSet, "socket_weapon_R") : -1;
		m_HasRod = (rod >= 0 && m_RodBone >= 0);
		if (m_HasRod && m_PlayerLookFish.n < 16) m_PlayerLookFish.parts[m_PlayerLookFish.n++] = rod;
	}
	m_PlayerAnim = AnimState();
}

// 짐승은 마을 안쪽까지는 들어오지 못한다 — 광장과 큰 건물이 피난처가 된다
bool Game::VillageBlockedCb(void* ctx, int x, int y)
{
	Game* g = (Game*)ctx;

	// 안개 낀 밤에는 짐승이 광장 가까이까지 들어온다 — 마을 한가운데(7칸)만 막는다
	if (g->m_FogNight)
	{
		const Village& v = World_Village(World_NearestVillage((float)x, (float)y));
		float dx = x - v.x, dy = y - v.y;
		if (dx * dx + dy * dy < 49.f) return true;
		return g->m_World.Blocked(x, y);
	}

	if (World_InSafeZone((float)x, (float)y)) return true;

	return g->m_World.Blocked(x, y);
}

bool Game::PreyCb(void* ctx, float x, float y, float range, float* tx, float* ty, int* id)
{
	Game* g = (Game*)ctx;
	float best = range;
	bool found = false;

	if (g->m_State != GS_END && !g->m_Jailed)
	{
		float dx = g->m_PX - x, dy = g->m_PY - y;
		float d = sqrtf(dx * dx + dy * dy);

		if (d < best)
		{
			best = d;
			*tx = g->m_PX;
			*ty = g->m_PY;
			*id = -1;
			found = true;
		}
	}

	if (g->m_Mode != MODE_TUTORIAL) return found;

	for (int i = 0; i < g->m_Sim.Count(); ++i)
	{
		if (!g->m_Sim.Targetable(i)) continue;

		const Agent& a = g->m_Sim.At(i);

		// 짐승이 닿지 못하는 곳에 있는 사람은 노리지 않는다
		if (World_InSafeZone(a.x, a.y)) continue;

		float dx = a.x - x, dy = a.y - y;
		float d = sqrtf(dx * dx + dy * dy);

		if (d < best)
		{
			best = d;
			*tx = a.x;
			*ty = a.y;
			*id = i;
			found = true;
		}
	}

	return found;
}

// 시계·인구·짐승 요약과 최근 사건
void Game::DrawVillageInfo()
{
	float hw = m_W * 0.5f, hh = m_H * 0.5f;
	char buf[192];

	const WorldClock& c = m_Sim.Clock();
	int outside = m_Sim.Count() - m_Sim.CountState(ST_INSIDE);

	sprintf_s(buf, "%d일차 %02d:%02d  ×%d     주민 %d (밖 %d · 길 위 %d)     짐승 %d (사나운 %d)", c.day, c.minute / 60,
			  c.minute % 60, m_Sim.Speed(), m_Sim.Count(), outside, m_Sim.TravelerCount(), m_Beasts.AliveCount(),
			  m_Beasts.HostileAlive());
	m_F.DrawShadowed(-hw + 22.f, hh - 72.f, buf, 0.66f, 0.64f, 0.56f);

	// 지금 있는 마을과 그 분위기. 울타리 밖이면 가장 가까운 마을
	int pv = m_Sim.PlayerVillage();
	VillageMood md;
	m_Sim.Mood(pv, &md);

	bool inside = World_VillageAt(m_PX, m_PY) >= 0;
	sprintf_s(buf, "%s%s · 분위기 %s   행복 %.0f  불안 %.0f  치안 %.0f   악명 %.0f%s", inside ? "" : "길 위 — 가까운 마을 ",
			  World_Village(pv).name, md.label, md.happiness, md.fear, md.order, md.infamy,
			  md.playerCrime >= 0 ? "   · 수배 중" : "");
	m_F.DrawShadowed(-hw + 22.f, hh - 94.f, buf, 0.62f, 0.60f, 0.50f);

	if (m_Monitor.Running())
	{
		sprintf_s(buf, "모니터 127.0.0.1:%d   구독 %d   [M] 열기", m_Monitor.Port(), m_Monitor.StreamClients());
		m_F.DrawShadowed(-hw + 22.f, hh - 116.f, buf, 0.46f, 0.50f, 0.48f);
	}

	// 최근 사건 — 오른쪽 아래, 오래된 것일수록 흐리게. 대화창과 겹치므로 대화 중에는 숨긴다.
	// 다른 마을 일은 여기 띄우지 않는다 (모니터에는 모두 나간다)
	if (m_State == GS_DIALOG) return;

	int shown = 0;

	for (int k = 0; k < m_Sim.EventCount() && shown < 6; ++k)
	{
		const SimEvent& e = m_Sim.EventAt(k);
		if (e.village >= 0 && e.village != pv) continue;

		sprintf_s(buf, "%02d:%02d  %s", e.minute / 60, e.minute % 60, e.text);

		float a = 1.f - shown * 0.13f;
		float w = m_F.Measure(buf);
		m_F.DrawShadowed(hw - 22.f - w, -hh + 30.f + shown * 22.f, buf, 0.70f * a, 0.68f * a, 0.62f * a, a);
		++shown;
	}
}

// N — 가까운 주민 한 명의 속을 들여다본다. 성향과 욕구가 행동으로 이어지는지 확인하는 용도.
void Game::DrawInspector()
{
	int best = -1;
	float bestD = 10.f;

	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		if (!m_Sim.Visible(i)) continue;

		const Agent& a = m_Sim.At(i);
		float d = sqrtf((a.x - m_PX) * (a.x - m_PX) + (a.y - m_PY) * (a.y - m_PY));

		if (d < bestD)
		{
			bestD = d;
			best = i;
		}
	}

	if (m_State == GS_DIALOG && m_TalkingTo >= 0) best = m_TalkingTo;

	float hw = m_W * 0.5f, hh = m_H * 0.5f;
	float pw = 330.f, ph = 474.f;
	float cx = hw - 22.f - pw * 0.5f, top = hh - 20.f;

	m_R->Rect(cx, top - ph * 0.5f, pw, ph, 0.022f, 0.030f, 0.034f, 0.90f);
	m_R->Rect(cx, top - 1.f, pw, 2.f, 0.50f, 0.17f, 0.12f, 1.f);

	float x0 = cx - pw * 0.5f + 16.f;
	float y = top - 26.f;

	if (best < 0)
	{
		m_F.DrawShadowed(x0, y, "가까이에 주민이 없다.", 0.6f, 0.6f, 0.56f);
		return;
	}

	const Agent& a = m_Sim.At(best);
	const RoleDef& rd = RoleOf(a.role);
	char buf[160];

	m_FB.DrawShadowed(x0, y, a.name, 0.90f, 0.62f, 0.44f);
	y -= 28.f;

	sprintf_s(buf, "%s · %s%s", rd.title, FactionName(a.faction), a.nightShift ? " · 밤 근무" : "");
	m_F.DrawShadowed(x0, y, buf, 0.72f, 0.70f, 0.64f);
	y -= 22.f;

	sprintf_s(buf, "%s · 체격 %s · 키 %.2f · 활력 %.0f", AgeName(a.age), BuildName(a.build), a.height, a.vigor);
	m_F.DrawShadowed(x0, y, buf, 0.72f, 0.70f, 0.64f);
	y -= 22.f;

	const char* st = (a.state == ST_DOWNED) ? "쓰러짐" : GoalName(a.goal);
	sprintf_s(buf, "지금 %s   체력 %.0f/%.0f   재산 %d", st, a.hp, a.maxHp, a.wealth);
	m_F.DrawShadowed(x0, y, buf, 0.86f, 0.80f, 0.60f);
	y -= 30.f;

	// 막대 하나 — 이름, 값, 색
	const float BW = 170.f;

	m_F.DrawShadowed(x0, y, "성향", 0.56f, 0.58f, 0.54f);
	y -= 20.f;

	for (int k = 0; k < TRAIT_COUNT; ++k)
	{
		float v = a.trait[k] / 100.f;
		m_F.DrawShadowed(x0, y, TraitName(k), 0.66f, 0.64f, 0.58f);
		m_R->Rect(x0 + 110.f + BW * 0.5f, y - 6.f, BW, 8.f, 0.06f, 0.07f, 0.08f, 0.9f);
		m_R->Rect(x0 + 110.f + BW * v * 0.5f, y - 6.f, BW * v, 6.f, 0.40f, 0.52f, 0.66f, 1.f);
		y -= 18.f;
	}

	y -= 8.f;
	m_F.DrawShadowed(x0, y, "욕구", 0.56f, 0.58f, 0.54f);
	y -= 20.f;

	for (int k = 0; k < NEED_COUNT; ++k)
	{
		float v = a.need[k] / 100.f;
		float r = 0.30f + v * 0.60f, g = 0.62f - v * 0.40f;
		m_F.DrawShadowed(x0, y, NeedName(k), 0.66f, 0.64f, 0.58f);
		m_R->Rect(x0 + 110.f + BW * 0.5f, y - 6.f, BW, 8.f, 0.06f, 0.07f, 0.08f, 0.9f);
		m_R->Rect(x0 + 110.f + BW * v * 0.5f, y - 6.f, BW * v, 6.f, r, g, 0.22f, 1.f);
		y -= 18.f;
	}

	y -= 10.f;
	sprintf_s(buf, "나를 향한 태도 %+.0f   (%s 유효 친화도 %+.0f)", m_Sim.Attitude(best), FactionName(a.faction),
			  m_Sim.EffAffinity(a.faction));
	m_F.DrawShadowed(x0, y, buf, 0.72f, 0.70f, 0.64f);
	y -= 20.f;

	sprintf_s(buf, "내 카르마 %+.0f   악명 %.0f", m_Sim.Player().karma, m_Sim.Player().infamy);
	m_F.DrawShadowed(x0, y, buf, 0.50f, 0.52f, 0.50f);
}

/* ---------- 주민 공격 ---------- */

// 사거리 안에서 덤벼 오는 주민 중 가장 가까운 사람. 없으면 -1.
int Game::FindHostileNpc(float range, float* dist) const
{
	int best = -1;
	float bestD = range;

	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		if (!m_Sim.Targetable(i) || !m_Sim.HostileToPlayer(i)) continue;

		// 자동 사격은 실제로 덤벼 오는 사람만 겨눈다. 순찰병·간수는 F 로 직접 쏴야 한다
		const Agent& h = m_Sim.At(i);
		if (h.goal != GOAL_CONFRONT || h.role == ROLE_GUARD || h.role == ROLE_JAILER) continue;

		const Agent& a = m_Sim.At(i);
		float d = sqrtf((a.x - m_PX) * (a.x - m_PX) + (a.y - m_PY) * (a.y - m_PY));

		if (d < bestD)
		{
			bestD = d;
			best = i;
		}
	}

	*dist = bestD;
	return best;
}

// F — 가장 가까운 주민을 일부러 창으로 찌른다. J 는 적대하지 않는 주민을 겨누지 않는다.
void Game::AttackNpc()
{
	if (m_Jailed || m_FishState != FS_NONE) return;

	if (m_FireCd > 0.f) return;

	int best = -1;
	float bestD = 2.6f;

	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		if (!m_Sim.Targetable(i)) continue;

		const Agent& a = m_Sim.At(i);
		float d = sqrtf((a.x - m_PX) * (a.x - m_PX) + (a.y - m_PY) * (a.y - m_PY));

		if (d < bestD)
		{
			bestD = d;
			best = i;
		}
	}

	if (best < 0)
	{
		Toast("가까이에 주민이 없다.");
		return;
	}

	const Agent& a = m_Sim.At(best);
	float dx = a.x - m_PX;
	float dy = a.y - m_PY;
	float d = sqrtf(dx * dx + dy * dy);
	if (d < 0.001f) return;

	m_AimX = dx / d;
	m_AimY = dy / d;
	m_FaceX = m_AimX;
	m_FaceY = m_AimY;
	m_NoCombat = 0.f;

	SpearThrust(true);
}

// 쓰러지면 시작 지점으로 돌아가고 경험치를 조금 잃는다
void Game::PlayerDown()
{
	m_Stats.hp = m_Stats.maxHp;

	// 끌고 다니던 수배자는 달아난다
	if (m_Mode == MODE_TUTORIAL) m_Sim.ReleaseBound();

	// 굶어 쓰러졌으면 누군가 먹여 살렸다
	if (m_Hunger < 40.f) m_Hunger = 40.f;
	m_StarveMin = 0.f;
	m_HungerWarn = 0;
	m_Stats.xp = (int)(m_Stats.xp * 0.85f);

	if (m_Mode == MODE_LEVEL1)
	{
		m_PX = m_Level.SpawnX() + 0.5f;
		m_PY = m_Level.SpawnY() + 0.5f;
	}
	else
	{
		m_Sim.OnPlayerDown();

		// 수배 중에 쓰러지면 감옥에서 깨어난다
		if (m_Sim.PlayerCrime() >= 0)
		{
			m_Stats.hp = m_Stats.maxHp / 2;
			GoToJail();
			return;
		}

		m_PX = (float)World::START_X;
		m_PY = (float)World::START_Y;
	}

	m_VX = 0.f;
	m_VY = 0.f;
	Toast("쓰러졌다. 시작 지점으로 돌아왔다. (경험치 15% 손실)");
}
