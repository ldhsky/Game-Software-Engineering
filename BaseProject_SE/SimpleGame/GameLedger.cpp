#include "stdafx.h"
#include "Game.h"
#include "Iso.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// 등가의 장부 — 밤(22시~4시)에만 시작 마을 광장 구석에 장부상인이 앉는다.
// 그날 밤 세 가지 거래를 내민다. 무엇을 얻든 같은 값이 세상 어딘가에서 빠진다 — 대가는 고를 수 없다.
// 맺은 거래는 상인의 장부에 남는다 (창 아래쪽).

enum DealKind
{
	DEAL_HARVEST = 0,	// 내 밭이 모두 익는다 ↔ 다른 마을 밭이 모두 시든다
	DEAL_VIGOR,			// 최대 체력 +10 ↔ 주민 하나가 기억을 잃는다 (결손)
	DEAL_ABSOLVE,		// 모든 죄가 지워진다 ↔ 죄 없는 주민이 누명을 쓴다
	DEAL_GOLD,			// 동전 +80 ↔ 마을 사람들의 돈 80이 사라진다
	DEAL_LUCK,			// 하루 동안 귀한 물고기가 네 배 ↔ 이틀 동안 주민 어부가 허탕
	DEAL_FORGET,		// 악명이 지워진다 ↔ 쌓은 정도 모두 사라진다
	DEAL_COUNT
};

struct DealDef
{
	const char* gain;
	const char* cost;
};

static const DealDef DEALS[DEAL_COUNT] = {
	{ "풍작 — 내 밭의 작물이 오늘 밤 모두 여문다", "어느 마을의 밭이 하룻밤 사이에 모두 시든다" },
	{ "활력 — 최대 체력 +10, 영원히", "누군가 제 손에 익은 일을 잊는다" },
	{ "면죄 — 모든 마을에서 내 죄가 지워진다", "죄 없는 누군가가 도둑으로 몰린다" },
	{ "황금 — 동전 80", "마을 사람들의 돈주머니에서 80이 사라진다" },
	{ "물고기 운 — 하루 동안 귀한 물고기가 네 배로 문다", "이틀 동안 주민 어부들은 허탕을 친다" },
	{ "망각 — 모든 마을이 내 악명을 잊는다", "나를 알던 사람들도 나를 잊는다 — 쌓은 정이 모두 사라진다" },
};

