#include "stdafx.h"
#include "Game.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstring>

// 챕터 진행. 규칙은 docs/CHAPTERS.md, 바탕은 docs/STORY.md.
//
// 대사는 여기 모아 둔다. 유머는 사람 쪽에만, 셈꾼 쪽에는 한 줄도 없다 (WORLD.md 8절).

static float Clamp01(float v)
{
	return v < 0.f ? 0.f : (v > 1.f ? 1.f : v);
}

/* ---------- 표 ---------- */

static const char* const CHAPTER_NAME[CH_COUNT] = {
	"서장 · 미납",
	"제1장 · 숲의 빚",
	"제2장 · 지워진 사람",
	"제3장 · 환산",
	"제4장 · 이름",
	"종장 · 장부의 마지막 페이지",
};

static const char* const CHAPTER_EPIGRAPH[CH_COUNT] = {
	"무엇이 빠졌는지 적어 오라.",
	"장부 조각은 숲에서 흘러나온다.",
	"마을 전체가 같은 날, 같은 사람을 잊었다.",
	"셈은 오늘 밤에도 있다.",
	"모든 항목에는 이름이 있다. 하나만 빼고.",
	"덮을 것인가, 펼칠 것인가.",
};

static const char* const CLUE_TEXT[CL_COUNT] = {
	"사냥꾼 — 유적은 동쪽 성문 밖 숲속에 있다",
	"유적에 들어갔다",
	"유적에서 장부 조각을 모았다",
	"조각을 들고 돌아왔다 — 날짜는 모두 -88일",
	"노파 — 식탁에 누구 것인지 모를 의자가 하나 남는다",
	"빨래하는 여인 — 소매의 이름 실만 빠진 옷",
	"서기 — -88일 장부 한 쪽은 처음부터 비어 있었다",
	"빈 집 — 기둥에 키를 잰 눈금, 이름만 지워져 있다",
	"여관 주인 — 그날 밤 술값이 한 사람 몫 더 남았다",
	"사제 — 역병은 하룻밤에 멎었다. 촌장이 셈을 했다",
	"소문 — 밤사이 누군가 셈을 했다",
	"거래자 — 자신은 아무것도 잃지 않았다고 한다",
	"대가를 치른 사람의 일을 매듭지었다",
	"이름을 말하려 했다",
	"깊은 유적에 들어갔다",
	"장부 0번 — 얻은 것: (먹칠)  치른 것: 이름",
};

static const char* const ENDING_NAME[6] = { "", "정산", "계승", "붕괴", "이탈", "무지" };

const char* ChapterName(int ch)
{
	return (ch >= 0 && ch < CH_COUNT) ? CHAPTER_NAME[ch] : "";
}

const char* ClueText(int c)
{
	return (c >= 0 && c < CL_COUNT) ? CLUE_TEXT[c] : "";
}

const char* EndingName(int e)
{
	return (e >= 0 && e < 6) ? ENDING_NAME[e] : "";
}

// 수작업 주민 번호 (World::Init 순서)
enum
{
	AU_ELDER = 0,
	AU_PEDDLER = 5,
	AU_PRIEST = 6,
	AU_GUARD = 7,
	AU_SCRIBE = 8,
	AU_WASHER = 10,
	AU_CRONE = 11,
	AU_HUNTER = 12,
	AU_INNKEEP = 13
};

// 종장에서 계승을 고를 수 있는 문턱 — 장부를 펼쳐 들 만큼 손이 더러운가
static const float SUCCESSION_KARMA = -30.f;
static const float SUCCESSION_INFAMY = 40.f;

// 무지 결말 — 이 날이 지나도록 종장에 닿지 못하면
static const int IGNORANCE_DAY = 60;

/* ---------- 기본 ---------- */

const char* Game::StoryChapterName() const
{
	return ChapterName(m_Story.chapter);
}

int Game::AgentByAuthored(int authored) const
{
	for (int i = 0; i < m_Sim.Count(); ++i)
	{
		const Agent& a = m_Sim.At(i);
		if (a.authored == authored) return a.alive ? i : -1;
	}

	return -1;
}

int Game::ClueCount(int from, int to) const
{
	int n = 0;
	for (int c = from; c <= to; ++c)
		if (m_Story.clue[c]) ++n;

	return n;
}

void Game::GiveClue(int c)
{
	if (c < 0 || c >= CL_COUNT || m_Story.clue[c]) return;

	m_Story.clue[c] = true;

	char buf[192];
	sprintf_s(buf, "단서 — %s", ClueText(c));
	Toast(buf);

	sprintf_s(buf, "장부에 적음 · %s", ClueText(c));
	m_Sim.StoryLog(buf);
}

void Game::StoryInit()
{
	m_Story = StoryState();
	m_Story.titleT = 4.f;
	m_StoryDialog = false;
	m_ChoiceId = CHOICE_NONE;
	m_PendingClue = -1;
	m_AfterChapter = -1;

	// 유적 입구 — 동쪽 성문 밖, 길에서 조금 비켜난 빈 땅
	int bx = 31, by = World_RoadY(31) + 3;
	bool found = false;

	for (int r = 0; r < 8 && !found; ++r)
	{
		for (int dy = -r; dy <= r && !found; ++dy)
		{
			for (int dx = -r; dx <= r && !found; ++dx)
			{
				int x = bx + dx, y = by + dy;
				if (m_World.Blocked(x, y) || m_World.G(x, y) == G_PATH) continue;

				m_EntranceX = (float)x;
				m_EntranceY = (float)y;
				found = true;
			}
		}
	}

	if (!found)
	{
		m_EntranceX = (float)bx;
		m_EntranceY = (float)by;
	}
}

void Game::OpenStoryDialog(const char* who, int agent, const char* const* lines, int n, int choice)
{
	if (n > 10) n = 10;
	if (n <= 0) return;

	for (int i = 0; i < n; ++i)
	{
		sprintf_s(m_LineBuf[i], "%s", lines[i]);
		m_LinePtr[i] = m_LineBuf[i];
	}

	m_Lines = m_LinePtr;
	m_LineCount = n;
	m_LineIdx = 0;
	sprintf_s(m_DialogWho, "%s", who);

	m_TalkingTo = agent;
	if (agent >= 0) m_Sim.Hold(agent, true, m_PX, m_PY);

	m_StoryDialog = true;
	m_ChoiceId = choice;
	m_State = GS_DIALOG;
}

/* ---------- 챕터 전환 ---------- */

