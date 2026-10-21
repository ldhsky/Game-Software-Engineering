#version 330
layout(location=0) in vec2 a_Pos;
layout(location=1) in vec2 a_UV;
layout(location=2) in vec4 a_Param;   // x=모드, y=시드, z=세기, w=깊이 (NDC)
layout(location=3) in vec4 a_Col;

uniform vec2 u_HalfViewport;

out vec2 v_UV;
out vec4 v_Param;
out vec4 v_Col;

void main()
{
	v_UV = a_UV;
	v_Param = a_Param;
	v_Col = a_Col;
	gl_Position = vec4(a_Pos / u_HalfViewport, a_Param.w, 1.0);
}
