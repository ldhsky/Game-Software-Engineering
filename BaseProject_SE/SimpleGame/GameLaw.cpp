#include "stdafx.h"
#include "Game.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>

// 마을 규칙과 감옥 — 플레이어 쪽. 주민 쪽(도둑질·통금·체포·뒷돈)은 SimWorld 가 한다.
// 규칙은 docs/LAW.md.

static float Clamp01(float v)
{
	return v < 0.f ? 0.f : (v > 1.f ? 1.f : v);
}

// 게시판 — 광장 서쪽 가장자리
static const float BOARD_X = -4.f;
static const float BOARD_Y = -1.f;

int Game::SimMinutes() const
{
	const WorldClock& c = m_Sim.Clock();
	return c.day * 1440 + c.minute;
}

/* ---------- 체포 ---------- */

// 순찰병이 수배된 플레이어 앞에 섰다 — 또는 플레이어가 자수했다
void Game::OpenArrestDialog(int guard)
{
	const Agent& g = m_Sim.At(guard);
	int crime = m_Sim.PlayerCrime();
	if (crime < 0) return;

	int hours = (int)(m_Sim.PlayerSentence() / 60.f + 0.5f);
	if (hours < 1) hours = 1;

	char t[3][192];
	const char* L[3];
	int n = 0;

	sprintf_s(t[0], "거기 멈추시오. %s 혐의요.", LawOf(crime).name);
	sprintf_s(t[1], "형기는 %d시간. 마을 규칙이오. 순순히 따라오시오.", hours);
	L[n++] = t[0];
	L[n++] = t[1];

	// 욕심 많은 순찰병은 틈을 보인다
	if (g.trait[TR_GREED] > 60.f) L[n++] = "…물론 규칙이란 게 늘 같은 무게는 아니지만.";

	OpenStoryDialog(g.name, guard, L, n, CHOICE_ARREST);
}

bool Game::ArrestOption(int i, const char** text) const
{
	static char bribe[64];
	int price = m_Sim.BribePrice(m_Sim.PlayerCrime(), m_Sim.PlayerSentence());
	sprintf_s(bribe, "뒷돈을 찔러 준다  (동전 %d)", price);

	switch (i)
	{
	case 0:
		*text = "순순히 따라간다";
		return true;
	case 1:
		*text = bribe;
		return m_Stats.coins >= price;
	case 2:
		*text = "저항한다";
		return true;
	default:
		*text = 0;
		return false;
	}
}

void Game::ArrestChoose(int pick, int guard)
{
	m_State = GS_PLAY;
	m_StoryDialog = false;
	m_TalkingTo = -1;

	if (guard < 0) return;

	const Agent& g = m_Sim.At(guard);

	if (pick == 1)
	{
		m_Sim.ResolveArrest(guard, ARREST_COMPLY, 0);
		GoToJail();
		return;
	}

	if (pick == 2)
	{
		int price = m_Sim.BribePrice(m_Sim.PlayerCrime(), m_Sim.PlayerSentence());
		float chance = g.trait[TR_GREED] / 100.f * 0.9f - g.trait[TR_DISCIPLINE] / 100.f * 0.35f;
		if (chance < 0.05f) chance = 0.05f;

		if ((rand() % 1000) / 1000.f < chance)
		{
			m_Stats.coins -= price;
			m_Sim.ResolveArrest(guard, ARREST_BRIBED, price);
			m_Sim.StoryKarma(-4.f, 0.f);
			Toast("순찰병이 동전을 챙기고 못 본 척했다. 수배가 풀렸다.");
		}
		else
		{
			m_Sim.ResolveArrest(guard, ARREST_BRIBE_FAILED, 0);
			Toast("「뇌물까지?」 형기가 두 시간 늘었다.");
			GoToJail();
		}
		return;
	}

	m_Sim.ResolveArrest(guard, ARREST_RESIST, 0);
	Toast("저항했다. 순찰병들이 덤벼 온다.");
}

/* ---------- 감옥 ---------- */

