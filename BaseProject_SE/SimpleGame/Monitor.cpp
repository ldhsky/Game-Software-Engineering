#include "stdafx.h"
#include "Monitor.h"

// windows.h 보다 먼저 와야 한다 — 순서가 바뀌면 winsock 1 과 2 가 겹쳐 재정의 에러가 난다
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "Shell32.lib")

/* ---------- JSON ---------- */

void JsonWriter::Clear()
{
	m_S.clear();
	m_First.clear();
	m_AfterKey = false;
}

void JsonWriter::Comma()
{
	// 이름 바로 뒤의 값에는 쉼표가 붙지 않는다
	if (m_AfterKey)
	{
		m_AfterKey = false;
		return;
	}

	if (m_First.empty()) return;

	if (!m_First.back()) m_S += ',';

	m_First.back() = false;
}

void JsonWriter::BeginObject()
{
	Comma();
	m_S += '{';
	m_First.push_back(true);
}

void JsonWriter::EndObject()
{
	m_S += '}';
	m_First.pop_back();
}

void JsonWriter::BeginArray()
{
	Comma();
	m_S += '[';
	m_First.push_back(true);
}

void JsonWriter::EndArray()
{
	m_S += ']';
	m_First.pop_back();
}

void JsonWriter::Key(const char* k)
{
	Comma();
	m_S += '"';
	m_S += k;
	m_S += "\":";
	m_AfterKey = true;
}

void JsonWriter::Str(const char* s)
{
	Comma();
	m_S += '"';

	for (const unsigned char* p = (const unsigned char*)(s ? s : ""); *p; ++p)
	{
		unsigned char c = *p;

		if (c == '"' || c == '\\')
		{
			m_S += '\\';
			m_S += (char)c;
		}
		else if (c == '\n')
			m_S += "\\n";
		else if (c < 0x20)
		{
			char buf[8];
			sprintf_s(buf, "\\u%04x", c);
			m_S += buf;
		}
		else
			m_S += (char)c;
	}

	m_S += '"';
}

void JsonWriter::Int(long long v)
{
	Comma();
	char buf[32];
	sprintf_s(buf, "%lld", v);
	m_S += buf;
}

void JsonWriter::Num(double v, int decimals)
{
	Comma();

	// JSON 에는 NaN·무한대가 없다
	if (!std::isfinite(v)) v = 0.0;

	char buf[48];
	sprintf_s(buf, "%.*f", decimals, v);
	m_S += buf;
}

void JsonWriter::Bool(bool v)
{
	Comma();
	m_S += v ? "true" : "false";
}

void JsonWriter::Null()
{
	Comma();
	m_S += "null";
}

/* ---------- 서버 ---------- */

static SOCKET S(unsigned long long v)
{
	return (SOCKET)v;
}

bool Monitor::Start(BuildFn hello, BuildFn snapshot, void* ctx)
{
	m_Hello = hello;
	m_Snapshot = snapshot;
	m_Ctx = ctx;

	WSADATA wsa;
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
	{
		printf("모니터: WSAStartup 실패\n");
		return false;
	}

	m_WsaUp = true;

	for (int port = PORT_FIRST; port <= PORT_LAST; ++port)
	{
		SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (s == INVALID_SOCKET) break;

		// 같은 포트를 두 프로세스가 나눠 갖지 않도록 독점으로 묶는다
		BOOL excl = TRUE;
		setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&excl, sizeof(excl));

		sockaddr_in addr = {};
		addr.sin_family = AF_INET;
		addr.sin_port = htons((u_short)port);
		inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

		if (bind(s, (sockaddr*)&addr, sizeof(addr)) != 0 || listen(s, 8) != 0)
		{
			closesocket(s);
			continue;
		}

		u_long nb = 1;
		ioctlsocket(s, FIONBIO, &nb);

		m_Listen = (unsigned long long)s;
		m_Port = port;
		printf("모니터: http://127.0.0.1:%d/   (M 키로 브라우저에서 연다)\n", port);
		return true;
	}

	printf("모니터: %d~%d 포트가 모두 차 있어 시작하지 못했다\n", PORT_FIRST, PORT_LAST);
	return false;
}

void Monitor::Stop()
{
	for (size_t i = 0; i < m_Clients.size(); ++i) closesocket(S(m_Clients[i].sock));

	m_Clients.clear();

	if (m_Listen) closesocket(S(m_Listen));

	m_Listen = 0;

	if (m_WsaUp) WSACleanup();

	m_WsaUp = false;
}

