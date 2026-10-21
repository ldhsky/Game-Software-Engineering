#version 330
// 지면 — 타일 종류 격자(u_Types)를 읽어 픽셀마다 재질을 만든다.
// 1) 경계: 이웃 타일 네 개를 쌍선형으로 섞되, 샘플 위치를 노이즈로 흔들어 경계가 구불구불하다
// 2) 높이 섞기: 재질마다 높이가 있어 풀잎·자갈이 경계 너머로 비집고 나온다
// 3) 요철: 섞인 높이의 기울기로 법선을 만들어 모델과 같은 빛 방향으로 음영을 준다
in vec2 v_World;
in vec4 v_Light;

uniform sampler2D u_Types;   // R8, 타일 종류 (World.h Ground)
uniform ivec2 u_Origin;      // 격자 [0,0] 의 월드 타일
uniform ivec2 u_Size;
uniform vec3 u_Fog;
uniform vec3 u_Sun;

layout(location=0) out vec4 FragColor;

/* ---------- 노이즈 ---------- */

// 큰 좌표에서도 무늬가 깨지지 않는 해시 (sin 을 쓰지 않는다)
float Hash12(vec2 p)
{
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

vec2 Hash22(vec2 p)
{
	vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.xx + p3.yz) * p3.zy);
}

