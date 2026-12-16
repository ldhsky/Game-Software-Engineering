#version 330
// 스킨 모델 — 사람과 짐승. 정점은 glTF 공간(미터, +Y 위)이고 본 행렬도 같은 공간이다.
// 스킨한 뒤 엔진 축 (x, z, y) / 2 로 바꿔 Model.vs 와 같은 쿼터뷰 식으로 올린다.
layout(location=0) in vec3 a_Pos;
layout(location=1) in vec3 a_Nor;
layout(location=2) in vec4 a_Col;     // sRGB rgb, a = 발광 / 8
layout(location=3) in vec4 a_Joint;   // 본 번호 4개
layout(location=4) in vec4 a_Weight;  // 가중 4개 (합 1)
layout(location=5) in vec4 a_Misc;    // x = 틴트 슬롯

uniform vec2 u_HalfViewport;
uniform vec2 u_Cam;
uniform vec3 u_Light;
uniform vec2 u_Depth;
uniform vec4 u_Bones[96];   // 본 32개 × 3×4 행렬 (행 셋)
uniform vec4 u_Tint[10];    // 선형 rgb, w > 0 이면 그 색으로 바꾼다
uniform vec4 u_Pos;         // 월드 x y z, yaw
uniform vec4 u_Scale;       // 키 배율, 체격 (옆), 알파
uniform vec4 u_Lit;         // 더하는 빛 rgb, 곱하는 빛

out vec4 v_Col;

vec3 Bone(int j, vec4 p)
{
	return vec3(dot(u_Bones[j * 3], p), dot(u_Bones[j * 3 + 1], p), dot(u_Bones[j * 3 + 2], p));
}

void main()
{
	vec4 p4 = vec4(a_Pos, 1.0);
	vec4 n4 = vec4(a_Nor, 0.0);
	vec3 sp = vec3(0.0), sn = vec3(0.0);

	for (int k = 0; k < 4; ++k)
	{
		float wt = a_Weight[k];
		if (wt <= 0.0) continue;

		int j = int(a_Joint[k] + 0.5);
		sp += Bone(j, p4) * wt;
		sn += Bone(j, n4) * wt;
	}

	// glTF → 엔진: (x, z, y), 1타일 = 2m
	vec3 e = vec3(sp.x, sp.z, sp.y) * 0.5;
	vec3 n = vec3(sn.x, sn.z, sn.y);

	e.xy *= u_Scale.x * u_Scale.y;
	e.z *= u_Scale.x;

	float c = cos(u_Pos.w), s = sin(u_Pos.w);
	e.xy = vec2(e.x * c - e.y * s, e.x * s + e.y * c);
	n.xy = vec2(n.x * c - n.y * s, n.x * s + n.y * c);

	vec3 w = e + u_Pos.xyz;
	vec2 scr = vec2((w.x - w.y) * 32.0, -(w.x + w.y) * 16.0 + w.z * 32.0) - u_Cam;
	float z = -(w.x + w.y + w.z - u_Depth.x) * u_Depth.y;
	gl_Position = vec4(scr / u_HalfViewport, z, 1.0);

	int slot = int(a_Misc.x + 0.5);
	vec3 base = pow(a_Col.rgb, vec3(2.2));
	if (slot > 0 && slot < 10 && u_Tint[slot].w > 0.0) base = u_Tint[slot].rgb;

	float sh = 0.42 + 0.68 * max(dot(normalize(n), u_Light), 0.0);
	float emis = a_Col.a * 8.0;
	vec3 col = base * sh * u_Lit.w + u_Lit.rgb + base * emis * 1.4 * max(u_Lit.w, 0.35);
	v_Col = vec4(col, u_Scale.z);
}