void Game::GoToJail()
{
	float jx, jy;
	m_Sim.JailDoor(&jx, &jy);

	// 대화 중이었다면 정리 — 붙잡혀 있던 순찰병을 놓아준다
	if (m_TalkingTo >= 0) m_Sim.Hold(m_TalkingTo, false, m_PX, m_PY);

	m_TalkingTo = -1;
	m_StoryDialog = false;
	m_ChoiceId = CHOICE_NONE;

	m_Jailed = true;
	m_JailServe = false;
	m_Sim.ReleaseBound();
	m_JailT = m_Sim.PlayerSentence();
	if (m_JailT < 60.f) m_JailT = 60.f;
	m_JailClock = SimMinutes();

	m_Sim.SetPlayerJailed(true);

	m_PX = jx;
	m_PY = jy;
	m_VX = 0.f;
	m_VY = 0.f;
	m_CamWX = m_PX;
	m_CamWY = m_PY;
	m_State = GS_PLAY;

	for (int i = 0; i < BULLET_MAX; ++i) m_Bullets[i].alive = false;

	m_Sim.StoryLog("플레이어가 감옥에 갇혔다");
	Toast("감옥에 갇혔다.   1 형기를 채운다   2 간수에게 뒷돈   3 탈옥");
}

void Game::LeaveJail(int how)
{
	m_Jailed = false;
	m_Sim.SetPlayerJailed(false);

	if (m_JailServe) m_Sim.SetSpeed(1);
	m_JailServe = false;

	m_Sim.ClearPlayerCrime();

	if (how == JAIL_SERVED)
	{
		// 값을 치렀다 — 등가의 세계에서는 이것도 셈이다
		m_Sim.StoryKarma(3.f, -5.f);
		m_Sim.StoryFaction(FACTION_VILLAGE, 4.f);
		m_Sim.StoryLog("플레이어가 형기를 마쳤다");
		Toast("형기를 마쳤다. 값을 치렀다.");
	}
	else if (how == JAIL_BRIBED)
	{
		m_Sim.StoryKarma(-4.f, 0.f);
		m_Sim.StoryLog("누군가 간수에게 뒷돈을 주고 풀려났다");
		Toast("간수가 열쇠를 돌렸다. 아무도 보지 않았다. 아마도.");
	}
	else
	{
		m_Sim.AddPlayerCrime(CR_ESCAPE);
		Toast("탈옥했다. 다시 수배되었다.");
	}

	// 문 앞 한 걸음 바깥
	m_PY += 1.2f;
}

void Game::JailChoose(int pick)
{
	if (pick == 1)
	{
		m_JailServe = !m_JailServe;
		m_Sim.SetSpeed(m_JailServe ? 20 : 1);
		Toast(m_JailServe ? "벽에 기대어 시간을 보낸다. (×20)" : "눈을 뜨고 기다린다.");
		return;
	}

	int jailer = m_Sim.Jailer();
	bool onDuty = m_Sim.JailerOnDuty();

	if (pick == 2)
	{
		if (!onDuty)
		{
			Toast("간수가 자리에 없다.");
			return;
		}

		int price = m_Sim.BribePrice(m_Sim.PlayerCrime(), m_JailT);

		if (m_Stats.coins < price)
		{
			Toast("동전이 모자란다.");
			return;
		}

		const Agent& j = m_Sim.At(jailer);
		float chance = j.trait[TR_GREED] / 100.f * 0.9f - j.trait[TR_DISCIPLINE] / 100.f * 0.3f;
		if (chance < 0.05f) chance = 0.05f;

		if ((rand() % 1000) / 1000.f < chance)
		{
			m_Stats.coins -= price;
			m_Sim.PayAgent(jailer, price);
			LeaveJail(JAIL_BRIBED);
		}
		else
		{
			m_JailT += 120.f;
			m_Sim.StoryKarma(-1.f, 0.f);
			Toast("간수가 뒷돈을 거절했다. 형기가 두 시간 늘었다.");
		}
		return;
	}

	if (pick == 3)
	{
		float chance = onDuty ? 0.30f : 0.55f;

		if ((rand() % 1000) / 1000.f < chance)
		{
			LeaveJail(JAIL_ESCAPED);
		}
		else
		{
			m_JailT += 240.f;
			Toast("탈옥에 실패했다. 형기가 네 시간 늘었다.");
		}
	}
}