static float Dist(float ax, float ay, float bx, float by)
{
	return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

static unsigned int Hash(unsigned int a, unsigned int b)
{
	unsigned int h = a * 2654435761u ^ b * 40503u;
	h ^= h >> 15;
	h *= 0x2c1b3c6du;
	h ^= h >> 12;
	return h;
}

/* ---------- 준비 ---------- */

void Game::LedgerInit()
{
	m_StallLedger = m_R ? m_R->FindModel("ledger_stall") : -1;
	if (m_StallLedger < 0 && m_R) m_StallLedger = m_R->FindModel("lectern_ledger");
	m_BookModel = m_R ? m_R->FindModel("ledger_book_floating") : -1;

	bool skin = (m_R && m_HumanSet >= 0);
	m_MClipWrite = skin ? m_R->FindClip(m_HumanSet, "ledger_write") : -1;
	m_MClipOffer = skin ? m_R->FindClip(m_HumanSet, "ledger_offer") : -1;

	// 장부상인 — 바닥까지 끌리는 망토에 깊은 두건
	Agent fake{};
	fake.role = ROLE_CRONE;
	fake.age = AGE_ADULT;

	CharStyle st = MakeStyle(0.10f, 0.09f, 0.12f, 0, 3, false, 1313u);
	BuildHumanLook(&fake, st, 1313u, &m_MerchantLook);
	NpcHoldPart(m_MerchantLook, -1);

	// 왼손의 장부 — ledger_write 는 이 장부에 적는 동작이다 (서서 낮은 좌판에 쓰면 어색하다)
	static const char* const PARTS[4] = { "hat_ledger_hood", "back_ledger_cloak", "face_ledger_mask", "ledger_book_hand" };
	for (int i = 0; i < 4; ++i)
	{
		int p = skin ? m_R->FindSkinPart(m_HumanSet, PARTS[i]) : -1;
		if (p >= 0 && m_MerchantLook.n < 16) m_MerchantLook.parts[m_MerchantLook.n++] = p;
	}

	m_MerchantAnim = AnimState();
	m_DealOpen = false;
	m_DealSel = 0;
	m_DealNight = -1;
	m_DealDone = 0;
	m_DealLogN = 0;
	m_LuckUntil = -1;
	m_MerchantToast = -1;
}

/* ---------- 언제·어디 ---------- */

// 오늘 밤 번호 — 22시부터 다음 날 4시까지가 한 밤. 낮이면 -1
int Game::LedgerNight() const
{
	if (m_Mode != MODE_TUTORIAL) return -1;

	int h = m_Sim.Clock().Hour();
	if (h >= 22) return m_Sim.Clock().day;
	if (h < 4) return m_Sim.Clock().day - 1;
	return -1;
}

// 시작 마을 광장 왼쪽 아래 구석
bool Game::MerchantPos(float* x, float* y) const
{
	Place p;
	if (!World_VillagePlace(0, PL_PLAZA, &p)) return false;

	*x = floorf(p.x - p.radius - 1.5f);
	*y = floorf(p.y + 1.f);
	return true;
}

bool Game::MerchantNear(float range) const
{
	float x, y;
	return LedgerNight() >= 0 && MerchantPos(&x, &y) && Dist(x, y, m_PX, m_PY) < range;
}

// 그날 밤 내미는 세 가지 — 밤 번호로 정해진다
int Game::DealOffer(int slot) const
{
	int night = LedgerNight();
	unsigned int h = Hash((unsigned int)night, 99u);
	int first = (int)(h % DEAL_COUNT);
	int step = 1 + (int)((h >> 8) % (DEAL_COUNT - 1));

	// 서로 다른 셋 — 6 과 서로소가 아닌 걸음이면 겹칠 수 있으니 하나씩 밀어 본다
	int picks[3], n = 0;
	for (int k = 0; n < 3 && k < 12; ++k)
	{
		int d = (first + k * step) % DEAL_COUNT;
		bool dup = false;
		for (int j = 0; j < n; ++j)
			if (picks[j] == d) dup = true;
		if (!dup) picks[n++] = d;
	}
	for (int d = 0; n < 3; ++d)
	{
		bool dup = false;
		for (int j = 0; j < n; ++j)
			if (picks[j] == d) dup = true;
		if (!dup) picks[n++] = d;
	}

	return picks[slot < 0 ? 0 : (slot > 2 ? 2 : slot)];
}

void Game::LedgerUpdate()
{
	int night = LedgerNight();

	if (night != m_DealNight)
	{
		m_DealNight = night;
		m_DealDone = 0;
		if (night < 0) m_DealOpen = false;
	}

	// 밤이 오면 한 번 — 시작 마을 근처에 있을 때만
	if (night >= 0 && m_MerchantToast != night && World_NearestVillage(m_PX, m_PY) == 0)
	{
		m_MerchantToast = night;
		Toast("시작 마을 광장 구석에 누군가 커다란 장부를 펼쳤다…");
	}

	if (m_DealOpen && !MerchantNear(2.8f)) m_DealOpen = false;
}

/* ---------- 거래 ---------- */

void Game::DealKey(unsigned char key)
{
	if (key == 'q' || key == 9)
	{
		m_DealOpen = false;
		return;
	}

	if (key == 'w' && m_DealSel > 0) --m_DealSel;
	if (key == 's' && m_DealSel < 2) ++m_DealSel;
	if (key != 'e') return;

	if (m_DealDone & (1 << m_DealSel))
	{
		Toast("“그 셈은 이미 끝났소.”");
		return;
	}

	int d = DealOffer(m_DealSel);
	char buf[200];
	char cost[128] = { 0 };

	switch (d)
	{
	case DEAL_HARVEST:
	{
		int mine = m_Sim.RipenPlayerPlots();
		if (mine == 0)
		{
			Toast("“심은 것이 없는 밭은 여물 것도 없소.”");
			return;
		}

		// 대가 — 시작 마을이 아닌 아무 마을, 밭이 있는 곳
		int v = -1;
		for (int k = 0; k < VILLAGE_MAX && v < 0; ++k)
		{
			int c = 1 + (int)(Hash((unsigned int)m_DealNight, (unsigned int)k) % (VILLAGE_MAX - 1));
			if (m_Sim.HasField(c)) v = c;
		}
		if (v < 0) v = 0;
		int lost = m_Sim.BlightVillage(v);

		sprintf_s(buf, "내 밭 %d칸이 여물었다.", mine);
		sprintf_s(cost, "%s의 밭 %d칸이 시들었다", World_Village(v).name, lost);
		break;
	}

	case DEAL_VIGOR:
	{
		int cand[SimWorld::MAX_AGENTS], n = 0;
		for (int i = 0; i < m_Sim.Count(); ++i)
		{
			const Agent& a = m_Sim.At(i);
			if (a.alive && !a.deficit && a.authored < 0) cand[n++] = i;
		}

		m_Stats.maxHp += 10;
		m_Stats.hp += 10;
		sprintf_s(buf, "최대 체력이 %d가 되었다.", m_Stats.maxHp);

		if (n > 0)
		{
			int who = cand[Hash((unsigned int)m_DealNight, 7u) % n];
			m_Sim.SetDeficit(who, true);
			sprintf_s(cost, "%s(%s) — 손에 익은 일을 잊었다", m_Sim.At(who).name, RoleOf(m_Sim.At(who).role).title);
		}
		else
			sprintf_s(cost, "잊을 사람이 없었다");
		break;
	}

	case DEAL_ABSOLVE:
	{
		bool any = false;
		for (int v = 0; v < VILLAGE_MAX; ++v)
			if (m_Sim.PlayerCrimeIn(v) >= 0) any = true;

		if (!any)
		{
			Toast("“지울 죄가 없는 사람에게 면죄는 팔지 않소.”");
			return;
		}

		m_Sim.LedgerAbsolve();
		int who = m_Sim.FrameInnocent(-1);
		sprintf_s(buf, "모든 마을에서 내 죄가 지워졌다.");
		if (who >= 0)
			sprintf_s(cost, "%s — 도둑으로 몰렸다", m_Sim.At(who).name);
		else
			sprintf_s(cost, "누군가의 이름이 장부에 적혔다");
		break;
	}

	case DEAL_GOLD:
	{
		int taken = m_Sim.DrainWealth(80);
		m_Stats.coins += 80;
		AddText(m_PX, m_PY, "+80", 1.6f, 1.4f, 0.5f);
		sprintf_s(buf, "동전 80을 받았다.");
		sprintf_s(cost, "마을 사람들의 돈 %d이 사라졌다", taken);
		break;
	}

	case DEAL_LUCK:
		m_LuckUntil = SimMinutes() + 1440;
		m_Sim.SetFishDrought(2880);
		sprintf_s(buf, "하루 동안 귀한 물고기가 네 배로 문다.");
		sprintf_s(cost, "이틀 동안 어부들의 낚싯대가 잠잠하다");
		break;

	case DEAL_FORGET:
		m_Sim.LedgerForget();
		sprintf_s(buf, "모든 마을이 내 악명을 잊었다.");
		sprintf_s(cost, "나를 알던 사람들도 나를 잊었다");
		break;

	default:
		return;
	}

	m_DealDone |= 1 << m_DealSel;
	FarmAnim(PC_SEAL, 0, 1.0f);
	m_MerchantAnim.attack = 0.8f;

	// 장부에 남긴다 — 가장 오래된 줄부터 밀어낸다
	if (m_DealLogN == 8)
	{
		for (int i = 1; i < 8; ++i) strcpy_s(m_DealLog[i - 1], m_DealLog[i]);
		--m_DealLogN;
	}
	sprintf_s(m_DealLog[m_DealLogN++], "%d일 밤 — %s  ↔  %s", m_DealNight, DEALS[d].gain, cost);

	char t[256];
	sprintf_s(t, "%s  …그 대가로 %s.", buf, cost);
	Toast(t);
	TintFlash(0.75f, 0.55f, 1.15f);
	m_Sim.StoryLog("장부상인과 셈을 맺었다");
}

/* ---------- 그리기 ---------- */

void Game::DrawMerchant()
{
	if (LedgerNight() < 0) return;

	float x, y;
	if (!MerchantPos(&x, &y)) return;

	float sx, sy;
	ToScreen(x, y, &sx, &sy);
	if (sx < -m_CullX || sx > m_CullX || sy < -m_CullY || sy > m_CullY) return;

	float mul, addR, addG, addB;
	MeshTint(x, y, sx, sy, &mul, &addR, &addG, &addB);

	// 좌판은 상인 앞(화면 아래쪽)에
	m_R->DrawModel(m_StallLedger, x + 0.5f, y + 0.5f, 0.f, 0.f, 1.f, mul, addR, addG, addB);

	// 공중에 뜬 장부 — 모델 원점이 바닥이고 책은 1.3m 높이. 천천히 오르내리며 돈다
	float bob = 0.05f * sinf(m_Time * 1.3f);
	if (m_BookModel >= 0)
		m_R->DrawModel(m_BookModel, x + 0.6f, y + 0.4f, bob, m_Time * 0.4f, 1.f, mul, addR + 0.1f, addG + 0.05f, addB + 0.2f);

	float d0 = m_R->Depth();
	m_R->SetBillboardAt(x, y);
	m_R->SoftShadow(sx + 5.f, sy - 1.f, 9.f, 4.4f, 1.f - FogT(x, y));

	// 거래를 권할 때는 손을 내밀고, 평소에는 장부에 적는다
	m_MerchantAnim.force = (m_DealOpen && m_MClipOffer >= 0) ? m_MClipOffer : m_MClipWrite;
	float fx = m_PX - x, fy = m_PY - y;
	if (fx * fx + fy * fy > 36.f)
	{
		fx = 0.7f;
		fy = 0.7f;
	}
	DrawHuman3D(m_MerchantLook, m_MerchantAnim, x, y, fx, fy);

	// 장부 둘레의 희미한 빛
	m_R->SetBillboardAt(x, y);
	float g = 0.5f + 0.5f * sinf(m_Time * 2.1f);
	m_R->Ellipse(sx + 8.f, sy + 30.f, 26.f, 14.f, 16, 0.6f, 0.4f, 1.2f, 0.10f + 0.06f * g);

	if (Dist(x, y, m_PX, m_PY) < 7.f)
	{
		const char* s = "[E] 장부상인";
		m_F.DrawShadowed(sx - m_F.Measure(s) * 0.5f, sy + 72.f, s, 0.9f, 0.75f, 1.3f, 0.95f);
	}

	m_R->SetDepth(d0);
}

void Game::DrawDealPanel()
{
	char buf[256];
	float x0 = -330.f, top = 220.f;

	m_R->Rect(0.f, 0.f, 720.f, 500.f, 0.020f, 0.016f, 0.030f, 0.97f);
	m_R->Rect(0.f, top - 26.f, 720.f, 2.f, 0.55f, 0.40f, 0.95f, 1.f);

	m_FB.DrawShadowed(x0, top, "장부상인", 0.95f, 0.80f, 1.3f);
	m_F.DrawShadowed(-80.f, top + 4.f, "“무엇이든 드리지요. 같은 값을 어딘가에서 받을 뿐.”", 0.7f, 0.62f, 0.9f);

	float y = top - 60.f;
	for (int s = 0; s < 3; ++s, y -= 62.f)
	{
		int d = DealOffer(s);
		bool on = (m_DealSel == s), done = (m_DealDone & (1 << s)) != 0;
		if (on) m_R->Rect(0.f, y - 18.f, 680.f, 52.f, 0.16f, 0.10f, 0.26f, 0.9f);

		float c = done ? 0.4f : (on ? 1.2f : 0.9f);
		sprintf_s(buf, "  %s%s", DEALS[d].gain, done ? "   (맺음)" : "");
		m_F.DrawShadowed(x0, y, buf, c, c * 0.95f, c * 0.8f);
		sprintf_s(buf, "      대가 — %s", DEALS[d].cost);
		m_F.DrawShadowed(x0, y - 22.f, buf, c * 0.9f, c * 0.6f, c * 0.75f);
	}

	y -= 6.f;
	m_F.DrawShadowed(x0, y, "장부에 남은 셈", 0.6f, 0.58f, 0.72f);
	y -= 24.f;

	if (m_DealLogN == 0) m_F.DrawShadowed(x0, y, "  아직 맺은 셈이 없다.", 0.42f, 0.42f, 0.48f);
	for (int i = m_DealLogN - 1; i >= 0 && y > -200.f; --i, y -= 22.f)
		m_F.DrawShadowed(x0, y, m_DealLog[i], 0.68f, 0.64f, 0.78f);

	m_F.DrawShadowed(x0, -224.f, "W/S 고르기    E 셈을 맺는다 (되돌릴 수 없다)    Q 닫기", 0.56f, 0.54f, 0.66f);
}

// 물고기 운 — 귀한 것(무게 2 이하)이 네 배 (GameFish.cpp FishRoll)
float Game::FishLuckK(float weight) const
{
	if (m_LuckUntil < 0 || SimMinutes() >= m_LuckUntil || weight > 2.f) return 1.f;

	return 4.f;
}
