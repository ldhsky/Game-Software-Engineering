#version 330
// 3D 모델 — 정점은 모델 공간(타일 단위), 인스턴스마다 위치·회전·배율·깊이 칸·빛을 받는다.
// 화면 변환은 Iso::WorldToScreen 과 같은 식이다: x = (wx - wy) * 32, y = -(wx + wy) * 16 + wz * 32
layout(location=0) in vec3 a_Pos;
layout(location=1) in vec3 a_Nor;
layout(location=2) in vec4 a_Col;     // sRGB rgb, a = 발광 / 8
layout(location=3) in vec4 a_Misc;    // x = 바람 가중, y = 틴트 슬롯 / 255

layout(location=4) in vec4 i_PosYaw;  // 월드 x y z, yaw (라디안)
layout(location=5) in vec4 i_Param;   // 배율, (안 씀), 꼭대기 흔들림 x y (타일)
layout(location=6) in vec4 i_Tint;    // 더하는 빛 rgb, 곱하는 빛
layout(location=7) in vec4 i_Extra;   // 알파

uniform vec2 u_HalfViewport;
uniform vec2 u_Cam;
uniform vec3 u_Light;
uniform vec2 u_Depth;    // 카메라 중심 깊이, 1타일당 NDC

out vec4 v_Col;

void main()
{
	float c = cos(i_PosYaw.w), s = sin(i_PosYaw.w);

	vec3 p = a_Pos * i_Param.x;
	p.xy = vec2(p.x * c - p.y * s, p.x * s + p.y * c);
	p.xy += i_Param.zw * a_Misc.x;

	vec3 w = p + i_PosYaw.xyz;
	vec2 scr = vec2((w.x - w.y) * 32.0, -(w.x + w.y) * 16.0 + w.z * 32.0) - u_Cam;

	// 시선은 (1, 1, 1) 쪽에서 온다 — x + y + z 가 클수록 카메라에 가깝다. 2D 판도 같은 식 (Renderer::DepthAt)
	float z = -(w.x + w.y + w.z - u_Depth.x) * u_Depth.y;
	gl_Position = vec4(scr / u_HalfViewport, z, 1.0);

	vec3 n = a_Nor;
	n.xy = vec2(n.x * c - n.y * s, n.x * s + n.y * c);
	float sh = 0.42 + 0.68 * max(dot(normalize(n), u_Light), 0.0);

	vec3 base = pow(a_Col.rgb, vec3(2.2));
	float emis = a_Col.a * 8.0;

	// 빛·안개는 DrawMesh 와 같은 식 (곱한 뒤 더한다). 발광은 안개 속에서도 조금 남는다
	vec3 col = base * sh * i_Tint.w + i_Tint.rgb + base * emis * 1.4 * max(i_Tint.w, 0.35);
	v_Col = vec4(col, i_Extra.x);
}