void Game::StartChapter(int ch)
{
	if (ch < 0 || ch >= CH_COUNT) return;

	m_Story.chapter = ch;
	m_Story.titleT = 4.f;

	char buf[128];
	sprintf_s(buf, "— %s —", ChapterName(ch));
	m_Sim.StoryLog(buf);

	switch (ch)
	{
	case CH_FOREST:
	{
		const char* L[] = {
			"세 건 모두 날짜가 같소. -88일.",
			"들에서 줍는 장부 조각은 동쪽 성문 밖, 숲속 유적에서 흘러나온다고들 하지.",
			"조각을 모아 오시오. 날짜가 같다면, 그날 무슨 일이 있었는지 적혀 있을 거요.",
			"길은 사냥꾼이 알 거요. 늑대가 많다던데… 많은 게 문제가 아니라 겁을 안 내는 게 문제라더군.",
		};
		OpenStoryDialog("촌장", AgentByAuthored(AU_ELDER), L, 4, CHOICE_NONE);
		break;
	}

	case CH_ERASED:
	{
		const char* L[] = {
			"숲에서 가져온 조각을 맞춰 보았다. 날짜는 모두 -88일이다.",
			"[얻은 것] 역병의 끝.   [치른 것] ████",
			"그날 마을이 무언가를 얻었다. 그리고 누군가를 냈다.",
			"-88일을 기억하는 사람을 찾아라. 기억하지 못하는 방식으로라도.",
		};
		OpenStoryDialog("장부 조각", -1, L, 4, CHOICE_NONE);
		break;
	}

	case CH_RECKONING:
	{
		int target = -1;
		m_Story.dealer = m_Sim.StoryDeal(&target);
		m_Story.debtTarget = target;

		if (m_Story.dealer < 0 || target < 0)
		{
			// 마을이 이미 비어 셈할 사람조차 없다
			StartChapter(CH_NAME);
			return;
		}

		const char* L[] = {
			"밤사이 마을에 셈이 하나 있었다.",
			"누가 무엇을 얻었는지는 아직 모른다. 누가 치렀는지는 더 모른다.",
			"소문은 여관과 광장에서 빠르다.",
		};
		OpenStoryDialog("—", -1, L, 3, CHOICE_NONE);
		break;
	}

	case CH_NAME:
	{
		const char* L[] = {
			"모든 항목에는 이름이 둘 있다. 거래한 자, 그리고 치른 자.",
			"그런데 당신이 주운 조각들 어디에도 당신 이름은 없다. 당신 앞으로 온 항목에조차.",
			"노파는 처음부터 알고 있었던 것 같다.",
		};
		OpenStoryDialog("장부", -1, L, 3, CHOICE_NONE);
		break;
	}

	case CH_EPILOGUE:
	{
		// 붕괴는 시작 마을의 일이다 — 다른 마을의 죽음은 세지 않는다
		if (m_Sim.DeadCountIn(0) >= 6)
		{
			FinishEnding(END_COLLAPSE);
			return;
		}

		const char* L[] = {
			"깊은 유적 끝에서 장부 한 장을 찾았다. 번호는 0.",
			"[거래자] (비어 있음)   [얻은 것] ████████",
			"[치른 것] 이름.   [치른 자] 거래자 본인.",
			"먹칠 아래로 무언가 비친다. 읽으려 하면 눈이 미끄러진다.",
			"장부는 덮이기를, 혹은 펼쳐지기를 기다린다.",
		};
		OpenStoryDialog("장부 0번", -1, L, 5, CHOICE_FINAL);
		break;
	}

	default:
		break;
	}
}

/* ---------- 대화 ---------- */

