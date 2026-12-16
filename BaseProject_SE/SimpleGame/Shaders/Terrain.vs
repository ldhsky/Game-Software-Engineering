#version 330
// 지면 — 정점은 타일 꼭짓점의 월드 좌표. 화면 변환은 Iso::WorldToScreen 과 같은 식
layout(location=0) in vec2 a_World;
layout(location=1) in vec4 a_Light;   // 더하는 빛 rgb, 안개 정도

uniform vec2 u_HalfViewport;
uniform vec2 u_Cam;

out vec2 v_World;
out vec4 v_Light;

void main()
{
	v_World = a_World;
	v_Light = a_Light;

	vec2 scr = vec2((a_World.x - a_World.y) * 32.0, -(a_World.x + a_World.y) * 16.0) - u_Cam;
	gl_Position = vec4(scr / u_HalfViewport, 0.999, 1.0);
}
