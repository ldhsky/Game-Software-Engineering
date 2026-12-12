/*
등가의 장부 — 튜토리얼 레벨 프로토타입
베이스: SimpleGame (Copyright 2022 Lee Taek Hee, Tech University
 * of Korea)
*/

#include "stdafx.h"
#include <iostream>
#include <windows.h>

// GLEW·GLFW 는 Dependencies 의 소스를 ThirdParty 프로젝트가 정적 라이브러리로 굽는다 (DLL 없음)
#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include "Renderer.h"
#include "Game.h"

const int WIN_W = 1280;
const int WIN_H = 800;

Renderer* g_Renderer = NULL;
Game* g_Game = NULL;

// GLFW 키 → 게임이 쓰는 글자 코드 (예전 glut 키보드 콜백과 같은 값).
// glut 은 Shift 를 누르면 '1' 이 '!' 로 들어와 키를 뗄 때 짝이 안 맞았다 — 키 위치로 받으니 그런 일이 없다
static int MapKey(int key)
{
	if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z) return 'a' + (key - GLFW_KEY_A);
	if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9) return '0' + (key - GLFW_KEY_0);
	if (key >= GLFW_KEY_KP_0 && key <= GLFW_KEY_KP_9) return '0' + (key - GLFW_KEY_KP_0);

	switch (key)
	{
	case GLFW_KEY_SPACE: return ' ';
	case GLFW_KEY_ESCAPE: return 27;
	case GLFW_KEY_TAB: return 9;
	case GLFW_KEY_ENTER:
	case GLFW_KEY_KP_ENTER: return 13;
	case GLFW_KEY_BACKSPACE: return 8;
	case GLFW_KEY_DELETE: return 127;
	case GLFW_KEY_LEFT_BRACKET: return '[';
	case GLFW_KEY_RIGHT_BRACKET: return ']';
	case GLFW_KEY_MINUS:
	case GLFW_KEY_KP_SUBTRACT: return '-';
	case GLFW_KEY_EQUAL:
	case GLFW_KEY_KP_ADD: return '=';
	case GLFW_KEY_COMMA: return ',';
	case GLFW_KEY_PERIOD: return '.';
	case GLFW_KEY_SLASH: return '/';
	case GLFW_KEY_SEMICOLON: return ';';
	case GLFW_KEY_APOSTROPHE: return '\'';
	case GLFW_KEY_GRAVE_ACCENT: return '`';
	case GLFW_KEY_BACKSLASH: return '\\';
	case GLFW_KEY_F1: return 0xF1;
	case GLFW_KEY_F3: return 0xF3;
	default: return -1;
	}
}

static void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
	if (!g_Game) return;

	int k = MapKey(key);
	if (k < 0) return;

	// 누르고 있어 반복 들어오는 입력은 버린다 (예전 glutIgnoreKeyRepeat(1))
	if (action == GLFW_PRESS)
		g_Game->OnKeyDown((unsigned char)k);
	else if (action == GLFW_RELEASE)
		g_Game->OnKeyUp((unsigned char)k);
}

static void ErrorCallback(int code, const char* desc)
{
	std::cout << "GLFW 오류 " << code << ": " << desc << "\n";
}

int main(int argc, char** argv)
{
	SetConsoleOutputCP(CP_UTF8);

	// 예전 freeglut 처럼 DPI 를 모르는 앱으로 둔다 — 윈도우가 화면 배율(예 200%)만큼 창을 키워 보여 준다.
	// GLFW 는 기본으로 고해상도 대응(Per-Monitor)을 켜는데, 그러면 1280×800 창이 실제 픽셀 크기로 작게 뜨고
	// 최대화하면 2880×1800 을 그대로 그려 프레임이 크게 떨어진다. glfwInit 보다 먼저 정해야 GLFW 가 덮어쓰지 못한다
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_UNAWARE);

	glfwSetErrorCallback(ErrorCallback);

	if (!glfwInit())
	{
		std::cout << "GLFW 초기화 실패\n";
		return 1;
	}

	// 예전 glut 창과 같게 — 더블 버퍼 RGBA, 호환 프로필(버전 지정 없음).
	// 장면은 렌더러의 FBO(깊이 포함)에 그리므로 기본 프레임버퍼에는 깊이·스텐실이 필요 없다.
	// 크기 조절·최대화 가능 — 바뀌면 렌더러 버퍼와 게임 화면 크기를 맞춘다 (메인 루프)
	glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
	glfwWindowHint(GLFW_DEPTH_BITS, 0);
	glfwWindowHint(GLFW_STENCIL_BITS, 0);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
	glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

	// 창 제목은 UTF-8 그대로 받는다 (/utf-8 로 컴파일)
	GLFWwindow* window = glfwCreateWindow(WIN_W, WIN_H, "등가의 장부 — 튜토리얼 레벨", NULL, NULL);

	if (!window)
	{
		std::cout << "창을 만들지 못했다\n";
		glfwTerminate();
		return 1;
	}

	glfwSetWindowPos(window, 60, 30);
	glfwShowWindow(window);
	glfwMakeContextCurrent(window);

	// 수직 동기는 예전처럼 드라이버 설정을 따른다 (glfwSwapInterval 을 부르지 않는다)

	if (glewInit() != GLEW_OK)
	{
		std::cout << "GLEW 초기화 실패\n";
		glfwDestroyWindow(window);
		glfwTerminate();
		return 1;
	}

	g_Renderer = new Renderer(WIN_W, WIN_H);

	if (!g_Renderer->IsInitialized())
	{
		std::cout << "렌더러 초기화 실패 — Shaders 폴더 경로를 확인하십시오.\n";
		delete g_Renderer;
		glfwDestroyWindow(window);
		glfwTerminate();
		return 1;
	}

	g_Game = new Game();
	g_Game->Init(g_Renderer, WIN_W, WIN_H);

	glfwSetKeyCallback(window, KeyCallback);

	// 한 바퀴 = 입력 처리 → 갱신 → 그리기 → 버퍼 교체 (예전 glut idle → display 순서와 같다)
	double prev = glfwGetTime();
	int fbW = WIN_W, fbH = WIN_H;

	while (!glfwWindowShouldClose(window) && !g_Game->WantsQuit())
	{
		glfwPollEvents();

		double now = glfwGetTime();
		float dt = (float)(now - prev);
		prev = now;
		if (dt > 0.1f) dt = 0.1f;

		// 창 크기 — 최소화하면 0 이 되므로 그때는 그리지 않는다
		int w = 0, h = 0;
		glfwGetFramebufferSize(window, &w, &h);

		if (w > 0 && h > 0 && (w != fbW || h != fbH))
		{
			fbW = w;
			fbH = h;
			g_Renderer->Resize(w, h);
			g_Game->OnResize(w, h);
		}

		g_Game->Update(dt);

		if (w > 0 && h > 0)
		{
			g_Game->Render();
			glfwSwapBuffers(window);
		}
	}

	g_Game->Shutdown();
	delete g_Game;
	delete g_Renderer;

	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;
}