bool Game::StoryTalk(int agent)
{
	if (m_Story.chapter == CH_PROLOGUE || m_Story.chapter == CH_EPILOGUE) return false;

	const Agent& a = m_Sim.At(agent);
	int au = a.authored;
	int ch = m_Story.chapter;

	char t[6][192];
	const char* L[8];
	int n = 0;
	int choice = CHOICE_NONE;
	int give = -1;

	if (ch == CH_FOREST)
	{
		if (au == AU_HUNTER && !m_Story.clue[CL_HUNTER_TALE])
		{
			L[n++] = "유적? 동쪽 성문으로 나가서 길 오른쪽 덤불이오. 돌계단이 보일 거요.";
			L[n++] = "안은 들어갈 때마다 길이 바뀌오. 웃기지? 나도 처음엔 웃었소.";
			L[n++] = "조각을 줍거든 날짜를 보시오. 다 같은 날일 거요.";
			L[n++] = "이거 가져가시오. 내 몫의 약인데, 나는 다치는 법을 잊었거든.";
			give = CL_HUNTER_TALE;
			AddItem(m_PX, m_PY, IT_POTION, true);
		}
		else if (au == AU_ELDER)
		{
			L[n++] = "동쪽 성문 밖 유적이오. 조각 셋이면 충분할 거요.";
			L[n++] = "…돌아오면 이름을 다시 물어보겠소. 그땐 적을 수 있기를.";
		}
	}
	else if (ch == CH_ERASED)
	{
		int priest = AgentByAuthored(AU_PRIEST);
		bool priestRole = (au == AU_PRIEST) || (priest < 0 && au == AU_CRONE && m_Story.clue[CL_EMPTY_CHAIR]);

		if (au == AU_CRONE && !m_Story.clue[CL_EMPTY_CHAIR])
		{
			L[n++] = "-88일? 그날 저녁상을 차렸지. 그릇을 다섯 개 놓았는데 식구는 넷이었어.";
			L[n++] = "아무도 앉지 않는 의자가 하나 있어. 치우려고 하면 손이 안 가.";
			L[n++] = "누구 의자냐고? 그걸 알면 내가 여기 이러고 있겠나.";
			give = CL_EMPTY_CHAIR;
		}
		else if (au == AU_WASHER && !m_Story.clue[CL_NAMELESS_SHIRT])
		{
			L[n++] = "이 옷 좀 보세요. 소매 안쪽에 이름을 수놓는 게 이 마을 풍습이거든요.";
			L[n++] = "실이 빠진 자리는 있는데, 실만 없어요. 뜯은 자국도 없이.";
			L[n++] = "주인이요? 몰라요. 매주 빨아요. 빨아야 할 것 같아서.";
			give = CL_NAMELESS_SHIRT;
		}
		else if (au == AU_SCRIBE && !m_Story.clue[CL_BLANK_PAGE])
		{
			if (a.goal == GOAL_WORK)
			{
				L[n++] = "-88일 장부 말이오? 한 쪽이 통째로 비어 있소.";
				L[n++] = "찢긴 게 아니오. 지운 것도 아니고. 처음부터 비어 있던 것처럼 비어 있소.";
				L[n++] = "규정상 빈 쪽은 '기입 사항 없음'으로 처리하오. …규정이 그렇소.";
				give = CL_BLANK_PAGE;
			}
			else
			{
				L[n++] = "장부는 근무 시간에 길드 지부에서만 여오. 규정이오.";
				L[n++] = "아침 여덟 시부터요. 늦으면 '늦었음'으로 기입하오.";
			}
		}
		else if (au == AU_INNKEEP && !m_Story.clue[CL_EXTRA_TAB])
		{
			L[n++] = "그날 밤 술값 장부를 맞춰 보면 한 사람 몫이 남아요.";
			L[n++] = "금액은 있는데 이름이 없어. 외상도 아니고, 낸 돈이에요.";
			L[n++] = "누가 냈는지 모르는 돈은 처음이라… 아직 안 썼어요. 쓰면 안 될 것 같아서.";
			give = CL_EXTRA_TAB;
		}
		else if (priestRole && !m_Story.clue[CL_PLAGUE_TRUTH])
		{
			int found = ClueCount(CL_EMPTY_CHAIR, CL_EXTRA_TAB);

			if (found >= 3)
			{
				L[n++] = "…의자, 옷, 빈 장부. 거기까지 모았다면 숨길 이유가 없소.";
				L[n++] = "그해 역병은 하룻밤에 멎었소. 기도로는 그렇게 되지 않소.";
				L[n++] = "촌장이 셈을 했소. 마을 전체를 걸고.";
				L[n++] = "값은 우리가 냈소. 누구를 냈는지는… 나도 모르오. 모르게 되는 게 값이니까.";
				L[n++] = "교회는 셈을 금하오. 이 일을 어떻게 하시겠소?";
				choice = CHOICE_ELDER;
			}
			else
			{
				sprintf_s(t[0], "아직 할 말이 없소. -88일을 아는 사람을 더 찾아보시오. (%d / 3)", found);
				L[n++] = t[0];
			}
		}
		else if (au == AU_ELDER && m_Story.choice[CS_ELDER] == 0)
		{
			L[n++] = "-88일? 그날은 비가 왔지. 아마.";
			L[n++] = "…아니, 맑았던가. 접수 서류에 날씨 칸이 없어서 말이오.";
		}
	}
	else if (ch == CH_RECKONING)
	{
		int dealer = m_Story.dealer;
		int target = m_Story.debtTarget;
		bool gossip = (au == AU_INNKEEP || au == AU_PEDDLER || au == AU_WASHER || au == AU_GUARD);

		if (gossip && !m_Story.clue[CL_RUMOR] && dealer >= 0)
		{
			sprintf_s(t[0], "들었소? %s 말이오. 어젯밤 숲 가장자리에 혼자 서 있었다더군.", m_Sim.At(dealer).name);
			sprintf_s(t[1], "아침엔 얼굴이 폈소. 빚이 줄었는지, 애 열이 내렸는지.");
			L[n++] = t[0];
			L[n++] = t[1];
			L[n++] = "얼굴이 펴진 사람이 있으면, 어딘가 구겨진 사람도 있는 법이오.";
			give = CL_RUMOR;
		}
		else if (agent == dealer && m_Story.clue[CL_RUMOR] && !m_Story.clue[CL_DEALER])
		{
			L[n++] = "…셈이요? 무슨 말인지 모르겠소.";
			L[n++] = "나는 아무것도 잃지 않았소. 정말이오. 거울을 봐도, 주머니를 봐도.";
			sprintf_s(t[0], "그런데 %s 손이 이상하다더군. 연장을 처음 쥐는 사람처럼 쥔다고.", m_Sim.At(target).name);
			L[n++] = t[0];
			L[n++] = "그건 내 탓이 아니오. 나는… 그 사람을 고르지 않았소.";
			give = CL_DEALER;
		}
		else if (agent == target && m_Story.clue[CL_DEALER] && m_Story.choice[CS_DEBT] == 0)
		{
			L[n++] = "손이… 연장을 기억하지 못해요. 어제까지 쓰던 건데.";
			L[n++] = "누가 그랬냐고요? 아무도요. 그냥 아침에 이랬어요.";
			L[n++] = "장부에 적혀 있다면, 갚으면 돌아오는 건가요?";
			choice = CHOICE_DEBT;
		}
	}
	else if (ch == CH_NAME)
	{
		int crone = AgentByAuthored(AU_CRONE);
		bool teller = (au == AU_CRONE) || (crone < 0 && au == AU_ELDER);

		if (teller && !m_Story.clue[CL_SELF_NAME])
		{
			L[n++] = "왔군. 젊은이, 자네도 이미 냈어. 눈이 그렇게 생겼거든.";
			L[n++] = "나는 세 번 냈네. 세 번 다 무얼 냈는지 몰라. 그래서 아직 살아 있지.";
			L[n++] = "자네 이름을 말해 보게.";
			choice = CHOICE_NAME;
		}
	}

	if (n == 0) return false;

	m_PendingClue = give;
	OpenStoryDialog(a.name, agent, L, n, choice);
	return true;
}

bool Game::StoryInteractPlace()
{
	if (m_Mode != MODE_TUTORIAL) return false;

	float dx = m_PX - m_EntranceX, dy = m_PY - m_EntranceY;

	if (dx * dx + dy * dy < 1.8f * 1.8f)
	{
		bool forest = (m_Story.chapter == CH_FOREST);
		bool deep = (m_Story.chapter == CH_NAME && m_Story.clue[CL_SELF_NAME]);

		if (forest || deep)
		{
			EnterDungeon(deep ? 2 : 1);
			return true;
		}

		Toast("덤불에 가려진 돌계단. 지금은 내려갈 이유가 없다.");
		return true;
	}

	if (m_Story.chapter == CH_ERASED && !m_Story.clue[CL_EMPTY_HOUSE])
	{
		float hx, hy;

		if (m_Sim.DoorOf(World_EmptyHouse(), &hx, &hy))
		{
			float ex = m_PX - hx, ey = m_PY - hy;

			if (ex * ex + ey * ey < 1.8f * 1.8f)
			{
				const char* L[] = {
					"문은 잠겨 있지 않다. 먼지가 고르게 앉아 있다.",
					"식탁에 그릇이 둘, 숟가락이 하나.",
					"기둥에 아이 키를 잰 눈금이 일곱 개. 눈금마다 날짜가 있고, 이름 칸만 비어 있다.",
					"마지막 눈금의 날짜는 -89일이다.",
				};
				m_PendingClue = CL_EMPTY_HOUSE;
				OpenStoryDialog("빈 집", -1, L, 4, CHOICE_NONE);
				return true;
			}
		}
	}

	return false;
}