/* ---------- 매 프레임 ---------- */

void Game::LawUpdate()
{
	if (m_Mode != MODE_TUTORIAL) return;

	// 누군가 순찰병에게 알렸다 (또는 순찰병이 직접 봤다) — 그 마을에 수배됐다
	int wv;
	if (m_Sim.TakeWantedNotice(&wv))
	{
		char buf[160];
		sprintf_s(buf, "%s에 수배되었다 — 순찰병이 잡으러 온다.", World_Village(wv).name);
		Toast(buf);
	}

	if (m_Jailed)
	{
		int now = SimMinutes();
		m_JailT -= (float)(now - m_JailClock);
		m_JailClock = now;

		if (m_JailT <= 0.f) LeaveJail(JAIL_SERVED);
		return;
	}

	int guard = -1;
	if (m_State == GS_PLAY && m_Sim.TakeArrestRequest(&guard)) OpenArrestDialog(guard);
}

// 수배 중에 순찰병에게 말을 걸면 자수
bool Game::LawTalk(int agent)
{
	if (m_Sim.PlayerCrime() < 0) return false;

	const Agent& a = m_Sim.At(agent);
	if (a.role != ROLE_GUARD) return false;

	OpenArrestDialog(agent);
	return true;
}

bool Game::LawInteractPlace()
{
	if (m_Mode != MODE_TUTORIAL) return false;

	float dx = m_PX - BOARD_X, dy = m_PY - BOARD_Y;
	if (dx * dx + dy * dy > 1.6f * 1.6f) return false;

	char t[8][192];
	const char* L[9];
	int n = 0;

	L[n++] = "「마을 규칙」  — 촌장 직인";

	for (int c = 0; c < CR_COUNT && n < 7; ++c)
	{
		const LawDef& law = LawOf(c);
		sprintf_s(t[c], "%s — 감옥 %d시간, 벌금 %d", law.rule, law.sentence / 60, law.fine);
		L[n++] = t[c];
	}

	L[n++] = "간수에게 뒷돈을 주는 자는 같은 벌을 받는다.";
	L[n++] = "(맨 아래에 누군가 작게 적어 놓았다: '얼마?')";

	OpenStoryDialog("게시판", -1, L, n, CHOICE_NONE);
	return true;
}

/* ---------- 그리기 ---------- */

void Game::DrawLawMarkers()
{
	if (m_Mode != MODE_TUTORIAL) return;

	float sx, sy;
	ToScreen(BOARD_X, BOARD_Y, &sx, &sy);

	float fog = 1.f - FogT(BOARD_X, BOARD_Y);
	float lr, lg, lb;
	LightAt(sx, sy + 20.f, &lr, &lg, &lb);

	// 기둥 둘과 판자, 붙은 종이
	m_R->SoftShadow(sx + 4.f, sy - 1.f, 14.f, 4.f, fog);
	m_R->Rect(sx - 10.f, sy + 14.f, 3.f, 28.f, 0.18f * fog + lr, 0.12f * fog + lg, 0.08f * fog + lb);
	m_R->Rect(sx + 10.f, sy + 14.f, 3.f, 28.f, 0.18f * fog + lr, 0.12f * fog + lg, 0.08f * fog + lb);
	m_R->Rect(sx, sy + 30.f, 30.f, 18.f, 0.30f * fog + lr, 0.21f * fog + lg, 0.13f * fog + lb);
	m_R->Rect(sx - 5.f, sy + 31.f, 9.f, 12.f, 0.62f * fog + lr, 0.58f * fog + lg, 0.50f * fog + lb);
	m_R->Rect(sx + 6.f, sy + 29.f, 8.f, 9.f, 0.55f * fog + lr, 0.52f * fog + lg, 0.46f * fog + lb);

	float d = sqrtf((m_PX - BOARD_X) * (m_PX - BOARD_X) + (m_PY - BOARD_Y) * (m_PY - BOARD_Y));

	if (d < 6.f)
	{
		const char* label = "마을 규칙  [E]";
		float w = m_F.Measure(label);
		m_F.DrawShadowed(sx - w * 0.5f, sy + 58.f, label, 0.9f, 0.86f, 0.74f, Clamp01((6.f - d) / 2.f));
	}

	// 감옥 문패
	float jx, jy;
	m_Sim.JailDoor(&jx, &jy);
	float e = sqrtf((m_PX - jx) * (m_PX - jx) + (m_PY - jy) * (m_PY - jy));

	if (e < 8.f)
	{
		ToScreen(jx, jy, &sx, &sy);

		char buf[64];
		sprintf_s(buf, "감옥  (수감 %d)", m_Sim.CountPrisoners(m_Sim.PlayerVillage()) + (m_Jailed ? 1 : 0));
		float w = m_F.Measure(buf);
		m_F.DrawShadowed(sx - w * 0.5f, sy + 70.f, buf, 0.80f, 0.70f, 0.66f, Clamp01((8.f - e) / 2.f));
	}
}

