#version 450
layout(push_constant) uniform Push { vec4 view; vec4 misc; } pc; // view: escala e deslocamento para o espaço de recorte
layout(location = 0) in vec2 inPos;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec4 inColor;
layout(location = 3) in uint inMode;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 color;
layout(location = 2) flat out uint mode;
layout(location = 3) out vec2 world;
void main()
{
	uv = inUv;
	color = inColor;
	mode = inMode;
	world = inPos;
	gl_Position = vec4(inPos * pc.view.xy + pc.view.zw, 0.0, 1.0);
}