void Game::StoryDialogEnd()
{
	if (m_TalkingTo >= 0) m_Sim.Hold(m_TalkingTo, false, m_PX, m_PY);

	m_TalkingTo = -1;
	m_StoryDialog = false;
	m_ChoiceId = CHOICE_NONE;
	m_State = GS_PLAY;

	if (m_PendingClue >= 0)
	{
		int c = m_PendingClue;
		m_PendingClue = -1;
		GiveClue(c);
	}

	if (m_AfterChapter >= 0)
	{
		int ch = m_AfterChapter;
		m_AfterChapter = -1;
		StartChapter(ch);
	}
}

/* ---------- 선택 ---------- */

bool Game::ChoiceOption(int id, int i, const char** text) const
{
	static const char* const ELDER[3] = { "촌장을 교회에 고발한다", "덮어 둔다", "촌장에게 직접 묻는다" };
	static const char* const DEBT[3] = { "대신 갚는다  (동전 20)", "길드 환산사에게 넘긴다", "모른 척한다" };
	static const char* const NAME[3] = { "이름을 말한다", "말하지 않는다", 0 };
	static const char* const FINAL[3] = { "장부를 정산한다 — 누군가 대신 치른다",
										  "장부를 펼쳐 든다 — 셈꾼의 자리에 앉는다", "장부를 두고 마을을 떠난다" };

	*text = 0;
	if (i < 0 || i > 2) return false;

	switch (id)
	{
	case CHOICE_ELDER:
		*text = ELDER[i];
		return true;

	case CHOICE_DEBT:
		*text = DEBT[i];
		return (i != 0) || m_Stats.coins >= 20;

	case CHOICE_NAME:
		*text = NAME[i];
		return *text != 0;

	case CHOICE_ARREST:
		return ArrestOption(i, text);

	case CHOICE_FINAL:
	{
		*text = FINAL[i];
		const Standing& s = m_Sim.Player();
		return (i != 1) || s.karma <= SUCCESSION_KARMA || s.infamy >= SUCCESSION_INFAMY;
	}

	default:
		return false;
	}
}

void Game::StoryChoose(int pick)
{
	const char* text = 0;
	int id = m_ChoiceId;

	if (!ChoiceOption(id, pick - 1, &text))
	{
		if (text)
			Toast((id == CHOICE_DEBT || id == CHOICE_ARREST) ? "동전이 모자란다." : "그 길은 아직 열리지 않았다.");
		return;
	}

	// 지금 대화를 닫고 결과를 새 대화로 보여 준다
	int agent = m_TalkingTo;
	char who[48];
	sprintf_s(who, "%s", m_DialogWho);

	if (agent >= 0) m_Sim.Hold(agent, false, m_PX, m_PY);
	m_ChoiceId = CHOICE_NONE;

	char t[4][192];
	const char* L[6];
	int n = 0;

	switch (id)
	{
	case CHOICE_ELDER:
		m_Story.choice[CS_ELDER] = pick;
		m_PendingClue = CL_PLAGUE_TRUTH;
		m_AfterChapter = CH_RECKONING;

		if (pick == 1)
		{
			m_Sim.StoryFaction(FACTION_CHURCH, 12.f);
			m_Sim.StoryFaction(FACTION_VILLAGE, -10.f);
			m_Sim.StoryKarma(2.f, 0.f);
			m_Sim.StoryLog("촌장이 교회에 불려 갔다");
			L[n++] = "사제가 고개를 끄덕인다. 「교회가 조사하겠소.」";
			L[n++] = "그날 오후, 촌장이 모자를 벗어 들고 교회로 걸어갔다.";
			L[n++] = "광장의 사람들은 이유를 몰랐다. 모르는 채로 촌장을 흘겨봤다.";
		}
		else if (pick == 2)
		{
			m_Sim.StoryFaction(FACTION_VILLAGE, 8.f);
			m_Sim.StoryFaction(FACTION_CHURCH, -6.f);
			L[n++] = "「…그게 마을을 위한 거겠지.」";
			L[n++] = "사제는 더 묻지 않았다. 묻지 않는 것도 교회의 일이라는 듯이.";
		}
		else
		{
			L[n++] = "촌장을 찾아가 물었다.";
			L[n++] = "「…내가 무엇을 냈는지 알면, 그걸 다시 사고 싶어질 거요.」";
			L[n++] = "「그래서 모르는 채로 두었소. 그게 내 몫의 값이오.」";
			L[n++] = "「접수는 끝났소. 다음 손님.」";
		}
		break;

	case CHOICE_DEBT:
	{
		int target = m_Story.debtTarget;
		const char* tn = (target >= 0) ? m_Sim.At(target).name : "그 사람";

		m_Story.choice[CS_DEBT] = pick;
		m_PendingClue = CL_DEBT_RESOLVED;
		m_AfterChapter = CH_NAME;

		if (pick == 1)
		{
			m_Stats.coins -= 20;
			m_Sim.StoryKarma(18.f, -6.f);
			m_Sim.SetDeficit(target, false);
			m_Sim.StoryLog("누군가 남의 빚을 대신 갚았다");
			L[n++] = "동전 스무 닢을 장부 위에 올려 두었다. 아무도 받으러 오지 않았는데, 다음 날 동전은 없었다.";
			sprintf_s(t[0], "%s의 손이 연장 자루를 기억해 냈다.", tn);
			L[n++] = t[0];
			L[n++] = "누군가 대신 갚을 수 있다는 것. 장부는 그것도 받는다.";
		}
		else if (pick == 2)
		{
			m_Sim.StoryFaction(FACTION_GUILD, 12.f);
			m_Sim.StoryFaction(FACTION_DEBTOR, -10.f);
			m_Sim.StoryKarma(-3.f, 0.f);
			L[n++] = "환산사가 항목을 옮겨 적었다. 「수수료는 받지 않겠소. 이번엔.」";
			sprintf_s(t[0], "%s의 결손은 길드 장부에 '회수 예정'으로 남았다. 회수한 사례는 아직 없다.", tn);
			L[n++] = t[0];
		}
		else
		{
			L[n++] = "당신은 아무 말도 하지 않았다.";
			sprintf_s(t[0], "%s은(는) 오늘도 연장을 처음 쥐는 사람처럼 쥐었다.", tn);
			L[n++] = t[0];
		}
		break;
	}

	case CHOICE_NAME:
		m_Story.choice[CS_NAME] = pick;
		m_PendingClue = CL_SELF_NAME;

		if (pick == 1)
		{
			L[n++] = "당신은 이름을 말했다.";
			L[n++] = "…입이 움직였다. 소리가 나지 않았다. 다시 해 봐도 마찬가지였다.";
			L[n++] = "「그렇지. 자네가 낸 건 그거야.」";
		}
		else
		{
			L[n++] = "당신은 아무 말도 하지 않았다.";
			L[n++] = "「말 안 해도 알아. 이름 없는 얼굴은 금방 티가 나거든.」";
		}

		L[n++] = "「장부 0번. 깊은 유적 끝에 있을 거네. 같은 계단으로 내려가게.」";
		break;

	case CHOICE_ARREST:
		ArrestChoose(pick, agent);
		return;

	case CHOICE_FINAL:
		m_Story.choice[CS_FINAL] = pick;
		m_State = GS_PLAY;
		m_StoryDialog = false;
		m_TalkingTo = -1;
		FinishEnding(pick == 1 ? END_SETTLED : (pick == 2 ? END_SUCCESSION : END_DEPARTURE));
		return;

	default:
		break;
	}

	OpenStoryDialog(who, agent, L, n, CHOICE_NONE);
}

