#pragma once

// 챕터와 단서. 진행 규칙은 docs/CHAPTERS.md.
//
// 챕터의 순서와 제목은 고정이다. 다음 챕터로 넘어가는 조건은 "단서를 모았는가" 뿐이고,
// 누구에게서 어떻게 얻는지, 그 사이에 마을에서 무슨 일이 생기는지는 시뮬레이션이 정한다.

enum Chapter
{
	CH_PROLOGUE = 0,   // 서장 · 미납
	CH_FOREST,		   // 제1장 · 숲의 빚
	CH_ERASED,		   // 제2장 · 지워진 사람
	CH_RECKONING,	   // 제3장 · 환산
	CH_NAME,		   // 제4장 · 이름
	CH_EPILOGUE,	   // 종장 · 장부의 마지막 페이지
	CH_COUNT
};

enum Clue
{
	// 1장
	CL_HUNTER_TALE = 0,	  // 사냥꾼에게 유적 길을 들었다 (선택)
	CL_FOREST_ENTER,	  // 유적에 들어갔다
	CL_FOREST_PAGES,	  // 유적에서 장부 조각을 모았다
	CL_FOREST_EXIT,		  // 조각을 들고 돌아왔다

	// 2장 — 다섯 중 셋이면 된다
	CL_EMPTY_CHAIR,		  // 노파 — 식탁의 빈 의자
	CL_NAMELESS_SHIRT,	  // 빨래하는 여인 — 이름 실이 빠진 옷
	CL_BLANK_PAGE,		  // 서기 — 처음부터 비어 있던 장부 한 쪽
	CL_EMPTY_HOUSE,		  // 빈 집 — 키를 잰 눈금
	CL_EXTRA_TAB,		  // 여관 주인 — 한 사람 몫이 더 남은 술값
	CL_PLAGUE_TRUTH,	  // 사제 — 역병이 멎은 밤

	// 3장
	CL_RUMOR,			  // 누가 셈을 했는지 소문을 들었다
	CL_DEALER,			  // 거래자와 이야기했다
	CL_DEBT_RESOLVED,	  // 대가를 치른 사람의 일을 매듭지었다

	// 4장
	CL_SELF_NAME,		  // 자기 이름을 말하려 했다
	CL_DEEP_ENTER,		  // 깊은 유적에 들어갔다
	CL_LEDGER_ZERO,		  // 장부 0번을 찾았다

	CL_COUNT
};

// 선택의 결과. 0 은 아직 고르지 않음.
enum ChoiceSlot
{
	CS_ELDER = 0,	// 2장 — 1 고발 / 2 덮어 둠 / 3 직접 물음
	CS_DEBT,		// 3장 — 1 대납 / 2 길드에 넘김 / 3 모른 척 / 4 대상이 죽음
	CS_NAME,		// 4장 — 1 말하려 함 / 2 말하지 않음
	CS_FINAL,		// 종장 — 결말 번호 (Ending)
	CS_COUNT
};

// 대화가 끝날 때 열 선택지
enum ChoiceId
{
	CHOICE_NONE = -1,
	CHOICE_ELDER = 0,
	CHOICE_DEBT,
	CHOICE_NAME,
	CHOICE_FINAL,
	CHOICE_ARREST	// 순찰병 앞 — 따름 / 뒷돈 / 저항
};

// STORY.md 7절
enum Ending
{
	END_NONE = 0,
	END_SETTLED,	  // 정산 — 누군가 대신 치렀다
	END_SUCCESSION,	  // 계승 — 셈꾼의 자리로
	END_COLLAPSE,	  // 붕괴 — 마을이 끝났다
	END_DEPARTURE,	  // 이탈 — 떠났다
	END_IGNORANCE	  // 무지 — 끝까지 몰랐다
};

struct StoryState
{
	int chapter = CH_PROLOGUE;
	bool clue[CL_COUNT] = { false };
	int choice[CS_COUNT] = { 0 };

	// 3장의 거래 — 시작할 때 시뮬레이션이 정한다
	int dealer = -1;
	int debtTarget = -1;

	// 1·4장 유적
	int pagesAtEntry = 0;
	int pagesNeeded = 3;
	int depth = 1;

	// 정산 결말에서 값을 치른 사람
	int payer = -1;

	int ending = END_NONE;

	// 챕터 제목 카드
	float titleT = 0.f;
};

const char* ChapterName(int ch);	  // "제1장 · 숲의 빚"
const char* ClueText(int clue);		  // 장부(Tab)에 적히는 한 줄
const char* EndingName(int ending);
