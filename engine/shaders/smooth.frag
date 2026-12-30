#version 450
// Contorno suave 2x: descobre a direção das bordas em pixels de arte e arredonda os degraus antes
// da ampliação. Escrito para este motor, na linha das regras de borda dos filtros xBR.
layout(push_constant) uniform Push { vec4 src; vec4 dst; } pc;
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 result;

vec3 at(ivec2 p) { return texelFetch(tex, clamp(p, ivec2(0), ivec2(pc.src.xy) - 1), 0).rgb; }
float gap(vec3 a, vec3 b)
{
	vec3 d = a - b;
	float y = dot(d, vec3(0.299, 0.587, 0.114));
	return abs(y) * 1.6 + abs(d.b - y) * 0.35 + abs(d.r - y) * 0.45;
}

void main()
{
	ivec2 out_ = ivec2(gl_FragCoord.xy), p = out_ / 2;
	// Leva o canto deste quarto de pixel para a direita e para baixo.
	ivec2 s = ivec2((out_.x & 1) * 2 - 1, (out_.y & 1) * 2 - 1);
	vec3 e = at(p);
	vec3 f = at(p + ivec2(s.x, 0)), h = at(p + ivec2(0, s.y)), i = at(p + s);
	vec3 b = at(p - ivec2(0, s.y)), d = at(p - ivec2(s.x, 0));
	vec3 c = at(p + ivec2(s.x, -s.y)), g = at(p + ivec2(-s.x, s.y));
	vec3 f4 = at(p + ivec2(2 * s.x, 0)), h5 = at(p + ivec2(0, 2 * s.y));
	vec3 i4 = at(p + ivec2(2 * s.x, s.y)), i5 = at(p + ivec2(s.x, 2 * s.y));
	float cut = gap(e, c) + gap(e, g) + gap(i, h5) + gap(i, f4) + 4.0 * gap(h, f);
	float keep = gap(h, d) + gap(h, i5) + gap(f, i4) + gap(f, b) + 4.0 * gap(e, i);
	vec3 o = e;
	if (cut < keep) {
		vec3 n = gap(e, f) <= gap(e, h) ? f : h;
		float strength = clamp((keep - cut) * 3.0, 0.0, 1.0);
		float slope = 0.5;
		if (gap(f, g) < 0.5 * gap(h, c) || gap(h, c) < 0.5 * gap(f, g)) slope = 0.65;
		o = mix(e, n, slope * strength);
	}
	result = vec4(o, 1.0);
}