/* ---------- 유적 ---------- */

void Game::EnterDungeon(int depth)
{
	m_Story.depth = depth;

	if (depth == 1) GiveClue(CL_FOREST_ENTER);
	if (depth == 2) GiveClue(CL_DEEP_ENTER);

	EnterLevel1();

	// 조각 목표 — 이 유적에 실제로 있는 만큼만 요구한다
	int pages = 0;
	for (size_t i = 0; i < m_Items.size(); ++i)
		if (m_Items[i].alive && m_Items[i].kind == IT_SHARD) ++pages;

	m_Story.pagesAtEntry = m_Stats.shards;
	m_Story.pagesNeeded = (pages < 3) ? pages : 3;

	char buf[192];

	if (depth == 2)
	{
		// 깊은 유적 — 짐승이 질기고 값지다
		for (int i = 0; i < m_Beasts.Count(); ++i)
		{
			Beast* b = m_Beasts.Mutable(i);
			b->maxHp = (int)(b->maxHp * 1.7f);
			b->hp = b->maxHp;
			b->xp = (int)(b->xp * 1.5f);
		}

		sprintf_s(buf, "깊은 유적 — 장부 0번은 출구 너머에 있다.  (적 %d)", m_Beasts.AliveCount());
	}
	else
	{
		sprintf_s(buf, "숲의 유적 — 장부 조각 %d개를 모아 출구로 나가라.  (적 %d)", m_Story.pagesNeeded,
				  m_Beasts.AliveCount());
	}

	Toast(buf);
}

void Game::ReturnToVillage()
{
	m_Mode = MODE_TUTORIAL;
	m_State = GS_PLAY;
	m_Cleared = false;

	for (int i = 0; i < BULLET_MAX; ++i) m_Bullets[i].alive = false;

	m_Items.clear();

	m_PX = m_EntranceX;
	m_PY = m_EntranceY;
	m_VX = 0.f;
	m_VY = 0.f;
	m_CamWX = m_PX;
	m_CamWY = m_PY;

	m_World.EnsureAround(m_PX, m_PY, 3);
	m_Beasts.Init(m_World, m_PX, m_PY);

	BuildScene();
	m_Monitor.PushHello();
}

void Game::OnDungeonExit()
{
	m_Cleared = false;

	int got = m_Stats.shards - m_Story.pagesAtEntry;

	if (m_Story.depth == 2)
	{
		ReturnToVillage();
		GiveClue(CL_LEDGER_ZERO);
		StartChapter(CH_EPILOGUE);
		return;
	}

	ReturnToVillage();

	if (m_Story.chapter != CH_FOREST) return;

	if (got >= m_Story.pagesNeeded)
	{
		GiveClue(CL_FOREST_PAGES);
		GiveClue(CL_FOREST_EXIT);
		StartChapter(CH_ERASED);
	}
	else
	{
		char buf[160];
		sprintf_s(buf, "조각이 모자란다 (%d / %d). 유적은 들어갈 때마다 모양이 바뀐다 — 다시 들어가라.", got,
				  m_Story.pagesNeeded);
		Toast(buf);
	}
}

/* ---------- 매 프레임 ---------- */

void Game::StoryUpdate(float dt)
{
	if (m_Story.titleT > 0.f) m_Story.titleT -= dt;

	if (m_Mode != MODE_TUTORIAL || m_State == GS_END || m_Story.ending != END_NONE) return;

	// 붕괴 — 플레이어가 마을을 비웠다. 챕터와 상관없이 끝난다.
	if (m_Story.chapter >= CH_FOREST && m_Sim.DeadCountIn(0) >= 6 && m_State == GS_PLAY)
	{
		FinishEnding(END_COLLAPSE);
		return;
	}

	// 무지 — 너무 오래 묻지 않았다
	if (m_Story.chapter < CH_EPILOGUE && m_Sim.Clock().day > IGNORANCE_DAY && m_State == GS_PLAY)
	{
		FinishEnding(END_IGNORANCE);
		return;
	}

	if (m_State != GS_PLAY) return;

	// 3장 — 얽힌 사람이 죽으면 장부가 알아서 매듭짓는다
	if (m_Story.chapter == CH_RECKONING)
	{
		int target = m_Story.debtTarget;
		int dealer = m_Story.dealer;

		if (target >= 0 && !m_Sim.At(target).alive && m_Story.choice[CS_DEBT] == 0)
		{
			m_Story.choice[CS_DEBT] = 4;
			Toast("대가를 치른 사람이 죽었다. 장부는 그 항목에 줄을 그었다.");
			GiveClue(CL_DEBT_RESOLVED);
			StartChapter(CH_NAME);
			return;
		}

		if (dealer >= 0 && !m_Sim.At(dealer).alive && !m_Story.clue[CL_DEALER])
		{
			m_Story.clue[CL_RUMOR] = true;
			GiveClue(CL_DEALER);
		}
	}

	// 4장 — 이름을 물어 줄 사람이 모두 죽었다
	if (m_Story.chapter == CH_NAME && !m_Story.clue[CL_SELF_NAME] && AgentByAuthored(AU_CRONE) < 0 &&
		AgentByAuthored(AU_ELDER) < 0)
	{
		Toast("이름을 물어 줄 사람이 남지 않았다. 계단은 열려 있다.");
		GiveClue(CL_SELF_NAME);
	}

	// 2장 — 사제가 없으면 노파가, 노파도 없으면 장부가 직접 말한다
	if (m_Story.chapter == CH_ERASED && !m_Story.clue[CL_PLAGUE_TRUTH] && ClueCount(CL_EMPTY_CHAIR, CL_EXTRA_TAB) >= 3 &&
		AgentByAuthored(AU_PRIEST) < 0 && AgentByAuthored(AU_CRONE) < 0)
	{
		m_Story.choice[CS_ELDER] = 2;
		GiveClue(CL_PLAGUE_TRUTH);
		StartChapter(CH_RECKONING);
	}
}

