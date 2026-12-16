#pragma once

#include <string>
#include <vector>

// 한 줄짜리 JSON 을 만드는 작은 작성기.
// 쉼표는 작성기가 알아서 넣는다. 문자열은 UTF-8 그대로 두고 따옴표·역슬래시·제어 문자만 이스케이프한다.
class JsonWriter
{
public:
	void Clear();

	void BeginObject();
	void EndObject();
	void BeginArray();
	void EndArray();

	// 객체 안에서 다음 값의 이름
	void Key(const char* k);

	void Str(const char* s);
	void Int(long long v);
	void Num(double v, int decimals = 2);
	void Bool(bool v);
	void Null();

	// 자주 쓰는 "이름: 값" 짝
	void KStr(const char* k, const char* s)
	{
		Key(k);
		Str(s);
	}

	void KInt(const char* k, long long v)
	{
		Key(k);
		Int(v);
	}

	void KNum(const char* k, double v, int decimals = 2)
	{
		Key(k);
		Num(v, decimals);
	}

	void KBool(const char* k, bool v)
	{
		Key(k);
		Bool(v);
	}

	const std::string& Text() const { return m_S; }

private:
	void Comma();

	std::string m_S;
	std::vector<bool> m_First;	 // 단계별 "아직 첫 원소인가"
	bool m_AfterKey = false;
};

// 게임 안에 들어 있는 아주 작은 HTTP 서버. 모니터 페이지와 JSON 메시지를 내보낸다.
//
//   GET /         Monitor/monitor.html (요청 때마다 디스크에서 읽는다 — 재빌드 없이 고칠 수 있다)
//   GET /hello    정적 정보 (월드 이름, 마을, 건물) JSON
//   GET /state    지금 상태 스냅숏 JSON
//   GET /events   Server-Sent Events. hello 한 번, 그 뒤 snapshot 을 주기적으로 민다
//
// 127.0.0.1 에만 묶는다. 포트가 차 있으면 다음 포트를 쓴다 (8787 ~ 8795).
// 월드 여러 개를 동시에 띄워도 모니터가 포트 범위를 훑어 전부 찾는다 — docs/MONITOR.md
//
// 스레드를 쓰지 않는다. 게임 루프가 Poll 을 부르면 그때 소켓을 non-blocking 으로 훑는다.
class Monitor
{
public:
	static const int PORT_FIRST = 8787;
	static const int PORT_LAST = 8795;

	// 메시지를 만드는 쪽. 게임이 채운다.
	typedef void (*BuildFn)(void* ctx, JsonWriter& w);

	bool Start(BuildFn hello, BuildFn snapshot, void* ctx);
	void Stop();

	// 매 프레임. 접속을 받고, 요청을 읽고, 주기가 되면 스냅숏을 민다.
	void Poll(float dt);

	bool Running() const { return m_Listen != 0; }

	int Port() const { return m_Port; }

	int StreamClients() const;

	// 스냅숏 주기 (초)
	float interval = 0.5f;

	// 마지막 스냅숏 크기 — 프로파일러에 싣는다
	int LastBytes() const { return m_LastBytes; }

	// 모니터를 게임과 별도의 브라우저 창으로 연다 (Edge 앱 모드, 없으면 기본 브라우저)
	void OpenInBrowser() const;

	// 월드 구성이 바뀌었을 때 (모드 전환 등) 구독자에게 hello 를 다시 보낸다
	void PushHello();

private:
	struct Client
	{
		unsigned long long sock;
		std::string in;
		std::string out;
		size_t outPos;
		bool stream;	   // /events 구독 중
		bool closeAfter;   // 다 보내면 닫는다
		float idle;
	};

	void Accept();
	void ReadRequests();
	void Handle(Client& c, const std::string& path);
	void Flush(Client& c);
	void Respond(Client& c, const char* status, const char* type, const std::string& body);
	void Broadcast(const char* event, const std::string& json);

	unsigned long long m_Listen = 0;
	int m_Port = 0;
	bool m_WsaUp = false;

	BuildFn m_Hello = 0;
	BuildFn m_Snapshot = 0;
	void* m_Ctx = 0;

	std::vector<Client> m_Clients;
	float m_Timer = 0.f;
	float m_Ping = 0.f;
	int m_LastBytes = 0;

	JsonWriter m_W;
};