void Game::DrawLawHud()
{
	if (m_Mode != MODE_TUTORIAL) return;

	float hw = m_W * 0.5f, hh = m_H * 0.5f;
	char buf[192];

	if (m_Jailed)
	{
		float bw = 520.f, bh = 150.f, cy = -hh + 250.f;
		m_R->Rect(0.f, cy, bw, bh, 0.022f, 0.026f, 0.030f, 0.92f);
		m_R->Rect(0.f, cy + bh * 0.5f, bw, 2.f, 0.50f, 0.17f, 0.12f, 1.f);

		int left = (int)m_JailT;
		if (left < 0) left = 0;

		sprintf_s(buf, "감옥 — 남은 형기 %d시간 %02d분", left / 60, left % 60);
		m_FB.DrawShadowed(-bw * 0.5f + 20.f, cy + bh * 0.5f - 12.f, buf, 0.95f, 0.70f, 0.55f);

		int jailer = m_Sim.Jailer();
		const char* jn = (jailer >= 0) ? m_Sim.At(jailer).name : "없음";
		sprintf_s(buf, "간수: %s · %s", jn, m_Sim.JailerOnDuty() ? "근무 중" : "자리 비움");
		m_F.DrawShadowed(-bw * 0.5f + 20.f, cy + 22.f, buf, 0.62f, 0.62f, 0.58f);

		int price = m_Sim.BribePrice(m_Sim.PlayerCrime(), m_JailT);
		sprintf_s(buf, "1  형기를 채운다 %s", m_JailServe ? "(×20 진행 중)" : "");
		m_F.DrawShadowed(-bw * 0.5f + 20.f, cy - 4.f, buf, 0.90f, 0.88f, 0.80f);
		sprintf_s(buf, "2  간수에게 뒷돈  (동전 %d / 가진 것 %d)", price, m_Stats.coins);
		m_F.DrawShadowed(-bw * 0.5f + 20.f, cy - 30.f, buf, 0.90f, 0.88f, 0.80f);
		m_F.DrawShadowed(-bw * 0.5f + 20.f, cy - 56.f, "3  탈옥한다", 0.90f, 0.88f, 0.80f);
		return;
	}

	int crime = m_Sim.PlayerCrime();

	if (crime >= 0)
	{
		int hours = (int)(m_Sim.PlayerSentence() / 60.f + 0.5f);
		sprintf_s(buf, "수배 중 — %s · 형기 %d시간 · 순찰병에게 말을 걸면 자수", LawOf(crime).name, hours);
		m_F.DrawShadowed(-hw + 22.f, hh - 140.f, buf, 1.3f, 0.42f, 0.36f);
	}

	// 내게 걸린 현상금과 사냥꾼
	int bounty = m_Sim.PlayerBounty();
	if (bounty > 0)
	{
		sprintf_s(buf, "현상금 %d%s", bounty, m_Hunter.on ? " — 현상금 사냥꾼이 쫓고 있다!" : "");
		m_F.DrawShadowed(-hw + 22.f, hh - 164.f, buf, 1.3f, 0.62f, 0.36f);
	}
}