void Game::FinishEnding(int ending)
{
	m_Story.ending = ending;
	m_Story.choice[CS_FINAL] = ending;

	if (ending == END_SETTLED)
	{
		// 값은 당신과 가장 가까운 사람이 치른다. 당신은 고르지 않는다 (STORY.md 3절)
		int best = -1;
		float bv = -1e9f;

		for (int i = 0; i < m_Sim.Count(); ++i)
		{
			if (!m_Sim.At(i).alive) continue;

			float v = m_Sim.PlayerBond(i);

			if (v > bv)
			{
				bv = v;
				best = i;
			}
		}

		m_Story.payer = best;
		if (best >= 0) m_Sim.SetDeficit(best, true);
	}

	char buf[96];
	sprintf_s(buf, "결말 · %s", EndingName(ending));
	m_Sim.StoryLog(buf);

	if (m_TalkingTo >= 0) m_Sim.Hold(m_TalkingTo, false, m_PX, m_PY);

	m_TalkingTo = -1;
	m_StoryDialog = false;
	m_ChoiceId = CHOICE_NONE;
	m_State = GS_END;
	m_EndTimer = 0.f;
}

// 9 — 개발용. 지금 챕터의 조건을 채우고 다음으로 넘긴다
void Game::StoryDebugSkip()
{
	if (m_State == GS_END) return;

	if (m_State == GS_DIALOG)
	{
		if (m_TalkingTo >= 0) m_Sim.Hold(m_TalkingTo, false, m_PX, m_PY);

		m_TalkingTo = -1;
		m_StoryDialog = false;
		m_ChoiceId = CHOICE_NONE;
		m_PendingClue = -1;
		m_AfterChapter = -1;
		m_State = GS_PLAY;
	}

	if (m_Mode == MODE_LEVEL1)
	{
		m_Stats.shards = m_Story.pagesAtEntry + m_Story.pagesNeeded;
		OnDungeonExit();
		return;
	}

	switch (m_Story.chapter)
	{
	case CH_PROLOGUE:
		for (int i = 0; i < 3; ++i) m_Recorded[i] = true;

		m_RecordCount = 3;
		m_Reported = true;
		TintFlash(0.18f, 0.96f, 1.f);
		StartChapter(CH_FOREST);
		break;

	case CH_FOREST:
		m_Story.clue[CL_FOREST_ENTER] = true;
		m_Story.clue[CL_FOREST_PAGES] = true;
		GiveClue(CL_FOREST_EXIT);
		StartChapter(CH_ERASED);
		break;

	case CH_ERASED:
		m_Story.clue[CL_EMPTY_CHAIR] = true;
		m_Story.clue[CL_NAMELESS_SHIRT] = true;
		m_Story.clue[CL_BLANK_PAGE] = true;
		m_Story.choice[CS_ELDER] = 3;
		GiveClue(CL_PLAGUE_TRUTH);
		StartChapter(CH_RECKONING);
		break;

	case CH_RECKONING:
		m_Story.clue[CL_RUMOR] = true;
		m_Story.clue[CL_DEALER] = true;
		m_Story.choice[CS_DEBT] = 3;
		GiveClue(CL_DEBT_RESOLVED);
		StartChapter(CH_NAME);
		break;

	case CH_NAME:
		m_Story.clue[CL_SELF_NAME] = true;
		m_Story.clue[CL_DEEP_ENTER] = true;
		GiveClue(CL_LEDGER_ZERO);
		StartChapter(CH_EPILOGUE);
		break;

	default:
		break;
	}
}

/* ---------- 그리기 ---------- */