float Noise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = Hash12(i);
	float b = Hash12(i + vec2(1.0, 0.0));
	float c = Hash12(i + vec2(0.0, 1.0));
	float d = Hash12(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float Fbm(vec2 p)
{
	return Noise(p) * 0.55 + Noise(p * 2.1 + 7.3) * 0.29 + Noise(p * 4.3 + 3.1) * 0.16;
}

// x = 가장 가까운 점까지, y = 두 번째 점까지, z = 그 칸의 해시
vec3 Voronoi(vec2 x)
{
	vec2 n = floor(x);
	vec2 f = fract(x);
	float f1 = 8.0, f2 = 8.0, id = 0.0;

	for (int j = -1; j <= 1; ++j)
	{
		for (int i = -1; i <= 1; ++i)
		{
			vec2 g = vec2(float(i), float(j));
			vec2 o = Hash22(n + g) * 0.8 + 0.1;
			vec2 r = g + o - f;
			float d = dot(r, r);

			if (d < f1)
			{
				f2 = f1;
				f1 = d;
				id = Hash12(n + g + 0.37);
			}
			else if (d < f2)
			{
				f2 = d;
			}
		}
	}

	return vec3(sqrt(f1), sqrt(f2), id);
}

/* ---------- 재질 — rgb 색, a 높이 0..1 ---------- */

// 화면 기준 좌표 — u 는 화면 가로, v 는 화면 세로 (풀잎을 세로로 세운다)
vec2 ScreenUV(vec2 p)
{
	return vec2(p.x - p.y, p.x + p.y);
}

vec4 Grass(vec2 p)
{
	vec2 s = ScreenUV(p);
	vec3 col = vec3(0.116, 0.162, 0.124);

	// 마른 풀 무더기와 짙은 풀 무더기
	float dry = smoothstep(0.52, 0.78, Noise(p * 0.55 + 11.0));
	col = mix(col, vec3(0.158, 0.168, 0.104), dry * 0.55);
	float lush = smoothstep(0.55, 0.80, Noise(p * 0.8 + 41.0));
	col = mix(col, vec3(0.082, 0.140, 0.098), lush * 0.5);

	// 풀잎 — 화면 세로로 길쭉한 결
	float blade = Noise(vec2(s.x * 11.0, s.y * 3.2));
	float blade2 = Noise(vec2(s.x * 23.0 + 5.0, s.y * 6.5));
	float b = blade * 0.65 + blade2 * 0.35;
	col *= 0.80 + b * 0.42;

	return vec4(col, 0.35 + b * 0.55);
}

vec4 Dirt(vec2 p)
{
	vec3 col = vec3(0.198, 0.172, 0.140);
	float m = Fbm(p * 1.4);
	col *= 0.84 + m * 0.30;

	// 자갈
	vec3 v = Voronoi(p * 3.6);
	float peb = smoothstep(0.20, 0.10, v.x) * step(0.78, v.z);
	col = mix(col, vec3(0.240, 0.222, 0.192) * (0.85 + v.z * 0.3), peb * 0.6);

	float grain = Noise(p * 22.0);
	col *= 0.93 + grain * 0.14;

	return vec4(col, 0.25 + m * 0.25 + peb * 0.5 + grain * 0.1);
}

vec4 Path(vec2 p)
{
	vec3 col = vec3(0.238, 0.206, 0.164);
	float m = Fbm(p * 0.9 + 3.0);
	col *= 0.88 + m * 0.22;

	// 다져진 흙 위의 잔자갈
	vec3 v = Voronoi(p * 5.0 + 9.0);
	float peb = smoothstep(0.16, 0.07, v.x) * step(0.80, v.z);
	col = mix(col, vec3(0.272, 0.250, 0.214), peb * 0.5);

	float grain = Noise(p * 26.0);
	col *= 0.94 + grain * 0.12;

	return vec4(col, 0.12 + m * 0.18 + peb * 0.35 + grain * 0.08);
}

vec4 Plaza(vec2 p)
{
	// 포석 — 보로노이 칸 하나가 돌 하나
	vec3 v = Voronoi(p * 2.0);
	float edge = v.y - v.x;
	float stone = smoothstep(0.03, 0.14, edge);

	vec3 col = vec3(0.252, 0.240, 0.216) * (0.88 + v.z * 0.20);
	col *= 0.92 + Noise(p * 14.0) * 0.14;
	col *= 0.90 + Fbm(p * 0.6) * 0.18;
	col = mix(vec3(0.175, 0.165, 0.145), col, stone);

	// 둥글게 깎인 돌 윗면
	float dome = stone * (1.0 - v.x * 0.9);
	return vec4(col, 0.15 + dome * 0.75);
}

vec4 Shore(vec2 p)
{
	vec3 col = vec3(0.214, 0.202, 0.168);
	vec2 s = ScreenUV(p);

	// 물결 자국
	float rip = sin(s.y * 5.5 + Noise(p * 1.3) * 5.0) * 0.5 + 0.5;
	float grain = Noise(p * 30.0);
	col *= 0.90 + rip * 0.10 + grain * 0.10;

	return vec4(col, 0.10 + rip * 0.25 + grain * 0.08);
}

vec4 WaterBed(vec2 p)
{
	// 물 아래 젖은 바닥 — 물 셰이더가 위를 덮는다
	vec3 col = vec3(0.060, 0.090, 0.110) * (0.85 + Noise(p * 2.0) * 0.3);
	return vec4(col, 0.0);
}

vec4 Marsh(vec2 p)
{
	vec3 col = vec3(0.106, 0.138, 0.116);
	float m = Fbm(p * 0.9 + 21.0);
	col *= 0.82 + m * 0.34;

	// 웅덩이
	float pud = smoothstep(0.60, 0.66, Fbm(p * 0.7 + 5.0));
	col = mix(col, vec3(0.045, 0.070, 0.082), pud * 0.85);

	vec2 s = ScreenUV(p);
	float blade = Noise(vec2(s.x * 13.0, s.y * 3.5));
	col *= mix(0.84 + blade * 0.32, 1.0, pud);

	return vec4(col, mix(0.30 + blade * 0.45, 0.0, pud));
}

vec4 Material(int g, vec2 p)
{
	if (g == 1) return Dirt(p);
	if (g == 2) return Path(p);
	if (g == 3) return Plaza(p);
	if (g == 4) return WaterBed(p);
	if (g == 5) return Shore(p);
	if (g == 6) return Marsh(p);
	return Grass(p);
}

int TypeAt(ivec2 t)
{
	ivec2 c = clamp(t - u_Origin, ivec2(0), u_Size - ivec2(1));
	return int(texelFetch(u_Types, c, 0).r * 255.0 + 0.5);
}

/* ---------- 섞기 ---------- */

void main()
{
	vec2 p = v_World;

	// 경계를 구불구불하게 — 샘플 위치를 흔든다
	vec2 warp = vec2(Fbm(p * 0.7), Fbm(p * 0.7 + 17.3)) - 0.5;
	warp += (vec2(Noise(p * 2.6 + 3.0), Noise(p * 2.6 + 9.0)) - 0.5) * 0.35;
	vec2 q = p + warp * 0.9;

	// 타일 중심이 정수 좌표다. 반경 1.5 타일 텐트 커널로 둘레 4x4 를 섞는다
	// — 한 칸짜리 얼룩도 계단이 아니라 둥근 덩어리가 된다
	float wt[7];
	for (int k = 0; k < 7; ++k) wt[k] = 0.0;

	vec2 i0 = floor(q);
	float wsum = 0.0;

	for (int y = -1; y <= 2; ++y)
	{
		for (int x = -1; x <= 2; ++x)
		{
			vec2 c = i0 + vec2(float(x), float(y));
			vec2 d = abs(q - c);
			float k = max(1.0 - d.x / 1.5, 0.0) * max(1.0 - d.y / 1.5, 0.0);
			if (k <= 0.0) continue;

			int g = clamp(TypeAt(ivec2(c)), 0, 6);
			wt[g] += k;
			wsum += k;
		}
	}

	// 높이 섞기 — 높은 쪽(풀잎·자갈)이 경계를 넘어 비집고 나온다
	vec4 m[7];
	float a[7];
	float top = -1.0;

	for (int k = 0; k < 7; ++k)
	{
		float w = wt[k] / max(wsum, 1e-4);
		wt[k] = w;

		if (w > 0.03)
		{
			m[k] = Material(k, p);
			a[k] = w + m[k].a * 0.30;
		}
		else
		{
			m[k] = vec4(0.0);
			a[k] = -1.0;
		}
		top = max(top, a[k]);
	}

	vec3 col = vec3(0.0);
	float h = 0.0, sum = 0.0;

	for (int k = 0; k < 7; ++k)
	{
		float b = max(a[k] - top + 0.16, 0.0);
		col += m[k].rgb * b;
		h += m[k].a * b;
		sum += b;
	}

	col /= max(sum, 1e-4);
	h /= max(sum, 1e-4);

	// 높이의 월드 기울기 — 화면 미분 두 개로 푼다
	vec2 dpx = dFdx(p), dpy = dFdy(p);
	float hx = dFdx(h), hy = dFdy(h);
	float det = dpx.x * dpy.y - dpx.y * dpy.x;
	vec2 g = (abs(det) > 1e-9) ? vec2(dpy.y * hx - dpx.y * hy, dpx.x * hy - dpy.x * hx) / det : vec2(0.0);

	vec3 n = normalize(vec3(-g * 0.045, 1.0));
	float flat0 = 0.42 + 0.68 * u_Sun.z;
	float sh = (0.42 + 0.68 * max(dot(n, u_Sun), 0.0)) / flat0;

	// 오목한 곳은 조금 어둡게
	sh *= 0.86 + h * 0.20;

	// 넓은 명암 얼룩 (World_GroundTone 과 같은 결)
	float tone = 0.80 + Fbm(p * 0.085) * 0.42;

	col = mix(col * tone * sh, u_Fog, v_Light.a) + v_Light.rgb;
	FragColor = vec4(col, 1.0);
}