int Monitor::StreamClients() const
{
	int n = 0;
	for (size_t i = 0; i < m_Clients.size(); ++i)
		if (m_Clients[i].stream) ++n;

	return n;
}

void Monitor::OpenInBrowser() const
{
	if (!m_Port) return;

	char url[64];
	sprintf_s(url, "http://127.0.0.1:%d/", m_Port);

	// Edge 앱 모드 — 탭·주소창 없는 별도 창으로 뜬다. Edge 는 윈도우 10/11 에 기본으로 있다.
	char args[160];
	sprintf_s(args, "--app=%s --new-window --window-size=1280,900", url);

	// ShellExecute 는 실패하면 32 이하를 돌려준다. 그때는 기본 브라우저의 새 탭으로 연다.
	INT_PTR r = (INT_PTR)ShellExecuteA(0, "open", "msedge", args, 0, SW_SHOWNORMAL);
	if (r <= 32) ShellExecuteA(0, "open", url, 0, 0, SW_SHOWNORMAL);
}

void Monitor::Accept()
{
	// 한 프레임에 몰려와도 조금씩만 받는다
	for (int k = 0; k < 8; ++k)
	{
		SOCKET c = accept(S(m_Listen), 0, 0);
		if (c == INVALID_SOCKET) return;

		u_long nb = 1;
		ioctlsocket(c, FIONBIO, &nb);

		// 작은 SSE 조각이 묶여 늦게 가지 않도록
		BOOL nd = TRUE;
		setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (const char*)&nd, sizeof(nd));

		Client cl;
		cl.sock = (unsigned long long)c;
		cl.outPos = 0;
		cl.stream = false;
		cl.closeAfter = false;
		cl.idle = 0.f;
		m_Clients.push_back(cl);
	}
}

void Monitor::Respond(Client& c, const char* status, const char* type, const std::string& body)
{
	char head[512];
	sprintf_s(head,
			  "HTTP/1.1 %s\r\n"
			  "Content-Type: %s\r\n"
			  "Content-Length: %d\r\n"
			  "Cache-Control: no-store\r\n"
			  "Access-Control-Allow-Origin: *\r\n"
			  "Connection: close\r\n\r\n",
			  status, type, (int)body.size());

	c.out += head;
	c.out += body;
	c.closeAfter = true;
}

void Monitor::Handle(Client& c, const std::string& path)
{
	if (path == "/" || path == "/monitor.html")
	{
		std::ifstream f("Monitor/monitor.html", std::ios::binary);

		if (!f)
		{
			Respond(c, "404 Not Found", "text/plain; charset=utf-8",
					"Monitor/monitor.html 이 없다. 작업 디렉터리가 SimpleGame 인지 확인할 것.");
			return;
		}

		std::stringstream ss;
		ss << f.rdbuf();
		Respond(c, "200 OK", "text/html; charset=utf-8", ss.str());
		return;
	}

	if (path == "/hello" || path == "/state")
	{
		m_W.Clear();

		if (path == "/hello")
			m_Hello(m_Ctx, m_W);
		else
			m_Snapshot(m_Ctx, m_W);

		Respond(c, "200 OK", "application/json; charset=utf-8", m_W.Text());
		return;
	}

	if (path == "/events")
	{
		c.out +=
			"HTTP/1.1 200 OK\r\n"
			"Content-Type: text/event-stream; charset=utf-8\r\n"
			"Cache-Control: no-store\r\n"
			"Access-Control-Allow-Origin: *\r\n"
			"Connection: keep-alive\r\n\r\n"
			"retry: 1500\n\n";

		c.stream = true;

		// 접속하자마자 정적 정보와 첫 스냅숏을 준다 — 다음 주기까지 빈 화면을 보지 않도록
		m_W.Clear();
		m_Hello(m_Ctx, m_W);
		c.out += "event: hello\ndata: ";
		c.out += m_W.Text();
		c.out += "\n\n";

		m_W.Clear();
		m_Snapshot(m_Ctx, m_W);
		c.out += "event: snapshot\ndata: ";
		c.out += m_W.Text();
		c.out += "\n\n";
		return;
	}

	Respond(c, "404 Not Found", "text/plain; charset=utf-8", "not found");
}