// 목표 목록 — 오른쪽 위
void Game::DrawStoryPanel()
{
	m_StoryPanelBottom = m_H * 0.5f - 14.f;
	if (m_State == GS_END) return;

	char line[6][192];
	bool done[6];
	int n = 0;
	const StoryState& s = m_Story;

	switch (s.chapter)
	{
	case CH_PROLOGUE:
		sprintf_s(line[n], "어부·나무꾼·아이에게서 결손을 기록한다  (%d / 3)", m_RecordCount);
		done[n++] = m_RecordCount >= 3;
		sprintf_s(line[n], "광장의 촌장에게 보고한다");
		done[n++] = false;
		break;

	case CH_FOREST:
	{
		int got = m_Stats.shards - s.pagesAtEntry;
		if (m_Mode != MODE_LEVEL1) got = 0;

		sprintf_s(line[n], "(선택) 사냥꾼에게 유적 가는 길을 묻는다");
		done[n++] = s.clue[CL_HUNTER_TALE];
		sprintf_s(line[n], "동쪽 성문 밖 유적 입구로 간다");
		done[n++] = s.clue[CL_FOREST_ENTER];
		sprintf_s(line[n], "유적에서 장부 조각을 모은다  (%d / %d)", got < 0 ? 0 : got, s.pagesNeeded);
		done[n++] = s.clue[CL_FOREST_PAGES] || (m_Mode == MODE_LEVEL1 && got >= s.pagesNeeded);
		sprintf_s(line[n], "출구로 나가 조각을 가져온다");
		done[n++] = s.clue[CL_FOREST_EXIT];
		break;
	}

	case CH_ERASED:
	{
		int found = ClueCount(CL_EMPTY_CHAIR, CL_EXTRA_TAB);
		sprintf_s(line[n], "-88일의 흔적을 찾는다  (%d / 3)", found > 3 ? 3 : found);
		done[n++] = found >= 3;
		sprintf_s(line[n], "  노파 · 빨래하는 여인 · 서기 · 여관 주인 · 빈 집");
		done[n++] = false;
		sprintf_s(line[n], "교회의 사제를 찾아간다");
		done[n++] = s.clue[CL_PLAGUE_TRUTH];
		break;
	}

	case CH_RECKONING:
	{
		const char* dn = (s.dealer >= 0 && s.clue[CL_RUMOR]) ? m_Sim.At(s.dealer).name : "?";
		const char* tn = (s.debtTarget >= 0 && s.clue[CL_DEALER]) ? m_Sim.At(s.debtTarget).name : "?";

		sprintf_s(line[n], "소문을 듣는다  (여관 · 행상인 · 빨래터 · 순찰병)");
		done[n++] = s.clue[CL_RUMOR];
		sprintf_s(line[n], "거래자와 이야기한다  — %s", dn);
		done[n++] = s.clue[CL_DEALER];
		sprintf_s(line[n], "대가를 치른 사람을 찾는다  — %s", tn);
		done[n++] = s.clue[CL_DEBT_RESOLVED];
		break;
	}

	case CH_NAME:
		sprintf_s(line[n], "노파를 찾아간다");
		done[n++] = s.clue[CL_SELF_NAME];
		sprintf_s(line[n], "깊은 유적에서 장부 0번을 찾는다  (같은 입구)");
		done[n++] = s.clue[CL_LEDGER_ZERO];
		break;

	default:
		sprintf_s(line[n], "장부 0번을 어떻게 할지 정한다");
		done[n++] = false;
		break;
	}

	// 길잡이가 "다음 목표" 로 쓰는 첫 미완료 항목
	m_StoryNext[0] = 0;
	for (int i = 0; i < n; ++i)
	{
		if (done[i] || line[i][0] == ' ') continue;

		strcpy_s(m_StoryNext, line[i]);
		break;
	}

	float hw = m_W * 0.5f, hh = m_H * 0.5f;
	const float W = 430.f;
	float h = 46.f + n * 22.f;
	float top = hh - 14.f;

	// N 정보 창이 오른쪽 위를 쓰고 있으면 그 아래로
	if (m_Inspect && m_Mode == MODE_TUTORIAL) top -= 488.f;
	m_StoryPanelBottom = top - h;

	float cx = hw - 18.f - W * 0.5f;
	m_R->Rect(cx, top - h * 0.5f, W, h, 0.024f, 0.032f, 0.036f, 0.86f);
	m_R->Rect(cx, top - 32.f, W, 1.2f, 0.50f, 0.17f, 0.12f, 0.9f);

	float x0 = cx - W * 0.5f + 14.f;
	m_FB.DrawShadowed(x0, top - 8.f, ChapterName(s.chapter), 0.90f, 0.62f, 0.44f);

	for (int i = 0; i < n; ++i)
	{
		char buf[220];
		bool sub = (line[i][0] == ' ');
		sprintf_s(buf, "%s %s", sub ? " " : (done[i] ? "■" : "□"), line[i]);

		float k = done[i] ? 0.48f : (sub ? 0.56f : 0.86f);
		m_F.DrawShadowed(x0, top - 44.f - i * 22.f, buf, k, k * 0.97f, k * 0.90f);
	}
}

// 마을의 이야기 지점 — 유적 입구, 빈 집
void Game::DrawStoryMarkers()
{
	if (m_Mode != MODE_TUTORIAL) return;

	float sx, sy;
	ToScreen(m_EntranceX, m_EntranceY, &sx, &sy);

	bool open = (m_Story.chapter == CH_FOREST) || (m_Story.chapter == CH_NAME && m_Story.clue[CL_SELF_NAME]);
	float p = 0.6f + 0.4f * sinf(m_Time * 2.4f);
	float fog = 1.f - FogT(m_EntranceX, m_EntranceY);

	// 돌계단 구멍
	m_R->Ellipse(sx, sy + 2.f, 22.f, 11.f, 16, 0.16f * fog, 0.15f * fog, 0.14f * fog, 0.95f);
	m_R->Ellipse(sx, sy + 2.f, 15.f, 7.5f, 14, 0.01f, 0.01f, 0.02f, 1.f);

	if (open) m_R->FxQuad(2, sx, sy + 12.f, 110.f * p, 70.f * p, 0.f, 0.f, 1.f, 1.f, 7.f, 0.4f, 0.55f, 0.75f, 1.f, 0.55f * p * fog);

	float d = sqrtf((m_PX - m_EntranceX) * (m_PX - m_EntranceX) + (m_PY - m_EntranceY) * (m_PY - m_EntranceY));

	if (d < 7.f)
	{
		const char* label = open ? "유적 입구  [E]" : "돌계단";
		float w = m_F.Measure(label);
		m_F.DrawShadowed(sx - w * 0.5f, sy + 44.f, label, open ? 1.1f : 0.6f, open ? 1.0f : 0.6f, open ? 0.8f : 0.6f,
						 Clamp01((7.f - d) / 3.f));
	}

	if (m_Story.chapter != CH_ERASED || m_Story.clue[CL_EMPTY_HOUSE]) return;

	float hx, hy;
	if (!m_Sim.DoorOf(World_EmptyHouse(), &hx, &hy)) return;

	float e = sqrtf((m_PX - hx) * (m_PX - hx) + (m_PY - hy) * (m_PY - hy));
	if (e > 9.f) return;

	ToScreen(hx, hy, &sx, &sy);
	m_R->Ellipse(sx, sy + 3.f, 12.f, 6.f, 12, 0.6f, 0.58f, 0.52f, 0.12f * p);

	if (e < 5.f)
	{
		const char* label = "빈 집  [E]";
		float w = m_F.Measure(label);
		m_F.DrawShadowed(sx - w * 0.5f, sy + 34.f, label, 0.8f, 0.78f, 0.72f, Clamp01((5.f - e) / 2.f));
	}
}

