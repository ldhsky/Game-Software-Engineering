#version 330
in vec2 v_UV;
in vec4 v_Param;
in vec4 v_Col;

uniform float u_Time;

layout(location=0) out vec4 FragColor;

float Hash(vec2 p)
{
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float Noise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = Hash(i);
	float b = Hash(i + vec2(1.0, 0.0));
	float c = Hash(i + vec2(0.0, 1.0));
	float d = Hash(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float Fbm(vec2 p)
{
	return Noise(p) * 0.55 + Noise(p * 2.1) * 0.29 + Noise(p * 4.3) * 0.16;
}

// 0 : 불꽃 — 위로 흐르는 노이즈와 위쪽으로 좁아지는 마스크
vec4 Fire(vec2 uv, float seed, float inten)
{
	vec2 p = uv;
	float t = u_Time * 1.9 + seed;

	float n = Fbm(vec2(p.x * 3.2, p.y * 2.2 - t));
	n += Fbm(vec2(p.x * 7.0 + seed, p.y * 4.5 - t * 1.7)) * 0.5;
	n /= 1.5;

	// 아래는 넓고 위로 갈수록 좁아지는 불꽃 모양
	float width = 0.46 * (1.0 - p.y * 0.85);
	float d = abs(p.x - 0.5) - width * n;
	float body = smoothstep(0.10, -0.06, d);
	body *= smoothstep(1.05, 0.35, p.y);
	body *= smoothstep(-0.05, 0.12, p.y);

	// 심지는 희고 바깥은 붉다
	float core = smoothstep(0.35, 0.95, body) * smoothstep(0.55, 0.0, p.y);
	vec3 col = mix(vec3(1.30, 0.42, 0.10), vec3(1.90, 1.30, 0.55), core);
	col = mix(col, vec3(2.60, 2.10, 1.30), core * core * 0.8);

	return vec4(col * inten, body);
}

// 1 : 물결 — 월드 좌표를 그대로 받아 타일 경계 없이 이어진다
vec4 Water(vec2 uv, float seed, float inten)
{
	vec2 p = uv;
	float t = u_Time;

	float w = sin(p.x * 2.1 + p.y * 1.7 + t * 1.10) * 0.5
			+ sin(p.x * -1.3 + p.y * 2.9 - t * 0.83) * 0.5;
	float ripple = Fbm(p * 1.6 + vec2(t * 0.12, -t * 0.09));

	// 커스틱 — 두 방향 파동이 겹치는 곳만 밝게
	float caustic = pow(max(sin(p.x * 3.3 + t * 1.4) * sin(p.y * 3.9 - t * 1.1), 0.0), 7.0);
	caustic += pow(max(sin(p.x * 5.7 - t * 0.9) * sin(p.y * 4.6 + t * 1.6), 0.0), 11.0) * 0.7;

	vec3 deep = vec3(0.030, 0.072, 0.122);
	vec3 shallow = vec3(0.075, 0.155, 0.215);
	vec3 col = mix(deep, shallow, ripple * 0.75 + w * 0.12 + 0.3);
	col += vec3(0.30, 0.46, 0.52) * caustic * 0.55;

	return vec4(col * inten, 1.0);
}

// 2 : 빛무리 — 등불, 경험치 구슬, 피격 표시
vec4 Glow(vec2 uv, float seed, float inten)
{
	vec2 d = uv - 0.5;
	float r = length(d) * 2.0;
	float pulse = 0.86 + sin(u_Time * 3.1 + seed) * 0.14;
	float a = pow(max(1.0 - r, 0.0), 4.4) * pulse;   // 지수를 올리면 심지만 남고 퍼짐이 줄어든다
	float flick = 0.94 + Noise(vec2(seed, u_Time * 4.0)) * 0.12;
	return vec4(vec3(inten * flick), a);
}

void main()
{
	int mode = int(v_Param.x + 0.5);
	float seed = v_Param.y;
	float inten = v_Param.z;

	vec4 c;
	if (mode == 0) c = Fire(v_UV, seed, inten);
	else if (mode == 1) c = Water(v_UV, seed, inten);
	else c = Glow(v_UV, seed, inten);

	FragColor = vec4(c.rgb * v_Col.rgb, c.a * v_Col.a);
}