void Monitor::ReadRequests()
{
	char buf[2048];

	for (size_t i = 0; i < m_Clients.size(); ++i)
	{
		Client& c = m_Clients[i];
		if (c.stream || c.closeAfter) continue;

		int n = recv(S(c.sock), buf, sizeof(buf), 0);

		if (n == 0)
		{
			c.closeAfter = true;
			c.out.clear();
			continue;
		}

		if (n < 0) continue;	// WSAEWOULDBLOCK — 아직 안 왔다

		c.in.append(buf, n);
		c.idle = 0.f;

		size_t end = c.in.find("\r\n\r\n");
		if (end == std::string::npos)
		{
			if (c.in.size() > 8192) c.closeAfter = true;	// 너무 긴 요청은 버린다
			continue;
		}

		// "GET /path?query HTTP/1.1"
		size_t a = c.in.find(' ');
		size_t b = (a == std::string::npos) ? a : c.in.find(' ', a + 1);
		std::string path = (b == std::string::npos) ? "/" : c.in.substr(a + 1, b - a - 1);

		size_t q = path.find('?');
		if (q != std::string::npos) path = path.substr(0, q);

		Handle(c, path);
	}
}

void Monitor::Flush(Client& c)
{
	while (c.outPos < c.out.size())
	{
		int n = send(S(c.sock), c.out.data() + c.outPos, (int)(c.out.size() - c.outPos), 0);
		if (n <= 0) break;	 // 소켓 버퍼가 찼다 — 다음 프레임에 이어서

		c.outPos += n;
	}

	if (c.outPos == c.out.size())
	{
		c.out.clear();
		c.outPos = 0;
	}
	else if (c.outPos > 65536)
	{
		// 보낸 앞부분을 잘라 버퍼가 끝없이 자라지 않게
		c.out.erase(0, c.outPos);
		c.outPos = 0;
	}
}

void Monitor::Broadcast(const char* event, const std::string& json)
{
	for (size_t i = 0; i < m_Clients.size(); ++i)
	{
		Client& c = m_Clients[i];
		if (!c.stream) continue;

		// 브라우저가 못 따라오면 (탭이 멈췄거나) 쌓아 두지 말고 끊는다. 다시 붙으면 처음부터 받는다.
		if (c.out.size() - c.outPos > (1u << 20))
		{
			c.closeAfter = true;
			c.out.clear();
			c.outPos = 0;
			continue;
		}

		c.out += "event: ";
		c.out += event;
		c.out += "\ndata: ";
		c.out += json;
		c.out += "\n\n";
	}
}

void Monitor::PushHello()
{
	if (!m_Listen || StreamClients() == 0) return;

	m_W.Clear();
	m_Hello(m_Ctx, m_W);
	Broadcast("hello", m_W.Text());

	// 바로 뒤에 새 스냅숏이 가도록
	m_Timer = interval;
}

void Monitor::Poll(float dt)
{
	if (!m_Listen) return;

	Accept();
	ReadRequests();

	m_Timer += dt;
	m_Ping += dt;

	if (m_Timer >= interval && StreamClients() > 0)
	{
		m_Timer = 0.f;

		m_W.Clear();
		m_Snapshot(m_Ctx, m_W);
		m_LastBytes = (int)m_W.Text().size();
		Broadcast("snapshot", m_W.Text());
	}

	// 프록시나 브라우저가 조용한 연결을 끊지 않도록 가끔 주석 한 줄
	if (m_Ping >= 10.f)
	{
		m_Ping = 0.f;

		for (size_t i = 0; i < m_Clients.size(); ++i)
			if (m_Clients[i].stream) m_Clients[i].out += ": ping\n\n";
	}

	for (size_t i = m_Clients.size(); i-- > 0;)
	{
		Client& c = m_Clients[i];
		Flush(c);

		c.idle += dt;

		// 스트림 구독자가 끊었는지 — 읽을 게 0 바이트면 닫힌 것
		if (c.stream)
		{
			char tmp[64];
			int n = recv(S(c.sock), tmp, sizeof(tmp), 0);
			bool gone = (n == 0) || (n < 0 && WSAGetLastError() != WSAEWOULDBLOCK);

			if (gone)
			{
				c.closeAfter = true;
				c.out.clear();
				c.outPos = 0;
			}
		}

		bool done = c.closeAfter && c.out.empty();
		bool stale = !c.stream && c.idle > 5.f;

		if (done || stale)
		{
			closesocket(S(c.sock));
			m_Clients.erase(m_Clients.begin() + i);
		}
	}
}