// 제목 카드, 선택지, 결말 화면 — HUD 위에 그린다
void Game::DrawStoryOverlay()
{
	m_R->SetQueue(RQ_UI);

	if (m_State == GS_END)
	{
		DrawEnding();
		return;
	}

	float hh = m_H * 0.5f;

	// 선택지 — 대화창 바로 위
	if (m_State == GS_DIALOG && m_StoryDialog && m_ChoiceId != CHOICE_NONE && m_LineIdx >= m_LineCount - 1)
	{
		int cnt = 0;
		const char* text = 0;

		for (int i = 0; i < 3; ++i)
		{
			ChoiceOption(m_ChoiceId, i, &text);
			if (text) ++cnt;
		}

		float bw = 560.f, bh = 24.f + cnt * 30.f;
		float cy = -hh + 170.f + bh * 0.5f;
		m_R->Rect(0.f, cy, bw, bh, 0.022f, 0.030f, 0.034f, 0.95f);
		m_R->Rect(0.f, cy - bh * 0.5f, bw, 1.4f, 0.50f, 0.17f, 0.12f, 1.f);

		for (int i = 0, row = 0; i < 3; ++i)
		{
			bool ok = ChoiceOption(m_ChoiceId, i, &text);
			if (!text) continue;

			char buf[200];
			sprintf_s(buf, "%d   %s", i + 1, text);
			float k = ok ? 1.f : 0.42f;
			m_F.DrawShadowed(-bw * 0.5f + 20.f, cy + bh * 0.5f - 22.f - row * 30.f, buf, 1.1f * k, 0.98f * k, 0.80f * k);
			++row;
		}
	}

	// 챕터 제목 카드 — 창이 열려 있으면 창 글자와 겹치므로 미룬다 (시간은 그대로 흐른다)
	if (m_Story.titleT > 0.f && !GuidePanelOpen())
	{
		float t = m_Story.titleT;
		float a = Clamp01((4.f - t) * 1.6f) * Clamp01(t * 1.2f);
		const char* name = ChapterName(m_Story.chapter);
		const char* epi = CHAPTER_EPIGRAPH[m_Story.chapter];

		m_R->Rect(0.f, 110.f, (float)m_W, 120.f, 0.f, 0.f, 0.f, 0.55f * a);

		float w = m_FB.Measure(name);
		m_FB.DrawShadowed(-w * 0.5f, 140.f, name, 1.25f, 1.05f, 0.85f, a);

		float w2 = m_F.Measure(epi);
		m_F.DrawShadowed(-w2 * 0.5f, 98.f, epi, 0.80f, 0.78f, 0.72f, a);
	}
}

void Game::DrawEnding()
{
	float t = Clamp01(m_EndTimer * 0.5f);
	m_R->Rect(0.f, 0.f, (float)m_W, (float)m_H, 0.f, 0.f, 0.f, 0.88f * t);

	if (m_EndTimer < 1.2f) return;

	float a = Clamp01((m_EndTimer - 1.2f) * 0.8f);
	int e = m_Story.ending;

	char lines[8][200];
	int n = 0;

	const char* payer = (m_Story.payer >= 0) ? m_Sim.At(m_Story.payer).name : "누군가";
	int alive = 0;
	for (int i = 0; i < m_Sim.Count(); ++i)
		if (m_Sim.At(i).village == 0 && m_Sim.At(i).alive) ++alive;

	switch (e)
	{
	case END_SETTLED:
		sprintf_s(lines[n++], "당신의 항목에 '정산' 도장이 찍혔다.");
		sprintf_s(lines[n++], "값은 %s이(가) 치렀다. 당신은 그 사람을 고르지 않았다.", payer);
		sprintf_s(lines[n++], "그날 아침, %s은(는) 당신을 보고 처음 보는 사람에게 하듯 인사했다.", payer);
		break;

	case END_SUCCESSION:
		sprintf_s(lines[n++], "당신은 장부를 덮지 않았다.");
		sprintf_s(lines[n++], "다음 날부터 마을 사람들이 밤마다 숲 가장자리로 당신을 찾아왔다.");
		sprintf_s(lines[n++], "당신은 값을 매기지 않는다. 받기만 한다. 고르지도 않는다.");
		break;

	case END_COLLAPSE:
		sprintf_s(lines[n++], "마을에는 %d명이 남았다.", alive);
		sprintf_s(lines[n++], "추심할 사람이 없는 장부는 닫히지 않는다. 다만 더 적히지도 않는다.");
		break;

	case END_DEPARTURE:
		sprintf_s(lines[n++], "당신은 장부를 우물가에 두고 동쪽 길로 떠났다.");
		sprintf_s(lines[n++], "뒤에서 마을은 계속 셈을 했다.");
		sprintf_s(lines[n++], "장부에 당신 이름은 끝내 적히지 않았다. 적을 수 있는 사람이 없었으니까.");
		break;

	default:
		sprintf_s(lines[n++], "%d일이 지났다. 당신은 끝내 묻지 않았다.", m_Sim.Clock().day);
		sprintf_s(lines[n++], "마을은 오늘도 무언가가 빠진 채로 아침을 맞는다. 아무도 그게 뭔지 모른다.");
		break;
	}

	static const char* const ELDER_R[4] = { "-", "촌장을 고발함", "덮어 둠", "촌장에게 직접 물음" };
	static const char* const DEBT_R[5] = { "-", "대신 갚음", "길드에 넘김", "모른 척함", "대가를 치른 사람이 죽음" };

	int ce = m_Story.choice[CS_ELDER], cd = m_Story.choice[CS_DEBT];
	const Standing& st = m_Sim.Player();

	m_FB.DrawShadowed(-300.f, 170.f, "장부의 마지막 페이지", 0.70f * a, 0.62f * a, 0.52f * a, a);

	char title[64];
	sprintf_s(title, "「%s」", EndingName(e));
	m_FB.DrawShadowed(-300.f, 128.f, title, 1.30f, 1.10f, 0.90f, a);

	for (int i = 0; i < n; ++i) m_F.DrawShadowed(-300.f, 80.f - i * 28.f, lines[i], 1.05f, 1.02f, 0.95f, a);

	char rec[200];
	float y = -40.f;

	sprintf_s(rec, "제2장  %s        제3장  %s", ELDER_R[(ce >= 0 && ce < 4) ? ce : 0], DEBT_R[(cd >= 0 && cd < 5) ? cd : 0]);
	m_F.DrawShadowed(-300.f, y, rec, 0.62f, 0.62f, 0.58f, a);

	sprintf_s(rec, "카르마 %+.0f    악명 %.0f    죽은 주민 %d    %d일차", st.karma, st.infamy, m_Sim.DeadCountIn(0),
			  m_Sim.Clock().day);
	m_F.DrawShadowed(-300.f, y - 26.f, rec, 0.62f, 0.62f, 0.58f, a);

	m_F.DrawShadowed(-300.f, y - 74.f, "Esc 로 종료", 0.50f, 0.52f, 0.50f, a);
}
